#include "chat_aux.h"
#include "../security.h"

namespace AuxChatHandlers {

    void get_groups(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        // TODO (SQLite): selectează toate grupurile în care req.get("Username") este membru
        (void)req;
        res.set_status(protocol::Status::OK);
        res.add_int("Count", 0);
    }

    void create_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        if (!Validation::is_valid_display_name(req.get("Group-Name"), 64)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid group name");
            return;
        }

        std::string_view desc = req.get("Description");
        if (!desc.empty() && !Validation::is_valid_text(desc, 256)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid group description");
            return;
        }

        std::string_view photo = req.get("Photo");
        if (!photo.empty() && !Validation::is_valid_image_blob(photo)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid or unsupported group image");
            return;
        }

        // TODO (SQLite): inserează grupul în tabela groups și adaugă creatorul ca admin în group_members
        res.set_status(protocol::Status::CREATED);
        res.add_int("Group-ID", 1);
    }

    void delete_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        // TODO (SQLite): verifică dacă req.get("Username") este owner/admin (altfel FORBIDDEN) și șterge grupul
        res.set_status(protocol::Status::OK);
    }

    void leave_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        // TODO (SQLite): elimină req.get("Username") din group_members pentru group_id
        res.set_status(protocol::Status::OK);
    }

    void add_to_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        std::string_view target = req.get("Target-Username");
        if (!Validation::is_valid_username(target)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Target-Username");
            return;
        }
        if (target == req.get("Username")) {
            res.set_status(protocol::Status::BAD_REQUEST, "User is already the sender");
            return;
        }

        // TODO (SQLite): verifică permisiunile în group_id și inserează target în group_members
        res.set_status(protocol::Status::OK);
    }

    void change_details(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        std::string_view name  = req.get("Group-Name");
        std::string_view desc  = req.get("Description");
        std::string_view photo = req.get("Photo");

        if (name.empty() && desc.empty() && photo.empty()) {
            res.set_status(protocol::Status::BAD_REQUEST, "No group details provided to update");
            return;
        }

        if (!name.empty() && !Validation::is_valid_display_name(name, 64)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid group name");
            return;
        }
        if (!desc.empty() && !Validation::is_valid_text(desc, 256)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid group description");
            return;
        }
        if (!photo.empty() && !Validation::is_valid_image_blob(photo)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid or unsupported group image");
            return;
        }

        // TODO (SQLite): verifică rolul de admin și actualizează grupul group_id
        res.set_status(protocol::Status::OK);
    }

    void search_messages(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        if (!Validation::is_valid_text(req.get("Query"), 128)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid search query");
            return;
        }

        // TODO (SQLite): caută mesaje în group_id care conțin Query (LIKE parametrizat)
        res.set_status(protocol::Status::OK);
        res.add_int("Count", 0);
    }

}

namespace TaskHandlers {

    void create_task(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        if (!Validation::is_valid_display_name(req.get("Title"), 64)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid task title");
            return;
        }

        std::string_view desc = req.get("Description");
        if (!desc.empty() && !Validation::is_valid_text(desc, 256)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid task description");
            return;
        }

        std::string_view deadline_str = req.get("Deadline");
        if (!deadline_str.empty()) {
            uint64_t deadline_ts = 0;
            if (!Validation::parse_non_negative_u64(deadline_str, deadline_ts)) {
                res.set_status(protocol::Status::BAD_REQUEST, "Invalid Deadline timestamp");
                return;
            }
        }

        std::string_view assigned = req.get("Assigned-To");
        if (!assigned.empty() && !Validation::is_valid_username(assigned)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Assigned-To username");
            return;
        }

        // TODO (SQLite): inserează task-ul în tabela tasks pentru group_id
        res.set_status(protocol::Status::CREATED);
        res.add_int("Task-ID", 1);
    }

    void delete_task(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0, task_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id) ||
            !Validation::parse_positive_u64(req.get("Task-ID"), task_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID or Task-ID");
            return;
        }

        // TODO (SQLite): verifică apartenența la group_id și șterge task_id
        res.set_status(protocol::Status::OK);
    }

    void toggle_task(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0, task_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id) ||
            !Validation::parse_positive_u64(req.get("Task-ID"), task_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID or Task-ID");
            return;
        }

        if (!Validation::is_bool_flag(req.get("Completed"))) {
            res.set_status(protocol::Status::BAD_REQUEST, "Completed must be '0' or '1'");
            return;
        }

        // TODO (SQLite): actualizează câmpul completed pentru task_id în group_id
        res.set_status(protocol::Status::OK);
    }

}