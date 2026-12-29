#pragma once

#include <cstdint>
#include <sqlite3.h>
#include <string_view>

namespace DB {
    bool init();

    sqlite3* conn();

    class Statement {
        public:
            Statement(sqlite3* db, std::string_view sql);
            ~Statement();

            Statement(const Statement&) = delete;
            Statement& operator=(const Statement&) = delete;

            bool ok() const { return stmt_ != nullptr; }

            bool bind_int(int index, int64_t val);
            bool bind_text(int index, std::string_view val);
            bool bind_null(int index);

            int step();
            void reset();

            int64_t col_int(int col) const;
            std::string_view col_text(int col) const;
            bool col_is_null(int col) const;

        private:
            sqlite3_stmt* stmt_ = nullptr;
    };

} 