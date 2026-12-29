#include <unistd.h>

#include "accounts.h"
#include "../security.h"
#include "../db_utils/queries.h"
#include "../db_utils/db_utils.h"

static const std::string PHOTO_DIR = "user_files/profile_photos/";

static std::string save_temp_photo(std::string_view photo) {
    std::string tmp = PHOTO_DIR + "tmp_XXXXXX";
    int fd = mkstemp(tmp.data());  

    FILE* f = fd < 0 ? nullptr : fdopen(fd, "wb");
    if (f == nullptr) {
        fprintf(stderr, "[save_temp_photo] Cannot create file: %s\n", strerror(errno));
        return "";
    }

    const bool written = fwrite(photo.data(), 1, photo.size(), f) == photo.size();
    if (fclose(f) != 0 || !written) {   // ex. disc plin
        fprintf(stderr, "[save_temp_photo] Write failed: %s\n", strerror(errno));
        unlink(tmp.c_str());
        return "";
    }
    return tmp;
}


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

        const int64_t uid_val = queries::parse_uid(uid);
        if (uid_val == 0) {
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
        sqlite3* db = DB::conn();
        
        settings_data rc = queries::profile_data_query(db, queries::parse_uid(req.get("User-ID")));
        if (rc.ok == false) {
            res.set_status(protocol::Status::INTERNAL_SERVER_ERROR);
            return;
        }

        res.set_status(protocol::Status::OK);
        res.add("Name", rc.name);
        res.add("Username", rc.username);

        if (rc.photo_path.empty()) {
            res.add("Photo", "");
            return;
        }

        const std::string full_path = PHOTO_DIR + rc.photo_path;
        FILE* photo_file = fopen(full_path.c_str(), "rb");
        if (photo_file == nullptr) {
            fprintf(stderr, "[get_my_data] Error opening profile picture (%s): %s\n", full_path.c_str(), strerror(errno));
            res.add("Photo", ""); 
            return;
        }

        static constexpr size_t CHUNK = 1024 * 1024;
        std::string photo;
        size_t n = 0;
        do {
            const size_t old_size = photo.size();
            photo.resize(old_size + CHUNK);
            n = fread(&photo[old_size], 1, CHUNK, photo_file);
            photo.resize(old_size + n);
        } while (n == CHUNK);

        const bool read_failed = ferror(photo_file);
        fclose(photo_file);
        if (read_failed) {
            fprintf(stderr, "[get_my_data] Error reading profile picture (%s)\n", full_path.c_str());
            res.set_status(protocol::Status::OK, "Error reading profile picture");
            photo.clear();
        }

        res.add("Photo", photo);
    }

    void change_user_data(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        std::string_view new_name = req.get("New-Name");
        std::string_view new_user = req.get("New-Username");
        std::string_view new_pass = req.get("New-Password");
        std::string_view photo    = req.get("Photo");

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
        }

        if (!new_pass.empty() && !Validation::is_valid_password(new_pass)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid new password");
            return;
        }

        if (!photo.empty() && !Validation::is_valid_image_blob(photo)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid or unsupported image format");
            return;
        }

        sqlite3* db = DB::conn();
        const int64_t uid = queries::parse_uid(req.get("User-ID"));

        // Poza veche e înlocuită abia după ce UPDATE-ul reușește
        std::string tmp_photo, photo_name;
        if (!photo.empty()) {
            tmp_photo = save_temp_photo(photo);
            if (tmp_photo.empty()) {
                res.set_status(protocol::Status::INTERNAL_SERVER_ERROR, "Error saving profile picture");
                return;
            }
            photo_name = std::to_string(uid);
        }

        protocol::Status rc = queries::update_profile_data_query(db, uid, new_user, new_name, new_pass, photo_name);
        if (rc != protocol::Status::OK) {
            if (!tmp_photo.empty()) unlink(tmp_photo.c_str());
            res.set_status(rc);
            return;
        }

        if (!tmp_photo.empty() && rename(tmp_photo.c_str(), (PHOTO_DIR + photo_name).c_str()) != 0) {
            fprintf(stderr, "[change_user_data] Cannot replace profile picture: %s\n", strerror(errno));
            unlink(tmp_photo.c_str());
            res.set_status(protocol::Status::INTERNAL_SERVER_ERROR, "Error saving profile picture");
            return;
        }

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