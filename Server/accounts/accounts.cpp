#include <unistd.h>

#include "accounts.h"
#include "../security.h"
#include "../db_utils/queries.h"
#include "../db_utils/db_utils.h"

static const std::string PHOTO_DIR = "files/profile_photos/users/";
static const std::string GROUP_PHOTO_DIR = "files/profile_photos/groups/";

static std::string save_temp_photo(std::string_view photo) {
    std::string tmp = PHOTO_DIR + "tmp_XXXXXX";
    int fd = mkstemp(tmp.data());  

    FILE* f = fd < 0 ? nullptr : fdopen(fd, "wb");
    if (f == nullptr) {
        fprintf(stderr, "[save_temp_photo] Cannot create file: %s\n", strerror(errno));
        return "";
    }

    const bool written = fwrite(photo.data(), 1, photo.size(), f) == photo.size();
    if (fclose(f) != 0 || !written) { 
        fprintf(stderr, "[save_temp_photo] Write failed: %s\n", strerror(errno));
        unlink(tmp.c_str());
        return "";
    }
    return tmp;
}

// false doar la eroare de citire. Fișier lipsă = fără poză.
static bool read_photo(const std::string& photo_path, std::string& photo, const std::string& dir = PHOTO_DIR) {
    photo.clear();
    if (photo_path.empty()) return true;

    const std::string full_path = dir + photo_path;
    FILE* photo_file = fopen(full_path.c_str(), "rb");
    if (photo_file == nullptr) {
        fprintf(stderr, "[read_photo] Error opening profile picture (%s): %s\n", full_path.c_str(), strerror(errno));
        return true;
    }

    static constexpr size_t CHUNK = 1024 * 1024;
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
        fprintf(stderr, "[read_photo] Error reading profile picture (%s)\n", full_path.c_str());
        photo.clear();
    }
    return !read_failed;
}

static std::string to_base64(std::string_view in) {
    static constexpr char CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((in.size() + 2) / 3 * 4);
    for (size_t i = 0; i < in.size(); i += 3) {
        uint32_t v = 0;
        for (size_t j = 0; j < 3; ++j)
            v = v << 8 | (i + j < in.size() ? static_cast<unsigned char>(in[i + j]) : 0);
        out.push_back(CHARS[v >> 18]);
        out.push_back(CHARS[v >> 12 & 63]);
        out.push_back(i + 1 < in.size() ? CHARS[v >> 6 & 63] : '=');
        out.push_back(i + 2 < in.size() ? CHARS[v & 63] : '=');
    }
    return out;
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

        std::string photo;
        if (!read_photo(rc.photo_path, photo))
            res.set_status(protocol::Status::OK, "Error reading profile picture");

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

    // Users = username \x1F nume \x1F relație(0/1) \x1F poză(Base64) \x1E username \x1F ...
    void search_users(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        const std::string_view text = req.get("Query");
        if (!Validation::is_valid_text(text, 128)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid search query");
            return;
        }

        std::vector<user_match> matches;
        const protocol::Status rc = queries::search_users_query(
            DB::conn(), queries::parse_uid(req.get("User-ID")), text, matches
        );
        if (rc != protocol::Status::OK) {
            res.set_status(rc);
            return;
        }

        std::string users, photo;
        for (const user_match& m : matches) {
            if (!users.empty()) users.push_back('\x1E');
            users.append(m.username);
            users.push_back('\x1F');
            users.append(m.name);
            users.push_back('\x1F');
            users.push_back(m.related ? '1' : '0');
            users.push_back('\x1F');

            read_photo(m.photo_path, photo);
            if (users.size() + photo.size() / 3 * 4 + 4096 < protocol::MAX_PACKET_SIZE_WITH_IMG)
                users.append(to_base64(photo));
            //photo size = 4/3 din cauza comprimarii base64
        }

        res.set_status(protocol::Status::OK);
        res.add("Query", text);   // clientul recunoaște după el răspunsurile întârziate
        res.add("Users", users);
    }

}

namespace FriendsHandlers {
    void add_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        std::string_view target_username = req.get("Target-Username");
            if (!Validation::is_valid_username(target_username)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid target username");
            return;
        }

        sqlite3* db = DB::conn();
        protocol::Status rc = queries::send_friend_request(
            db, 
            queries::parse_uid(req.get("User-ID")), target_username
        );
        res.add("Target-Username", target_username);   // clientul știe astfel la cine se referă răspunsul
        switch (rc) {
            case protocol::Status::NOT_FOUND:   res.set_status(rc, "User not found"); break;
            case protocol::Status::BAD_REQUEST: res.set_status(rc, "Can't add yourself as a friend"); break;
            case protocol::Status::CONFLICT:    res.set_status(rc, "Already friends or request pending"); break;
            default:                            res.set_status(rc);
        }
    }

    void remove_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        sqlite3* db = DB::conn();
        protocol::Status rc = queries::delete_friend_query(
            db,
            queries::parse_uid(req.get("User-ID")), queries::parse_uid(req.get("Target-UID"))
        );
        switch (rc) {
            case protocol::Status::NOT_FOUND:   res.set_status(rc, "Not friends with this user"); break;
            case protocol::Status::BAD_REQUEST: res.set_status(rc, "Invalid Target-UID"); break;
            default:                            res.set_status(rc);
        }
    }

    void answer_friend_request(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        std::string_view action = req.get("Action");
        if (action != "0" && action != "1") {   // 0 - respins, 1 - acceptat
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Action field");
            return;
        }

        sqlite3* db = DB::conn();
        protocol::Status rc = queries::answer_friend_request_query(
            db, 
            queries::parse_uid(req.get("User-ID")), queries::parse_uid(req.get("Target-UID")),
            action == "1"
        );
        if (rc == protocol::Status::NOT_FOUND) {
            res.set_status(protocol::Status::NOT_FOUND, "No such friend request");
            return;
        }
        if (rc == protocol::Status::BAD_REQUEST) {
            res.set_status(rc, "Invalid Target-UID");
            return;
        }

        res.set_status(rc);
    }


    void dismiss_notification(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        int64_t uid = queries::parse_uid(req.get("User-ID"));
        if (uid <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST);
            return;
        }

        int64_t notif_id = queries::parse_uid(req.get("Notification-ID"));
        if (notif_id <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST);
            return;
        }

        sqlite3* db = DB::conn();
        protocol::Status rc = queries::dismiss_notification_query(db, uid, notif_id);

        if (rc == protocol::Status::NOT_FOUND || rc == protocol::Status::BAD_REQUEST) {
            res.set_status(rc, "No such notification exists");
            return;
        }

        res.set_status(rc);
    }

    void dismiss_all_notifications(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        int64_t uid = queries::parse_uid(req.get("User-ID"));
        if (uid <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST);
            return;
        }

        int64_t max_notif_id = queries::parse_uid(req.get("Last-Notification-ID"));
        if (max_notif_id <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST);
            return;
        }

        sqlite3* db = DB::conn();
        protocol::Status rc = queries::dismiss_all_notifications_query(db, uid, max_notif_id);
        res.set_status(rc);
    }

    void get_notifications(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        int64_t uid = queries::parse_uid(req.get("User-ID"));
        if (uid <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST);
            return;
        }

        sqlite3* db = DB::conn();
        std::vector<notification> list;
        protocol::Status rc = queries::get_notifications_query(db, uid, queries::parse_uid(req.get("After-ID")), list);
        res.set_status(rc);
        if (rc != protocol::Status::OK) return;

        // Textele intră mereu; pozele doar cât mai e loc în pachet
        size_t total = 4096;
        for (const notification& n : list) total += n.fields.size() + 2;

        std::string out, photo;
        for (const notification& n : list) {
            if (!out.empty()) out.push_back('\n');
            out.append(n.fields);
            out.push_back('\x1F');

            read_photo(n.photo_path, photo, n.from_group ? GROUP_PHOTO_DIR : PHOTO_DIR);
            const size_t encoded = (photo.size() + 2) / 3 * 4;   // base64
            if (total + encoded > protocol::MAX_PACKET_SIZE_WITH_IMG) continue;
            total += encoded;
            out.append(to_base64(photo));
        }
        res.add("Notifications", out);
    }

    void get_friends(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        int64_t uid = queries::parse_uid(req.get("User-ID"));
        if (uid <= 0) {
            res.set_status(protocol::Status::BAD_REQUEST);
            return;
        }

        sqlite3* db = DB::conn();
        std::vector<friend_st> friends;
        protocol::Status rc = queries::get_friends_query(db, uid, friends);
        res.set_status(rc);
        if (rc != protocol::Status::OK) return;

        size_t total = 4096;
        for (const friend_st& f : friends)
            total += 19 + f.username.size() + f.name.size() + 4;   // uid text (max. 19 cifre) + 4 separatori

        std::string out, photo;
        for (const friend_st& f : friends) {
            if (!out.empty()) out.push_back('\n');
            out.append(std::to_string(f.uid));
            out.push_back('\x1F');
            out.append(f.username);
            out.push_back('\x1F');
            out.append(f.name);
            out.push_back('\x1F');

            read_photo(f.photo_path, photo);
            const size_t encoded = (photo.size() + 2) / 3 * 4;   // base64
            if (total + encoded > protocol::MAX_PACKET_SIZE_WITH_IMG) continue;
            total += encoded;
            out.append(to_base64(photo));
        }
        res.add("Friends", out);
    }
}