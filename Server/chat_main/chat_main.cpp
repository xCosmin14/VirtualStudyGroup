#include "chat_main.h"

#include "../security.h"

#include <ctime>

namespace MainChatHandlers {

    void send_message(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        std::string_view reply_str = req.get("Reply-To-ID");
        if (!reply_str.empty()) {
            uint64_t reply_id = 0;
            if (!Validation::parse_non_negative_u64(reply_str, reply_id)) {
                res.set_status(protocol::Status::BAD_REQUEST, "Invalid Reply-To-ID");
                return;
            }
        }

        // Maxim 512 caractere (până la 2048 octeți în UTF-8)
        if (!Validation::is_valid_text(req.get("Content"), 2048)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid or empty message content");
            return;
        }

        // TODO (SQLite): verifică dacă req.get("Username") este membru în group_id
        // și inserează mesajul în tabela messages.
        res.set_status(protocol::Status::CREATED);
        res.add_int("Message-ID", 1);
        res.add_int("Timestamp", static_cast<int64_t>(std::time(nullptr)));
    }

    void delete_message(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0, message_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id) ||
            !Validation::parse_positive_u64(req.get("Message-ID"), message_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID or Message-ID");
            return;
        }

        // TODO (SQLite): verifică dacă req.get("Username") este autorul mesajului sau adminul grupului
        res.set_status(protocol::Status::OK);
    }

    void get_messages(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        uint64_t limit = 50;
        std::string_view limit_str = req.get("Limit");
        if (!limit_str.empty()) {
            if (!Validation::parse_positive_u64(limit_str, limit) || limit > 100) {
                res.set_status(protocol::Status::BAD_REQUEST, "Limit must be between 1 and 100");
                return;
            }
        }

        uint64_t before_id = 0;
        std::string_view before_str = req.get("Before-ID");
        if (!before_str.empty() && !Validation::parse_non_negative_u64(before_str, before_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Before-ID");
            return;
        }

        // TODO (SQLite): selectează ultimele `limit` mesaje din group_id cu id < before_id (dacă before_id > 0)
        res.set_status(protocol::Status::OK);
        res.add_int("Count", 0);
    }

    void get_pinned_messages(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        // TODO (SQLite): selectează mesajele cu pinned = 1 din group_id
        res.set_status(protocol::Status::OK);
        res.add_int("Count", 0);
    }

    void pin_message(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0, message_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id) ||
            !Validation::parse_positive_u64(req.get("Message-ID"), message_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID or Message-ID");
            return;
        }

        if (!Validation::is_bool_flag(req.get("Pinned"))) {
            res.set_status(protocol::Status::BAD_REQUEST, "Pinned must be '0' or '1'");
            return;
        }

        // TODO (SQLite): actualizează flag-ul pinned pentru message_id din group_id
        res.set_status(protocol::Status::OK);
    }

}