#pragma once

#include "./socket_utils/socket_utils.h"
#include "./security.h"

#include <cerrno>
#include <cstring>
#include <algorithm>

static constexpr size_t MAX_FIELDS = 32, MAX_KEY_LEN = 32, MAX_ACTION_LEN = 32, MAX_LEN_DIGITS = 8;
static constexpr auto KEY_TABLE    = Validation::make_table("-_", true, false);
static constexpr auto ACTION_TABLE = Validation::make_table("_",  true, false);

namespace protocol {
    inline Progress feed_packet(Conn& c, Status& out_status) {
        //Citim lungimea
        while (c.header_read < 4) {
            ssize_t n = SocketUtils::tcp_recv_some(
                c.fd,
                reinterpret_cast<char*>(c.header_buf + c.header_read),
                4 - c.header_read
            );

            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) return Progress::NEED_MORE;
                out_status = Status::BAD_REQUEST;
                return Progress::FAILED;
            }
            if (n == 0) {
                out_status = Status::BAD_REQUEST;
                return Progress::FAILED;
            }

            c.header_read += static_cast<size_t>(n);
            if (c.header_read == 4) {
                uint32_t net_len = 0;
                memcpy(&net_len, c.header_buf, 4);
                c.payload_len = ntohl(net_len);

                if (c.payload_len == 0) {
                    out_status = Status::BAD_REQUEST;
                    return Progress::FAILED;
                }
                if (c.payload_len > MAX_PACKET_SIZE_WITH_IMG) {
                    out_status = Status::PAYLOAD_TOO_LARGE;
                    return Progress::FAILED;
                }
            }
        }

        size_t budget = 256 * 1024;   // max octeți per apel
        while (c.payload_read < c.payload_len) {
            size_t want = std::min<size_t>({c.payload_len - c.payload_read, 64 * 1024, budget});
            if (c.payload.size() < c.payload_read + want) c.payload.resize(c.payload_read + want);

            ssize_t n = SocketUtils::tcp_recv_some(c.fd, c.payload.data() + c.payload_read, want);
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) return Progress::NEED_MORE;
                out_status = Status::BAD_REQUEST; return Progress::FAILED;
            }
            if (n == 0) { out_status = Status::BAD_REQUEST; return Progress::FAILED; }

            c.payload_read += static_cast<size_t>(n);
            budget -= static_cast<size_t>(n);
            if (budget == 0 && c.payload_read < c.payload_len) return Progress::NEED_MORE;   // epoll level-triggered ne readuce
        }

        return Progress::COMPLETE;
    }

    inline bool parse_packet(const std::string& raw, ParsedPacket& out) {
        out.fields.clear();
        const char* ptr = raw.data();
        const char* end = raw.data() + raw.size();

        const char* crlf = static_cast<const char*>(
            memmem(ptr, static_cast<size_t>(end - ptr), "\r\n", 2)
        );
        if (crlf == nullptr || crlf - ptr < 3 || ptr[0] != '[' || *(crlf - 1) != ']') return false;

        out.action = std::string_view(ptr + 1, static_cast<size_t>((crlf - 1) - (ptr + 1)));
        if (out.action.size() > MAX_ACTION_LEN || !Validation::matches_table(out.action, ACTION_TABLE)) return false;
        ptr = crlf + 2;

        while (ptr < end) {
            if (out.fields.size() >= MAX_FIELDS) return false;

            const char* colon1 = static_cast<const char*>(memchr(ptr, ':', std::min<size_t>(static_cast<size_t>(end - ptr), MAX_KEY_LEN + 1)));
            if (colon1 == nullptr || colon1 == ptr) return false;
            std::string_view key(ptr, static_cast<size_t>(colon1 - ptr));
            if (!Validation::matches_table(key, KEY_TABLE)) return false;

            const char* len_start = colon1 + 1;
            const char* colon2 = static_cast<const char*>(
                memchr(len_start, ':', std::min<size_t>(static_cast<size_t>(end - len_start), MAX_LEN_DIGITS + 1))
            );
            if (colon2 == nullptr || colon2 == len_start) return false;

            std::string_view digits(len_start, static_cast<size_t>(colon2 - len_start));
            uint64_t val_len = 0;
            if (digits.size() > 1 && digits[0] == '0') return false;                // fără zerouri în față
            if (!Validation::parse_non_negative_u64(digits, val_len)) return false;  // doar cifre

            const char* val_start = colon2 + 1;
            size_t remaining = static_cast<size_t>(end - val_start);
            if (remaining < 2 || val_len > remaining - 2) return false;
            if (val_start[val_len] != '\r' || val_start[val_len + 1] != '\n') return false;

            if (!out.fields.emplace(key, std::string_view(val_start, val_len)).second) return false;   // dublat
            ptr = val_start + val_len + 2;
        }
        return true;
    }

    inline bool send_packet(int fd, std::string_view payload) {
        if (fd < 0 || payload.size() > MAX_PACKET_SIZE_WITH_IMG) return false;

        // Un singur send pentru lungime + payload, ca să nu plece două pachete
        uint32_t net_len = htonl(static_cast<uint32_t>(payload.size()));
        std::string packet(reinterpret_cast<const char*>(&net_len), sizeof(net_len));
        packet.append(payload);
        return SocketUtils::tcp_send_all(fd, packet.data(), packet.size());
    }
} 