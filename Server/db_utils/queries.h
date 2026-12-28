#pragma once

#include "db_utils.h"
#include <string_view>
#include "../socket_utils/socket_utils.h"

struct token_resp {
    bool ok;
    std::string token;
};

namespace queries {
    protocol::Status register_query(sqlite3* db, int64_t* uid, std::string_view username, std::string_view display_name, std::string_view password);
    protocol::Status login_query(sqlite3* db, std::string_view username, std::string_view password, int64_t* out_uid);
    protocol::Status check_logged_in(sqlite3* db, std::string_view uid, std::string_view token); 
    protocol::Status logout_query(sqlite3* db, int64_t uid, std::string_view token);
    
    token_resp generate_device_token(sqlite3* db, int64_t uid);
}