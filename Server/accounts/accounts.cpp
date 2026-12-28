#include "accounts.h"
#include "../security.h"
#include "../db_utils/queries.h"
#include "../db_utils/db_utils.h"


namespace UserHandlers {
    void register_user(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (req.get("Logged") != "0") {
            res.set_status(protocol::Status::BAD_REQUEST, "Cannot register while logged in");
            return;
        }
    
        std::string_view display_name = req.get("Name");
        std::string_view username     = req.get("Username");
        std::string_view password     = req.get("Password");
    
        if (!Validation::is_valid_display_name(display_name, 32)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid display name");
            return;
        }
    
        if (!Validation::is_valid_username(username)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid username format");
            return;
        }
    
        if (!Validation::is_valid_password(password) || password.size() > 32) {
            res.set_status(protocol::Status::BAD_REQUEST, "Password must be 8-32 printable characters");
            return;
        }
    
        sqlite3* db = DB::conn();
        int64_t uid = 0;
        protocol::Status rc = queries::register_query(db, &uid, username, display_name, password);
        
        if (rc == protocol::Status::CREATED) {
            res.set_status(rc);
            res.add_int("User-ID", uid);
            fprintf(stderr, "[register_user] User %lld created successfully\n", static_cast<long long>(uid));
            return;
        } else if (rc == protocol::Status::CONFLICT) {
            res.set_status(rc, "Username already exists");
            return;
        } else if (rc == protocol::Status::BAD_REQUEST) {
            res.set_status(rc, "Invalid user data");
            return;
        }
    
        fprintf(stderr, "[register_user] SQLite error (%d): %s\n",
            static_cast<int>(rc),
            db ? sqlite3_errmsg(db) : "DB::conn() returned nullptr");
        res.set_status(protocol::Status::INTERNAL_SERVER_ERROR, "Database error");
    }

    void login(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        const std::string_view logged = req.get("Logged");
        if (logged == "1") {
            res.set_status(protocol::Status::BAD_REQUEST, "Already logged in");
            return;
        }
        if (logged != "0") {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Logged field");
            return;
        }

        const std::string_view username = req.get("Username");
        const std::string_view password = req.get("Password");
        if (!Validation::is_valid_username(username) ||
            !Validation::is_valid_password(password) || password.size() > 32) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid username or password format");
            return;
        }

        sqlite3* db = DB::conn();
        int64_t uid = 0;
        protocol::Status rc = queries::login_query(db, username, password, &uid);
        if (rc != protocol::Status::OK) {
            res.set_status(rc);
            return;
        }

        token_resp device_token = queries::generate_device_token(db, uid);
        if (!device_token.ok) {
            res.set_status(protocol::Status::INTERNAL_SERVER_ERROR, "Database error on creating a session");
            return;
        }

        res.set_status(protocol::Status::OK);
        res.add_int("User-ID", uid);
        res.add("Device-Token", device_token.token);
    }

    void login_check(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (req.get("Logged") != "0") {
            res.set_status(protocol::Status::BAD_REQUEST, "Already logged in");
            return;
        }

        const std::string_view uid   = req.get("User-ID");
        const std::string_view token = req.get("Device-Token");

        sqlite3* db = DB::conn();
        protocol::Status rc = queries::check_logged_in(db, uid, token);
        if (rc != protocol::Status::OK) {
            res.set_status(rc);
            return;
        }

        res.set_status(protocol::Status::OK);
    }


    void logout(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (req.get("Logged") != "1") {
            res.set_status(protocol::Status::BAD_REQUEST, "You must be logged in");
            return;
        }

        const std::string_view uid   = req.get("User-ID");
        const std::string_view token = req.get("Device-Token");
        if (uid.empty() || token.empty()) {
            res.set_status(protocol::Status::BAD_REQUEST, "Missing User-ID or Device-Token");
            return;
        }

        int64_t uid_val = 0;
        auto [ptr, ec] = std::from_chars(uid.data(), uid.data() + uid.size(), uid_val);
        if (ec != std::errc{} || ptr != uid.data() + uid.size() || uid_val <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid User-ID");
            return;
        }

        sqlite3* db = DB::conn();
        protocol::Status rc = queries::logout_query(db, uid_val, token);
        if (rc != protocol::Status::OK) {
            res.set_status(rc);
            return;
        }

        res.set_status(protocol::Status::OK);
    }

    void get_my_data(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        // TODO (SQLite): interoghează datele profilului și calea/blob-ul pozei pentru req.get("Username")
        res.set_status(protocol::Status::OK);
        res.add_int("User-ID", 1);
        res.add("Name", "Placeholder Name");
        res.add("Username", req.get("Username"));
        res.add("Photo", "");
    }

    void change_user_data(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        std::string_view new_name = req.get("New-Name");
        std::string_view new_user = req.get("New-Username");
        std::string_view new_pass = req.get("New-Password");
        std::string_view photo    = req.get("Photo");

        // Cel puțin un câmp trebuie să fie completat
        if (new_name.empty() && new_user.empty() && new_pass.empty() && photo.empty()) {
            res.set_status(protocol::Status::BAD_REQUEST, "No fields provided to update");
            return;
        }

        if (!new_name.empty() && !Validation::is_valid_display_name(new_name, 32)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid new display name");
            return;
        }

        if (!new_user.empty()) {
            if (!Validation::is_valid_username(new_user)) {
                res.set_status(protocol::Status::BAD_REQUEST, "Invalid new username");
                return;
            }
            if (new_user == req.get("Username")) {
                res.set_status(protocol::Status::BAD_REQUEST, "New username matches current username");
                return;
            }
        }

        if (!new_pass.empty() && !Validation::is_valid_password(new_pass)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid new password");
            return;
        }

        if (!photo.empty() && !Validation::is_valid_image_blob(photo)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid or unsupported image format");
            return;
        }

        // TODO (SQLite): actualizează câmpurile modificate în tabela users
        res.set_status(protocol::Status::OK);
    }

}

namespace FriendsHandlers {
    static bool validate_friend_target(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        std::string_view target = req.get("Target-Username");
        if (!Validation::is_valid_username(target)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid target username");
            return false;
        }
        if (target == req.get("Username")) {
            res.set_status(protocol::Status::BAD_REQUEST, "Cannot perform friend action on yourself");
            return false;
        }
        return true;
    }

    void add_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (!validate_friend_target(req, res)) return;

        // TODO (SQLite): verifică existența Target-Username (NOT_FOUND),
        // lipsa unei relații/cereri existente (CONFLICT) și inserează cererea pending.
        res.set_status(protocol::Status::CREATED);
    }

    void remove_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (!validate_friend_target(req, res)) return;

        // TODO (SQLite): șterge relația de prietenie activă dintre Username și Target-Username.
        res.set_status(protocol::Status::OK);
    }

    void accept_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (!validate_friend_target(req, res)) return;

        // TODO (SQLite): verifică existența unei cereri pending de la Target-Username către Username
        // și marcheaz-o ca accepted.
        res.set_status(protocol::Status::OK);
    }

    void delete_request(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (!validate_friend_target(req, res)) return;

        // TODO (SQLite): șterge cererea pending dintre cei doi utilizatori.
        res.set_status(protocol::Status::OK);
    }

}