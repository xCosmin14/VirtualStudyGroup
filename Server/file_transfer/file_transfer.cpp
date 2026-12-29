#include "file_transfer.h"

#include "../security.h"

namespace FileHandlers {

    void get_files(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        // TODO (SQLite): selectează metadatele fișierelor din group_id
        res.set_status(protocol::Status::OK);
        res.add_int("Count", 0);
    }

    void get_notebooks(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        // TODO (SQLite): selectează lista notebook-urilor din group_id
        res.set_status(protocol::Status::OK);
        res.add_int("Count", 0);
    }

    void create_notebook(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        if (!Validation::is_valid_display_name(req.get("Title"), 128)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid notebook title");
            return;
        }

        // TODO (SQLite): creează înregistrarea în tabela notebooks (conținutul live este gestionat de file_server)
        res.set_status(protocol::Status::CREATED);
        res.add_int("Notebook-ID", 1);
    }

    void delete_notebook(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0, notebook_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id) ||
            !Validation::parse_positive_u64(req.get("Notebook-ID"), notebook_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID or Notebook-ID");
            return;
        }

        // TODO (SQLite): verifică permisiunile și șterge notebook_id din group_id
        res.set_status(protocol::Status::OK);
    }

    void upload_file(const protocol::ParsedPacket& req, protocol::PacketBuilder& res) {
        uint64_t group_id = 0;
        if (!Validation::parse_positive_u64(req.get("Group-ID"), group_id)) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Group-ID");
            return;
        }

        if (!Validation::is_valid_filename(req.get("File-Name"))) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid File-Name");
            return;
        }

        uint64_t file_size = 0;
        static constexpr uint64_t MAX_UPLOAD_SIZE = 50ULL * 1024 * 1024; // 50 MiB limită pe file_server
        if (!Validation::parse_positive_u64(req.get("File-Size"), file_size) || file_size > MAX_UPLOAD_SIZE) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid or oversized File-Size");
            return;
        }

        std::string_view sha256 = req.get("Sha256");
        if (!sha256.empty()) {
            res.set_status(protocol::Status::BAD_REQUEST, "Invalid Sha256 checksum");
            return;
        }

        // TODO (SQLite): înregistrează metadatele fișierului în DB și returnează File-ID
        // cu care clientul va deschide transferul binar pe file_server (port 6769).
        res.set_status(protocol::Status::CREATED);
        res.add_int("File-ID", 1);
    }

}