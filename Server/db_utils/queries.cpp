#include <sys/random.h>
#include <cstring>
#include <charconv>

#include "queries.h"
#include "db_utils.h"
#include "../socket_utils/socket_utils.h"

int64_t queries::parse_uid(std::string_view uid) {
    int64_t val = 0;
    auto [ptr, ec] = std::from_chars(uid.data(), uid.data() + uid.size(), val);
    if (ec != std::errc{} || ptr != uid.data() + uid.size() || val <= 0) return 0;
    return val;
}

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
            if (ext_rc == SQLITE_CONSTRAINT_UNIQUE) 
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
        fprintf(stderr, "[check_logged_in QUERY] Missing field (uid_len=%zu, token_len=%zu)\n",
                uid.size(), token.size());
        return protocol::Status::BAD_REQUEST;
    }

    const int64_t uid_val = parse_uid(uid);
    if (uid_val == 0) {
        fprintf(stderr, "[check_logged_in QUERY] Invalid UID: '%.*s'\n",
                static_cast<int>(uid.size()), uid.data());
        return protocol::Status::BAD_REQUEST;
    }

    DB::Statement stmt(db,
        "SELECT 1 FROM Sessions "
        "WHERE token=?1 AND uid=?2 "
        "AND expires_at > CAST(strftime('%s', 'now') AS INTEGER) "
        "LIMIT 1;"
    );

    if (!stmt.ok()) {
        fprintf(stderr, "[check_logged_in] Prepare failed\n");
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    if (!stmt.bind_text(1, token) || !stmt.bind_int(2, uid_val)) {
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    int rc = stmt.step();
    if (rc == SQLITE_ROW)  return protocol::Status::OK;
    if (rc == SQLITE_DONE) return protocol::Status::UNAUTHORIZED;

    fprintf(stderr, "[check_logged_in QUERY] SELECT error (%d): %s\n", rc, sqlite3_errmsg(db));
    return protocol::Status::INTERNAL_SERVER_ERROR;
}

protocol::Status queries::login_query (
    sqlite3* db,
    std::string_view username, std::string_view password,
    int64_t* out_uid
) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;

    DB::Statement stmt(db,
        "SELECT uid, display_name, password_hash FROM Users WHERE username=?1;"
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
            fprintf(stderr, "[fill_random_bytes] getrandom failed: %s\n", strerror(errno));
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
        return {false};

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[generate_device_token QUERY] INSERT error (%d): %s\n",
            rc, sqlite3_errmsg(db));
        return {false};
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

settings_data queries::profile_data_query(sqlite3* db, int64_t uid) {
    if (db == nullptr || uid <= 0) return {false};

    DB::Statement stmt(
        db, 
        "SELECT display_name, username, photo_path FROM Users WHERE uid=?1;"
    );
    if (!stmt.ok() || !stmt.bind_int(1, uid)) return {false};
    int rc = stmt.step();
    if (rc != SQLITE_ROW) {
        fprintf(stderr, "[profile_data QUERY] No profile for uid %lld (%d): %s\n",
            static_cast<long long>(uid), rc, sqlite3_errmsg(db));
        return {false};
    }

    return {
        true, 
        std::string(stmt.col_text(0)), std::string(stmt.col_text(1)), 
        std::string(stmt.col_text(2))
    };
}

protocol::Status queries::update_profile_data_query(
    sqlite3* db, int64_t uid, 
    std::string_view username, std::string_view name, std::string_view password,
    std::string_view photo_path
) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt(
        db,
   "UPDATE Users SET "
            "username      = COALESCE(NULLIF(?2, ''), username),"
            "display_name  = COALESCE(NULLIF(?3, ''), display_name),"
            "password_hash = COALESCE(NULLIF(?4, ''), password_hash),"
            "photo_path    = COALESCE(NULLIF(?5, ''), photo_path) "
        "WHERE uid=?1;"
    );
    if (
        !stmt.ok() || 
        !stmt.bind_int(1, uid) || !stmt.bind_text(2, username) || !stmt.bind_text(3, name) || !stmt.bind_text(4, password) ||
        !stmt.bind_text(5, photo_path)
    ) return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc = stmt.step();
    if (rc == SQLITE_DONE) return protocol::Status::OK;
    if ((rc & 0xFF) == SQLITE_CONSTRAINT) {
        if (sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE) //username luat
            return protocol::Status::CONFLICT;

        fprintf(stderr, "[update_profile_data QUERY] SQL constraint failed: %s\n", sqlite3_errmsg(db));
        return protocol::Status::BAD_REQUEST;
    }

    fprintf(stderr, "[update_profile_data QUERY] UPDATE error (%d): %s\n", rc, sqlite3_errmsg(db));

    return protocol::Status::INTERNAL_SERVER_ERROR;
}

protocol::Status queries::search_users_query(sqlite3* db, int64_t uid, std::string_view text, std::vector<user_match>& out) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;

    // % și _ scrise de utilizator se caută ca text, nu ca wildcard
    std::string pattern = "%";
    for (char c : text) {
        if (c == '%' || c == '_' || c == '\\') pattern.push_back('\\');
        pattern.push_back(c);
    }
    pattern.push_back('%');

    DB::Statement stmt(
        db,
        "SELECT username, display_name, photo_path, "
            "EXISTS (SELECT 1 FROM Friendships WHERE uid_1 = MIN(?2, uid) AND uid_2 = MAX(?2, uid)) OR "
            "EXISTS (SELECT 1 FROM Friend_Requests "
                "WHERE MIN(sender_uid, target_uid) = MIN(?2, uid) AND MAX(sender_uid, target_uid) = MAX(?2, uid)) "
        "FROM Users "
        "WHERE display_name LIKE ?1 ESCAPE '\\' ORDER BY display_name LIMIT 20;"
    );
    if (!stmt.ok() || !stmt.bind_text(1, pattern) || !stmt.bind_int(2, uid)) return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc;
    while ((rc = stmt.step()) == SQLITE_ROW)
        out.push_back({std::string(stmt.col_text(0)), std::string(stmt.col_text(1)), std::string(stmt.col_text(2)), stmt.col_int(3) != 0});
    if (rc == SQLITE_DONE) return protocol::Status::OK;

    fprintf(stderr, "[search_users QUERY] SELECT error (%d): %s\n", rc, sqlite3_errmsg(db));
    return protocol::Status::INTERNAL_SERVER_ERROR;
}

static protocol::Status rollback_error(sqlite3* db, const char* query, const char* step) {
    fprintf(stderr, "[%s QUERY] %s error (%d): %s\n",
        query, step, sqlite3_extended_errcode(db), sqlite3_errmsg(db));
    sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
    return protocol::Status::INTERNAL_SERVER_ERROR;
}

// Se apelează în tranzacția evenimentului
static bool add_notification(sqlite3* db, int64_t uid, int64_t actor_uid, NotificationType type, int64_t request_id = 0) {
    DB::Statement stmt(
        db,
        "INSERT INTO Notifications (uid, actor_uid, type, request_id) VALUES (?1, ?2, ?3, NULLIF(?4, 0));"
    );
    return 
        stmt.ok() && 
        stmt.bind_int(1, uid) && stmt.bind_int(2, actor_uid) &&
        stmt.bind_int(3, type) && stmt.bind_int(4, request_id) && 
        stmt.step() 
    == SQLITE_DONE;
}

protocol::Status queries::send_friend_request(sqlite3* db, int64_t uid, std::string_view target_username) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0 || target_username.empty()) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt1(db, "SELECT uid FROM users WHERE username=?1");
    if (
        !stmt1.ok() || !stmt1.bind_text(1, target_username)
    ) return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc = stmt1.step();
    if (rc == SQLITE_DONE) return protocol::Status::NOT_FOUND;
    if (rc != SQLITE_ROW) {
        fprintf(stderr, "[send_friend_request QUERY] SELECT error (%d): %s\n", rc, sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    int64_t target_uid = stmt1.col_int(0);
    if (target_uid == uid) return protocol::Status::BAD_REQUEST;

    auto fail = [db](const char* step) { return rollback_error(db, "send_friend_request", step); };
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr) != SQLITE_OK) return fail("BEGIN");

    DB::Statement stmt2(
        db, 
        "INSERT INTO Friend_Requests (sender_uid, target_uid) SELECT ?1, ?2 "
        "WHERE NOT EXISTS (SELECT 1 FROM Friendships WHERE uid_1 = MIN(?1, ?2) AND uid_2 = MAX(?1, ?2));"
    );
    if (
        !stmt2.ok() || !stmt2.bind_int(1, uid) || !stmt2.bind_int(2, target_uid)
    ) return fail("INSERT");

    // 0 rânduri = sunt deja prieteni; UNIQUE = există deja o cerere, în orice sens
    rc = stmt2.step();
    if (
        (rc == SQLITE_DONE && sqlite3_changes(db) == 0) ||
        (rc != SQLITE_DONE && sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE)
    ) {
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return protocol::Status::CONFLICT;
    }
    if (rc != SQLITE_DONE) return fail("INSERT");

    if (!add_notification(db, target_uid, uid, NOTIF_FRIEND_REQUEST, sqlite3_last_insert_rowid(db)))
        return fail("NOTIFICATION");

    if (sqlite3_exec(db, "COMMIT;", nullptr, nullptr, nullptr) != SQLITE_OK) return fail("COMMIT");
    return protocol::Status::CREATED;
}

protocol::Status queries::answer_friend_request_query(sqlite3* db, int64_t uid, int64_t target_uid, bool action) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0 || target_uid <= 0) return protocol::Status::BAD_REQUEST;

    // Tranzacție: dacă INSERT-ul eșuează, cererea nu trebuie să se piardă
    auto fail = [db](const char* step) { return rollback_error(db, "answer_friend_request", step); };
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr) != SQLITE_OK) return fail("BEGIN");

    DB::Statement stmt1(
        db,
        "DELETE FROM Friend_Requests "
        "WHERE (sender_uid=?2 AND target_uid=?1) OR (?3 = 0 AND sender_uid=?1 AND target_uid=?2);"
    );
    if (
        !stmt1.ok() || !stmt1.bind_int(1, uid) || !stmt1.bind_int(2, target_uid) || !stmt1.bind_int(3, action) ||
        stmt1.step() != SQLITE_DONE
    ) return fail("DELETE");

    if (sqlite3_changes(db) == 0) {
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return protocol::Status::NOT_FOUND;
    }

    if (action) {
        DB::Statement stmt2(
            db,
            "INSERT INTO Friendships (uid_1, uid_2) VALUES (MIN(?1, ?2), MAX(?1, ?2)) "
            "ON CONFLICT DO NOTHING;"
        );
        if (
            !stmt2.ok() || !stmt2.bind_int(1, uid) || !stmt2.bind_int(2, target_uid) ||
            stmt2.step() != SQLITE_DONE
        ) return fail("INSERT");

        if (!add_notification(db, target_uid, uid, NOTIF_FRIEND_ACCEPTED)) return fail("NOTIFICATION");
    }

    if (sqlite3_exec(db, "COMMIT;", nullptr, nullptr, nullptr) != SQLITE_OK) return fail("COMMIT");
    return protocol::Status::OK;
}

protocol::Status queries::delete_friend_query(sqlite3* db, int64_t uid, int64_t target_uid) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0 || target_uid <= 0) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt(db, "DELETE FROM Friendships WHERE uid_1 = MIN(?1, ?2) AND uid_2 = MAX(?1, ?2);");
    if (!stmt.ok() || !stmt.bind_int(1, uid) || !stmt.bind_int(2, target_uid))
        return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[delete_friend QUERY] DELETE error (%d): %s\n", rc, sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    return sqlite3_changes(db) > 0 ? protocol::Status::OK : protocol::Status::NOT_FOUND;
}

protocol::Status queries::dismiss_notification_query(sqlite3* db, int64_t uid, int64_t notification_id) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0 || notification_id <= 0) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt(
        db, "DELETE FROM Notifications WHERE notification_id=?1 AND uid=?2 AND request_id IS NULL;"
    );

    if (!stmt.ok() || !stmt.bind_int(1, notification_id) || !stmt.bind_int(2, uid))
        return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[dismiss_notification QUERY] DELETE error (%d): %s\n", rc, sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    return sqlite3_changes(db) > 0 ? protocol::Status::OK : protocol::Status::NOT_FOUND;
}

protocol::Status queries::dismiss_all_notifications_query(sqlite3* db, int64_t uid, int64_t max_notification_id) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0 || max_notification_id <= 0) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt(
        db, "DELETE FROM Notifications WHERE uid=?1 AND notification_id <= ?2 AND request_id IS NULL;"
    );

    if (!stmt.ok() || !stmt.bind_int(1, uid) || !stmt.bind_int(2, max_notification_id))
        return protocol::Status::INTERNAL_SERVER_ERROR;
    
    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "[dismiss_all_notifications QUERY] DELETE error (%d): %s\n", rc, sqlite3_errmsg(db));
        return protocol::Status::INTERNAL_SERVER_ERROR;
    }

    return protocol::Status::OK;
}

protocol::Status queries::get_notifications_query(sqlite3* db, int64_t uid, int64_t after_id, std::vector<notification>& out) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt(
        db,
        "SELECT n.notification_id, n.type, n.actor_uid, u.display_name, g.name, n.details, n.created_at, "
            "n.group_id IS NOT NULL, IIF(n.group_id IS NULL, u.photo_path, g.photo_path) "
        "FROM Notifications n "
        "JOIN Users u ON u.uid = n.actor_uid "
        "LEFT JOIN Study_Groups g ON g.group_id = n.group_id "
        "WHERE n.uid = ?1 AND n.notification_id > ?2 ORDER BY n.notification_id;"
    );

    if (!stmt.ok() || !stmt.bind_int(1, uid) || !stmt.bind_int(2, after_id))
        return protocol::Status::INTERNAL_SERVER_ERROR;
    
    int rc;
    while ((rc = stmt.step()) == SQLITE_ROW) {
        notification n;
        for (int col = 0; col < 7; ++col) {                  // primele 7 coloane = câmpurile text
            if (col > 0) n.fields.push_back('\x1F');      // între câmpuri
            n.fields.append(stmt.col_text(col));
        }
        n.from_group = stmt.col_int(7) != 0;
        n.photo_path = stmt.col_text(8);
        out.push_back(std::move(n));
    }

    if (rc == SQLITE_DONE) return protocol::Status::OK;

    fprintf(stderr, "[get_notifications QUERY] SELECT error (%d): %s\n", rc, sqlite3_errmsg(db));
    return protocol::Status::INTERNAL_SERVER_ERROR;
}

protocol::Status queries::get_friends_query(sqlite3* db, int64_t uid, std::vector<friend_st>& out) {
    if (db == nullptr) return protocol::Status::INTERNAL_SERVER_ERROR;
    if (uid <= 0) return protocol::Status::BAD_REQUEST;

    DB::Statement stmt(
        db,
        "SELECT u.uid, u.username, u.display_name, u.photo_path "
        "FROM Friendships f JOIN Users u ON u.uid = IIF(f.uid_1 = ?1, f.uid_2, f.uid_1) "
        "WHERE f.uid_1 = ?1 OR f.uid_2 = ?1 ORDER BY u.display_name COLLATE NOCASE;"
    );
    if (!stmt.ok() || !stmt.bind_int(1, uid)) return protocol::Status::INTERNAL_SERVER_ERROR;

    int rc;
    while ((rc = stmt.step()) == SQLITE_ROW)
        out.push_back({
            stmt.col_int(0), std::string(stmt.col_text(1)), 
            std::string(stmt.col_text(2)), std::string(stmt.col_text(3))
        });
    if (rc == SQLITE_DONE) return protocol::Status::OK;

    fprintf(stderr, "[get_friends QUERY] SELECT error (%d): %s\n", rc, sqlite3_errmsg(db));
    return protocol::Status::INTERNAL_SERVER_ERROR;
}