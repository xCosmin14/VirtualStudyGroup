#pragma once

#include "db_utils.h"
#include <string_view>
#include <vector>
#include "../socket_utils/socket_utils.h"

struct token_resp {
    bool ok;
    std::string token;
};

struct settings_data {
    bool ok;
    std::string name, username;
    std::string photo_path;
};

struct user_match {
    std::string username, name, photo_path;
    bool related;   // prieteni sau cerere în așteptare, în orice sens
};

struct notification {
    std::string fields;       // separate de \x1F
    std::string photo_path;   // poza grupului, dacă notificarea ține de un grup, altfel a autorului
    bool from_group;
};

struct friend_st {
    int64_t uid;
    std::string username, name;
    std::string photo_path;
};

enum NotificationType { NOTIF_FRIEND_REQUEST = 1, NOTIF_FRIEND_ACCEPTED };

namespace queries {
    int64_t parse_uid(std::string_view uid); 

    protocol::Status register_query(sqlite3* db, int64_t* uid, std::string_view username, std::string_view display_name, std::string_view password);
    protocol::Status login_query(sqlite3* db, std::string_view username, std::string_view password, int64_t* out_uid);
    protocol::Status check_logged_in(sqlite3* db, std::string_view uid, std::string_view token); 
    protocol::Status logout_query(sqlite3* db, int64_t uid, std::string_view token);
    
    token_resp generate_device_token(sqlite3* db, int64_t uid);

    settings_data profile_data_query(sqlite3* db, int64_t uid);
    protocol::Status update_profile_data_query(
        sqlite3* db, int64_t uid, std::string_view username, std::string_view name, std::string_view password,
        std::string_view photo_path
    );
    protocol::Status search_users_query(sqlite3* db, int64_t uid, std::string_view text, std::vector<user_match>& out);

    protocol::Status send_friend_request(sqlite3* db, int64_t uid, std::string_view target_username);
    protocol::Status answer_friend_request_query(sqlite3* db, int64_t uid, int64_t target_uid, bool action); //false - respins, true - acceptat
    protocol::Status delete_friend_query(sqlite3* db, int64_t uid, int64_t target_uid);
    protocol::Status dismiss_notification_query(sqlite3* db, int64_t uid, int64_t notification_id);
    protocol::Status dismiss_all_notifications_query(sqlite3* db, int64_t uid, int64_t max_notification_id);
    protocol::Status get_notifications_query(sqlite3* db, int64_t uid, int64_t after_id, std::vector<notification>& out);
    protocol::Status get_friends_query(sqlite3* db, int64_t uid, std::vector<friend_st>& out);
}