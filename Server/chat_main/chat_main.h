#pragma once

#include "../protocol.h"


namespace MainChatHandlers {
    void send_message(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void delete_message(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void get_messages(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void get_pinned_messages(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void pin_message(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
}