#include "db_utils.h"

#include <cstdio>
#include <string>
#include <unordered_map>

namespace {
    static constexpr const char* DB_PATH = "db_utils/VSG.db";


    bool apply_connection_pragmas(sqlite3* db) {
        sqlite3_busy_timeout(db, 5000);

        const char* pragmas =
            "PRAGMA foreign_keys = ON;"
            "PRAGMA synchronous = NORMAL;"
            "PRAGMA temp_store = MEMORY;"
            "PRAGMA cache_size = -16000;"     
            "PRAGMA wal_autocheckpoint = 1000;";

        char* err_msg = nullptr;
        if (sqlite3_exec(db, pragmas, nullptr, nullptr, &err_msg) != SQLITE_OK) {
            fprintf(stderr, "[DB] Failed to apply PRAGMAs: %s\n",
                    err_msg ? err_msg : "unknown");
            sqlite3_free(err_msg);
            return false;
        }

        DB::Statement fk_check(db, "PRAGMA foreign_keys;");
        if (!fk_check.ok() || fk_check.step() != SQLITE_ROW || fk_check.col_int(0) != 1) {
            fprintf(stderr, "[DB] PRAGMA foreign_keys could not be enabled\n");
            return false;
        }

        return true;
    }

    sqlite3* open_configured_connection() {
        sqlite3* db = nullptr;
        int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOMUTEX;

        if (sqlite3_open_v2(DB_PATH, &db, flags, nullptr) != SQLITE_OK) {
            fprintf(stderr, "[DB] Failed to open '%s': %s\n",
                    DB_PATH, db ? sqlite3_errmsg(db) : "OOM");
            if (db != nullptr) sqlite3_close(db);
            return nullptr;
        }

        if (!apply_connection_pragmas(db)) {
            sqlite3_close(db);
            return nullptr;
        }

        return db;
    }

    // Conexiunea unui thread + query-urile deja compilate pe ea.
    // Un query compilat aparține conexiunii lui, deci cache-ul nu se poate împărți între threaduri.
    struct ThreadDbGuard {
        sqlite3* handle = nullptr;

        // text SQL -> query compilat, liber de refolosit. Cel aflat în uz e scos din cache.
        // Nu se golește singur: valorile se dau prin ?1, ?2 (bind), nu lipite în textul SQL.
        std::unordered_map<std::string, sqlite3_stmt*> cache;

        ~ThreadDbGuard() {
            // sqlite3_close eșuează dacă au rămas query-uri nefinalizate
            for (auto& entry : cache) sqlite3_finalize(entry.second);
            if (handle != nullptr) {
                sqlite3_close(handle);
                handle = nullptr;
            }
        }
    };

    thread_local ThreadDbGuard guard;

}

namespace DB {

    bool init() {
        sqlite3* db = open_configured_connection();
        if (db == nullptr) return false;

        char* err_msg = nullptr;
        if (sqlite3_exec(db, "PRAGMA journal_mode = WAL;", nullptr, nullptr, &err_msg) != SQLITE_OK) {
            fprintf(stderr, "[DB::init] WAL mode failed: %s\n", err_msg ? err_msg : "unknown");
            sqlite3_free(err_msg);
            sqlite3_close(db);
            return false;
        }

        Statement ver_stmt(db, "PRAGMA user_version;");
        if (!ver_stmt.ok() || ver_stmt.step() != SQLITE_ROW || ver_stmt.col_int(0) < 1) {
            fprintf(stderr, "[DB::init] '%s' has no schema (user_version=0). Run: sqlite3 %s < schema.sql\n",
                    DB_PATH, DB_PATH);
            sqlite3_close(db);
            return false;
        }

        sqlite3_close(db);
        return true;
    }

    sqlite3* conn() {
        if (guard.handle == nullptr) guard.handle = open_configured_connection();
        
        return guard.handle;
    }

    Statement::Statement(sqlite3* db, std::string_view sql) {
        if (db == nullptr || sql.empty()) return;

        // Compilat deja pe conexiunea asta. Îl luăm din cache și sărim peste prepare.
        // Conexiunile temporare (ex. DB::init) nu folosesc cache-ul.
        if (db == guard.handle) {
            auto it = guard.cache.find(std::string(sql));
            if (it != guard.cache.end()) {
                stmt_ = it->second;
                guard.cache.erase(it);
                return;
            }
        }

        if (sqlite3_prepare_v2(db, sql.data(), static_cast<int>(sql.size()), &stmt_, nullptr) != SQLITE_OK) {
            fprintf(stderr, "[DB::Statement] Prepare failed: %s\n", sqlite3_errmsg(db));
            stmt_ = nullptr;
        }
    }

    Statement::~Statement() {
        if (stmt_ == nullptr) return;

        // Îl punem înapoi în cache, fără rezultatele și valorile cererii curente.
        if (sqlite3_db_handle(stmt_) == guard.handle) {
            reset();
            if (guard.cache.emplace(sqlite3_sql(stmt_), stmt_).second) return;
        }

        // Conexiune temporară sau există deja unul identic în cache
        sqlite3_finalize(stmt_);
    }

    // Un singur loc pentru logul de bind, ca să nu-l repete fiecare query
    static bool check_bind(sqlite3_stmt* stmt, int rc) {
        if (rc == SQLITE_OK) return true;
        fprintf(stderr, "[DB::Statement] Bind failed (%d): %s\n", rc, sqlite3_errmsg(sqlite3_db_handle(stmt)));
        return false;
    }

    bool Statement::bind_int(int index, int64_t val) {
        return stmt_ != nullptr && check_bind(stmt_, sqlite3_bind_int64(stmt_, index, val));
    }

    bool Statement::bind_text(int index, std::string_view val) {
        if (stmt_ == nullptr) return false;
        const char* data = val.empty() ? "" : val.data();
        return check_bind(stmt_, sqlite3_bind_text(stmt_, index, data, static_cast<int>(val.size()), SQLITE_TRANSIENT));
    }

    bool Statement::bind_null(int index) {
        return stmt_ != nullptr && check_bind(stmt_, sqlite3_bind_null(stmt_, index));
    }

    int Statement::step() {
        return stmt_ != nullptr ? sqlite3_step(stmt_) : SQLITE_MISUSE;
    }

    void Statement::reset() {
        if (stmt_ != nullptr) {
            sqlite3_reset(stmt_);
            sqlite3_clear_bindings(stmt_);
        }
    }

    int64_t Statement::col_int(int col) const {
        return stmt_ != nullptr ? sqlite3_column_int64(stmt_, col) : 0;
    }

    std::string_view Statement::col_text(int col) const {
        if (stmt_ == nullptr) return {};
        const unsigned char* text = sqlite3_column_text(stmt_, col);
        int bytes = sqlite3_column_bytes(stmt_, col);
        if (text == nullptr || bytes <= 0) return {};
        return std::string_view(reinterpret_cast<const char*>(text), static_cast<size_t>(bytes));
    }

    bool Statement::col_is_null(int col) const {
        return stmt_ == nullptr || sqlite3_column_type(stmt_, col) == SQLITE_NULL;
    }

} 