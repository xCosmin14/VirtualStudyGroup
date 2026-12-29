#pragma once

#include "../protocol.h"

namespace FileHandlers {
    void get_files(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void get_notebooks(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void create_notebook(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void delete_notebook(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void upload_file(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
}