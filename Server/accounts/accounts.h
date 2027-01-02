#pragma once
#include "../protocol.h"

namespace UserHandlers {
    void login(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void login_check(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);    
    void register_user(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void logout(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void get_my_data(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void change_user_data(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void search_users(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
}

namespace FriendsHandlers {
    void add_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void answer_friend_request(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void remove_friend(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void dismiss_notification(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void dismiss_all_notifications(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void get_notifications(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
    void get_friends(const protocol::ParsedPacket& req, protocol::PacketBuilder& res);
}