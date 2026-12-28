#pragma once

#include <arpa/inet.h>
#include <string>
#include <unordered_map>
#include <cstdint>


enum class transport_protocol {TCP, UDP};


namespace protocol {
    static constexpr uint32_t MAX_PACKET_SIZE_NO_IMG   = 4 * 1024;                // 4 KB
    static constexpr uint32_t MAX_PACKET_SIZE_WITH_IMG = 10 * 1024 * 1024 + 1024; // 10 MiB + 1 KB headere

    enum class Status : int {
        OK                    = 200,
        CREATED               = 201,
        BAD_REQUEST           = 400,
        UNAUTHORIZED          = 401,
        FORBIDDEN             = 403,
        NOT_FOUND             = 404,
        CONFLICT              = 409,
        PAYLOAD_TOO_LARGE     = 413,
        INTERNAL_SERVER_ERROR = 500
    };

    enum class Progress { NEED_MORE, COMPLETE, FAILED };

    struct Conn {
        int fd = -1;
        sockaddr_in peer{};

        uint8_t header_buf[4]{};
        size_t header_read = 0, payload_read = 0;
        uint32_t payload_len = 0;
        std::string payload;

        int64_t deadline_ms = 0;
        Conn* prev = nullptr;
        Conn* next = nullptr;
    };

    struct ParsedPacket {
        std::string_view action;
        std::unordered_map<std::string_view, std::string_view> fields;

        std::string_view get(std::string_view key, std::string_view fallback = "") const {
            auto it = fields.find(key);
            return (it != fields.end()) ? it->second : fallback;
        }
    };


    class PacketBuilder {
        public:
            explicit PacketBuilder(std::string_view request_id = "0", Status st = Status::OK) {
                buf_.reserve(256);
                buf_.append("[RESPONSE]\r\n");
                add("Request-ID", request_id);
                set_status(st);
            }

            void set_status(Status st, std::string_view error_msg = "") {
                status_ = st;
                error_ = error_msg;
            }

            void add(std::string_view key, std::string_view val) {
                char len_str[32];
                int n = snprintf(len_str, sizeof(len_str), "%zu", val.size());
                buf_.append(key);
                buf_.push_back(':');
                buf_.append(len_str, static_cast<size_t>(n));
                buf_.push_back(':');
                buf_.append(val);
                buf_.append("\r\n");
            }

            void add_int(std::string_view key, int64_t val) {
                char num[32];
                int n = snprintf(num, sizeof(num), "%lld", static_cast<long long>(val));
                add(key, std::string_view(num, static_cast<size_t>(n)));
            }

            // Assemblează antetul Status + Error urmat de câmpurile adăugate
            std::string build() const {
                std::string out;
                out.reserve(buf_.size() + 64);
                out.append("[RESPONSE]\r\n");

                auto append_field = [&out](std::string_view k, std::string_view v) {
                    char len_str[32];
                    int n = snprintf(len_str, sizeof(len_str), "%zu", v.size());
                    out.append(k);
                    out.push_back(':');
                    out.append(len_str, static_cast<size_t>(n));
                    out.push_back(':');
                    out.append(v);
                    out.append("\r\n");
                };

                char st_str[16];
                int sn = snprintf(st_str, sizeof(st_str), "%d", static_cast<int>(status_));
                append_field("Status", std::string_view(st_str, static_cast<size_t>(sn)));
                append_field("Error", error_);

                // Sărim peste "[RESPONSE]\r\n" din buf_ (primii 12 octeți)
                out.append(buf_.data() + 12, buf_.size() - 12);
                return out;
            }

        private:
            Status status_ = Status::OK;
            std::string_view error_;
            std::string buf_;
    };


    Progress feed_packet(Conn& c, Status& out_status);

    bool parse_packet(const std::string& raw, ParsedPacket& out);

    // Trimitere blocantă pe socket-ul preluat de worker ([4B len][payload])
    bool send_packet(int fd, std::string_view payload);


    using ActionHandler = void (*)(const ParsedPacket& req, PacketBuilder& res);
}


class SocketUtils {
    private:
        static constexpr int opt = 1;

    public:
        struct server_descriptor {
            int socket_descriptor;
            std::string name;
            transport_protocol tp;
        };

        static server_descriptor tcp_server(in_port_t PORT, std::string name, const char* bind_ip = nullptr);
        static server_descriptor udp_server(in_port_t PORT, std::string name, const char* bind_ip = nullptr);


        static bool set_nonblocking(int fd);
        static bool close_server(server_descriptor& s);
        static bool set_timeouts(int fd, unsigned int recv_ms, unsigned int send_ms); /*DOAR PE DESCRIPTORI BLOCANTI*/
        static bool set_nodelay(int fd);
        static bool set_keepalive(int fd, int idle_s = 60, int interval_s = 20, int count = 3);


        /* Returneaza fd-ul clientului sau -1.
           Daca returneaza -1 si errno == EAGAIN/EWOULDBLOCK, coada de accept e goala (nu e eroare).*/
        static int tcp_accept(int server_fd, sockaddr_in& client_addr, bool nonblocking = true);


        /* DOAR PE SOCKET-URI BLOCANTE (eventual cu set_timeouts).*/
        static bool tcp_send_all(int client_fd, const void* buffer, size_t length, size_t* bytes_sent = nullptr);
        static bool tcp_recv_exact(int client_fd, void* buffer, size_t length);
        static bool tcp_send_file(int client_fd, int file_fd, size_t file_size);


        /* PENTRU SOCKET-URI NON-BLOCANTE (epoll): un singur apel, fara bucla.
           tcp_recv_some: n > 0 = octeti cititi, 0 = peer-ul a inchis, -1 = vezi errno*/
        static ssize_t tcp_recv_some(int fd, void* buffer, size_t max_len);
        static ssize_t tcp_send_some(int fd, const void* buffer, size_t length);


        static bool    udp_send_to(int udp_fd, const void* buffer, size_t length, const sockaddr_in& dest_addr);
        static ssize_t udp_recv_from(int udp_fd, void* buffer, size_t max_len, sockaddr_in& sender_addr);

};


