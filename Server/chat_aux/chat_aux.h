#pragma once

#include "../protocol.h"

namespace AuxChatHandlers {
    void get_groups(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void create_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void delete_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void leave_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void add_to_group(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void change_details(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void search_messages(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
}

namespace TaskHandlers {
    void create_task(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void delete_task(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void toggle_task(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
}