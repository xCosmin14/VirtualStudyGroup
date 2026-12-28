#include "socket_utils.h"

#include <string>
#include <cstring>
#include <cstdio>

#include <cerrno>
#include <unistd.h>
#include <fcntl.h>

#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>


static bool fill_bind_addr(sockaddr_in& addr, in_port_t port, const char* bind_ip) {
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    /* bind_ip: nullptr = 0.0.0.0 ; "127.0.0.1" pentru socket-ul intern dintre servere.*/
    if (bind_ip == nullptr || bind_ip[0] == '\0') {
        addr.sin_addr.s_addr = INADDR_ANY;
        return true;
    }
    return inet_pton(AF_INET, bind_ip, &addr.sin_addr) == 1;
}


SocketUtils::server_descriptor SocketUtils::tcp_server(in_port_t PORT, std::string name, const char* bind_ip) {
    int tcp_socket;
    struct sockaddr_in addr;

    if (!fill_bind_addr(addr, PORT, bind_ip)) {
        fprintf(stderr, "[SocketUtils::tcp_server - %s] Invalid bind address '%s'\n", name.c_str(), bind_ip);
        return {-1, name, transport_protocol::TCP};
    }

    tcp_socket = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (tcp_socket < 0) {
        fprintf(stderr, "[SocketUtils::tcp_server - %s] Socket creation failed\n", name.c_str());
        return {-1, name, transport_protocol::TCP};
    }

    if (setsockopt(tcp_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        fprintf(stderr, "[SocketUtils::tcp_server - %s] setsockopt failed\n", name.c_str());
        close(tcp_socket);
        return {-1, name, transport_protocol::TCP};
    }


    if (bind(tcp_socket, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        fprintf(stderr, "[SocketUtils::tcp_server - %s] Bind failed\n", name.c_str());
        close(tcp_socket);
        return {-1, name, transport_protocol::TCP};
    }

    if (listen(tcp_socket, SOMAXCONN) < 0) {
        fprintf(stderr, "[SocketUtils::tcp_server - %s] Listen failed\n", name.c_str());
        close(tcp_socket);
        return {-1, name, transport_protocol::TCP};
    }


    printf("%s listening on port %u\n", name.c_str(), PORT);
    return {tcp_socket, name, transport_protocol::TCP};
}


SocketUtils::server_descriptor SocketUtils::udp_server(in_port_t PORT, std::string name, const char* bind_ip) {
    int udp_socket;
    struct sockaddr_in addr;

    if (!fill_bind_addr(addr, PORT, bind_ip)) {
        fprintf(stderr, "[SocketUtils::udp_server - %s] Invalid bind address '%s'\n", name.c_str(), bind_ip);
        return {-1, name, transport_protocol::UDP};
    }

    udp_socket = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (udp_socket < 0) {
        fprintf(stderr, "[SocketUtils::udp_server - %s] Socket creation failed\n", name.c_str());
        return {-1, name, transport_protocol::UDP};
    }

    if (bind(udp_socket, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        fprintf(stderr, "[SocketUtils::udp_server - %s] Bind failed\n", name.c_str());
        close(udp_socket);
        return {-1, name, transport_protocol::UDP};
    }

    printf("%s listening on port %u\n", name.c_str(), PORT);
    return {udp_socket, name, transport_protocol::UDP};
}


bool SocketUtils::close_server(SocketUtils::server_descriptor& s) {
    if (s.socket_descriptor < 0) return true; 

    int fd = s.socket_descriptor;
    s.socket_descriptor = -1; 

    if (close(fd) == -1) {
        fprintf(stderr, "[SocketUtils::close_server] %s server '%s' failed to close: %s\n",
            (s.tp == transport_protocol::TCP ? "TCP" : "UDP"), s.name.c_str(),
            strerror(errno));
        
        return false;
    }

    return true;
}


bool SocketUtils::set_nonblocking(int fd) {
    if (fd < 0) return false;
    
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        fprintf(stderr, "[SocketUtils::set_nonblocking] fcntl(F_GETFL) failed on fd %d: %s\n",
            fd, strerror(errno));
        
        return false;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        fprintf(stderr, "[SocketUtils::set_nonblocking] fcntl(F_SETFL) failed on fd %d: %s\n",
            fd, strerror(errno));
        
        return false;
    }

    return true;
}


bool SocketUtils::set_timeouts(int fd, unsigned int recv_ms, unsigned int send_ms) {
    if (fd < 0) return false;

    struct timeval rcv_tv;
    rcv_tv.tv_sec = recv_ms / 1000;
    rcv_tv.tv_usec = (recv_ms % 1000) * 1000;

    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv)) == -1) {
        fprintf(stderr, "[SocketUtils::set_timeouts] SO_RCVTIMEO failed on fd %d: %s\n",
            fd, strerror(errno));
        
            return false;
    }
    
    struct timeval snd_tv;
    snd_tv.tv_sec = send_ms / 1000;
    snd_tv.tv_usec = (send_ms % 1000) * 1000;

    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &snd_tv, sizeof(snd_tv)) == -1) {
        fprintf(stderr, "[SocketUtils::set_timeouts] SO_SNDTIMEO failed on fd %d: %s\n",
            fd, strerror(errno));
        
        return false;
    }
    
    return true;
}


bool SocketUtils::set_nodelay(int fd) {
    if (fd < 0) return false;

    if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt)) == -1) {
        fprintf(stderr, "[SocketUtils::set_nodelay] TCP_NODELAY failed on fd %d: %s\n",
            fd, strerror(errno));

        return false;
    }

    return true;
}


bool SocketUtils::set_keepalive(int fd, int idle_s, int interval_s, int count) {
    if (fd < 0) return false;

    if (setsockopt(fd, SOL_SOCKET,  SO_KEEPALIVE,  &opt,        sizeof(opt))        == -1 ||
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE,  &idle_s,     sizeof(idle_s))     == -1 ||
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval_s, sizeof(interval_s)) == -1 ||
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT,   &count,      sizeof(count))      == -1) {
        fprintf(stderr, "[SocketUtils::set_keepalive] failed on fd %d: %s\n", fd, strerror(errno));

        return false;
    }

    return true;
}


int SocketUtils::tcp_accept(int server_fd, sockaddr_in& client_addr, bool nonblocking) {
    if (server_fd < 0) return -1;

    const int flags = SOCK_CLOEXEC | (nonblocking ? SOCK_NONBLOCK : 0);
    
    while (true) {
        socklen_t addr_len = sizeof(client_addr);
        memset(&client_addr, 0, sizeof(client_addr));

        int client_fd = accept4(server_fd, reinterpret_cast<struct sockaddr*>(&client_addr), &addr_len, flags);
        if (client_fd >= 0) {
            set_nodelay(client_fd);

            return client_fd;
        }

        if (errno == EINTR || errno == ECONNABORTED) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return -1; 
        
        int e = errno;
        fprintf(stderr, "[SocketUtils::tcp_accept] Failed on fd %d: %s\n", server_fd, strerror(e));
        errno = e;

        return -1;
    }
}


bool SocketUtils::tcp_send_all(int client_fd, const void* buffer, size_t length, size_t* bytes_sent) {
    if (bytes_sent) *bytes_sent = 0;
    if (client_fd < 0 || (buffer == nullptr && length > 0)) return false;
    if (length == 0) return true;

    const uint8_t* correct_buf = static_cast<const uint8_t*>(buffer);
    size_t total_sent = 0;

    while (total_sent < length) {
        ssize_t sent = send(client_fd, correct_buf + total_sent, length - total_sent, MSG_NOSIGNAL);

        if (sent > 0) {
            total_sent += static_cast<size_t>(sent);
            if (bytes_sent) *bytes_sent = total_sent;
            continue;
        }
        if (sent == 0) return false;   

        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return false;   /* timeout (SO_SNDTIMEO); errno pastrat */
        
        fprintf(stderr, "[SocketUtils::tcp_send_all] Failed on fd %d: %s\n", client_fd, strerror(errno));
        return false;
    }

    return true;
}

bool SocketUtils::tcp_recv_exact(int client_fd, void* buffer, size_t length) {
    if (client_fd < 0 || (buffer == nullptr && length > 0)) return false;
    if (length == 0) return true;

    uint8_t* correct_buf = static_cast<uint8_t*>(buffer);
    size_t total_received = 0;

    while (total_received < length) {
        ssize_t received = recv(client_fd, correct_buf + total_received, length - total_received, 0);

        if (received > 0) {
            total_received += static_cast<size_t>(received);
            continue;
        }
        if (received == 0) return false;

        if (errno == EAGAIN || errno == EWOULDBLOCK) return false;
        if (errno == EINTR) continue;

        fprintf(stderr, "[SocketUtils::tcp_recv_exact] Failed on fd %d: %s\n", client_fd, strerror(errno));
        return false;
    }

    return true;
}
        
bool SocketUtils::tcp_send_file(int client_fd, int file_fd, size_t file_size) {
    (void)client_fd;
    (void)file_fd;
    (void)file_size;
    return false;
}


ssize_t SocketUtils::tcp_recv_some(int fd, void* buffer, size_t max_len) {
    if (fd < 0 || buffer == nullptr || max_len == 0) {
        errno = EINVAL;
        return -1;
    }

    while (true) {
        ssize_t received = recv(fd, buffer, max_len, 0);
        if (received >= 0) return received; 

        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ECONNRESET) return -1; 

        int e = errno;
        fprintf(stderr, "[SocketUtils::tcp_recv_some] Failed on fd %d: %s\n", fd, strerror(e));
        errno = e;
        return -1;
    }
}


ssize_t SocketUtils::tcp_send_some(int fd, const void* buffer, size_t length) {
    if (fd < 0 || buffer == nullptr || length == 0) {
        errno = EINVAL;
        return -1;
    }

    while (true) {
        ssize_t sent = send(fd, buffer, length, MSG_NOSIGNAL);
        if (sent >= 0) return sent;

        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EPIPE || errno == ECONNRESET) return -1;   /* cazuri normale: fara log */

        int e = errno;
        fprintf(stderr, "[SocketUtils::tcp_send_some] Failed on fd %d: %s\n", fd, strerror(e));
        errno = e;
        return -1;
    }
}


bool SocketUtils::udp_send_to(int udp_fd, const void* buffer, size_t length, const sockaddr_in& dest_addr) {
    if (udp_fd < 0 || buffer == nullptr || length == 0) return false;

    while (true) {
        ssize_t sent = sendto(
            udp_fd, buffer, length, 0,
            reinterpret_cast<const struct sockaddr*>(&dest_addr), sizeof(dest_addr)
        );

        if (sent >= 0) return (static_cast<size_t>(sent) == length);

        if (errno == EINTR) continue;        
        if (errno == EAGAIN || errno == EWOULDBLOCK) return false;

        fprintf(stderr, "[SocketUtils::udp_send_to] Failed on fd %d: %s\n",
            udp_fd, strerror(errno));
        return false;
    }
}
        
ssize_t SocketUtils::udp_recv_from(int udp_fd, void* buffer, size_t max_len, sockaddr_in& sender_addr) {
    if (udp_fd < 0 || buffer == nullptr || max_len == 0) return -1;
    
    while (true) {
        socklen_t sender_len = sizeof(sender_addr);
        memset(&sender_addr, 0, sizeof(sender_addr));
        
        ssize_t received = recvfrom(
            udp_fd, buffer, max_len, 0, 
            reinterpret_cast<struct sockaddr*>(&sender_addr), &sender_len
        );
        if (received >= 0) return received;

        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return -1;

        fprintf(stderr, "[SocketUtils::udp_recv_from] Failed on fd %d: %s\n",
            udp_fd, strerror(errno));
        return -1;
    }
}