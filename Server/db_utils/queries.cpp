#include <sys/random.h>
#include <cstring>
#include <charconv>

#include "queries.h"
#include "db_utils.h"
#include "../socket_utils/socket_utils.h"

protocol::Status queries::register_query(
    sqlite3* db, int64_t* uid,
    std::string_view username, std::string_view display_name, std::string_view password_hash
) {
    if (db == nullptr || uid == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;

    DB::Statement stmt(db,
        "INSERT INTO Users (username, display_name, password_hash) "
        "VALUES (?1, ?2, ?3);"
    );

    if (
        !stmt.ok() ||
        !stmt.bind_text(1, username) ||
        !stmt.bind_text(2, display_name) ||
        !stmt.bind_text(3, password_hash)
    ) return protocol::Status::INTERNAL_SERVER_ERROR;
    
    int rc = stmt.step();
    switch (rc & 0xFF) {
        case SQLITE_DONE:
            *uid = sqlite3_last_insert_rowid(db);
            return protocol::Status::CREATED;

        case SQLITE_CONSTRAINT: {
            int ext_rc = sqlite3_extended_errcode(db);
            if (ext_rc == SQLITE_CONSTRAINT_UNIQUE || ext_rc == SQLITE_CONSTRAINT_PRIMARYKEY) 
                return protocol::Status::CONFLICT;
            fprintf(stderr, "[register_query] SQL Constraint failed (%d): %s\n", ext_rc, sqlite3_errmsg(db));
            return protocol::Status::BAD_REQUEST;
        }

        default:
            fprintf(stderr, "[register_query] SQLite error (%d): %s\n", rc, sqlite3_errmsg(db));
            return protocol::Status::INTERNAL_SERVER_ERROR;
    }
}


protocol::Status queries::check_logged_in(sqlite3* db, std::string_view uid, std::string_view token) {
    if (db == nullptr) {
        fprintf(stderr, "[check_logged_in] db is nullptr\n");
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    if (uid.empty() || token.empty()) {
        fprintf(stderr, "[check_logged_in] Missing field (uid_len=%zu, token_len=%zu)\n",
                uid.size(), token.size());
        return protocol::Status::BAD_REQUEST;
    }

    int64_t uid_val = 0;
    auto [ptr, ec] = std::from_chars(uid.data(), uid.data() + uid.size(), uid_val);
    if (ec != std::errc{} || ptr != uid.data() + uid.size() || uid_val <= 0) {
        fprintf(stderr, "[check_logged_in] Invalid UID: '%.*s'\n",
                static_cast<int>(uid.size()), uid.data());
        return protocol::Status::BAD_REQUEST;
    }

    DB::Statement stmt(db,
        "SELECT 1 FROM Sessions "
        "WHERE token = ?1 AND uid = ?2 "
        "AND expires_at > CAST(strftime('%s', 'now') AS INTEGER) "
        "LIMIT 1;"
    );

    if (!stmt.ok()) {
        fprintf(stderr, "[check_logged_in] Prepare failed\n");
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    if (!stmt.bind_text(1, token) || !stmt.bind_int(2, uid_val)) {
        fprintf(stderr, "[check_logged_in] Bind failed: %s\n", sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    int rc = stmt.step();
    if (rc == SQLITE_ROW)  return protocol::Status::OK;
    if (rc == SQLITE_DONE) return protocol::Status::UNAUTHORIZED;

    fprintf(stderr, "[check_logged_in] SELECT error (%d): %s\n", rc, sqlite3_errmsg(db));
    return protocol::Status::INTERNAL_SERVER_ERROR;
}

protocol::Status queries::login_query (
    sqlite3* db,
    std::string_view username, std::string_view password,
    int64_t* out_uid
) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;

    DB::Statement stmt(db,
        "SELECT uid, display_name, password_hash FROM Users WHERE username = ?1;"
    );
    if (!stmt.ok() || !stmt.bind_text(1, username)) 
        return protocol::Status::INTERNAL_SERVER_ERROR;
    
    int rc = stmt.step();
    if (rc == SQLITE_DONE) return protocol::Status::UNAUTHORIZED;
    
    if (rc != SQLITE_ROW) {
        fprintf(stderr, "[login_query] SELECT error (%d): %s\n",
            rc, sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    std::string_view res_password = stmt.col_text(2);
    if (res_password != password) return protocol::Status::UNAUTHORIZED;
    
    if (out_uid != nullptr) *out_uid = stmt.col_int(0);
    return protocol::Status::OK;
}


static bool fill_random_bytes(uint8_t* buf, size_t len) {
    size_t offset = 0;
    while (offset < len) {
        ssize_t n = getrandom(buf + offset, len - offset, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        offset += static_cast<size_t>(n);
    }
    return true;
}

token_resp queries::generate_device_token(sqlite3* db, int64_t uid) {
    if (db == nullptr || uid <= 0) return {false, ""};

    static constexpr std::string_view kChars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

    std::string token;
    token.reserve(32);
    while (token.size() < 32) {
        uint8_t buf[32];
        if (!fill_random_bytes(buf, sizeof(buf))) return {false, ""};

        for (uint8_t b : buf) {
            if (b < 248 && token.size() < 32) { // 248 = 62 * 4, fără modulo bias
                token.push_back(kChars[b % kChars.size()]);
            }
        }
    }

    DB::Statement cleanup(db, "DELETE FROM Sessions WHERE expires_at <= CAST(strftime('%s', 'now') AS INTEGER);");
    if (cleanup.step() != SQLITE_DONE)   // nu blocăm login-ul pentru asta
        fprintf(stderr, "[generate_device_token] Expired sessions cleanup failed: %s\n", sqlite3_errmsg(db));

    DB::Statement stmt(db, "INSERT INTO Sessions (token, uid) VALUES (?1, ?2);");
    if (!stmt.ok() || !stmt.bind_text(1, token) || !stmt.bind_int(2, uid)) 
        return {false, ""};

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[generate_device_token] INSERT error (%d): %s\n",
            rc, sqlite3_errmsg(db));
        return {false, ""};
    }

    return {true, std::move(token)};
}

protocol::Status queries::logout_query(sqlite3* db, int64_t uid, std::string_view token) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0 || token.empty()) return protocol::Status::BAD_REQUEST;
    
    DB::Statement stmt(db, "DELETE FROM Sessions WHERE token=?1 AND uid=?2;");
    if (!stmt.ok() || !stmt.bind_text(1, token) || !stmt.bind_int(2, uid)) 
        return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[logout_query] DELETE error (%d): %s\n", rc, sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }
    
    return protocol::Status::OK;
}