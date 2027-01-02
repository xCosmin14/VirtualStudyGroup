#include "./socket_utils/socket_utils.h"

#include "./protocol.h"

#include "./accounts/accounts.h"
#include "./chat_aux/chat_aux.h"
#include "./chat_main/chat_main.h"
#include "./file_transfer/file_transfer.h"

#include "./db_utils/db_utils.h"
#include "./db_utils/queries.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <malloc.h>
#include <new>
#include <pthread.h>
#include <queue>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <unordered_map>


#define API_SERVER_PORT 6767
#define AUX_SERVER_PORT 6768
#define FILE_SERVER_PORT 6769

#define API_THREAD_POOL_SIZE 3
#define MAX_PENDING_CONNS 128

static inline int64_t now_ms() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

static bool listener_paused = false;
static int64_t listener_resume_ms = 0;

using protocol::Conn;
using protocol::PacketBuilder;
using protocol::ParsedPacket;
using protocol::Progress;
using protocol::Status;

struct ActionEntry {
    protocol::ActionHandler handler;
    bool requires_auth, accepts_image;
};

static const std::unordered_map<std::string_view, ActionEntry> action_map = {
    {"LOGIN",            {&UserHandlers::login,            false, false}},
    {"LOGIN_CHECK",      {&UserHandlers::login_check,      false, false}},
    {"LOGOUT",           {&UserHandlers::logout,           true,  false}},
    {"REGISTER",         {&UserHandlers::register_user,    false, false}},
    {"GET_MY_DATA",      {&UserHandlers::get_my_data,      true,  false}},
    {"CHANGE_USER_DATA", {&UserHandlers::change_user_data, true,  true}},
    {"SEARCH_USERS",     {&UserHandlers::search_users,     true,  false}},
    
    {"ADD_FRIEND",            {&FriendsHandlers::add_friend,            true, false}},
    {"REMOVE_FRIEND",         {&FriendsHandlers::remove_friend,         true, false}},
    {"ANSWER_FRIEND_REQUEST", {&FriendsHandlers::answer_friend_request, true, false}},
    {"DISMISS_NOTIFICATION",  {&FriendsHandlers::dismiss_notification,  true, false}},
    {"DISMISS_ALL_NOTIFICATIONS", {&FriendsHandlers::dismiss_all_notifications, true, false}},
    {"GET_NOTIFICATIONS", {&FriendsHandlers::get_notifications, true, false}},
    {"GET_FRIENDS", {&FriendsHandlers::get_friends, true, false}},
    
    {"GET_GROUPS",          {&AuxChatHandlers::get_groups,          true, false}},
    {"CREATE_GROUP",        {&AuxChatHandlers::create_group,        true, true}},
    {"DELETE_GROUP",        {&AuxChatHandlers::delete_group,        true, false}},
    {"LEAVE_GROUP",         {&AuxChatHandlers::leave_group,         true, false}},
    {"ADD_TO_GROUP",        {&AuxChatHandlers::add_to_group,        true, false}},
    {"CHANGE_DETAILS",      {&AuxChatHandlers::change_details,      true, true}},
    {"SEARCH_MESSAGES",     {&AuxChatHandlers::search_messages,     true, false}},

    {"SEND_MESSAGE",        {&MainChatHandlers::send_message,        true, false}},
    {"DELETE_MESSAGE",      {&MainChatHandlers::delete_message,      true, false}},
    {"GET_MESSAGES",        {&MainChatHandlers::get_messages,        true, false}},
    {"GET_PINNED_MESSAGES", {&MainChatHandlers::get_pinned_messages, true, false}},
    {"PIN_MESSAGE",         {&MainChatHandlers::pin_message,         true, false}},


    {"CREATE_TASK",         {&TaskHandlers::create_task, true, false}},
    {"DELETE_TASK",         {&TaskHandlers::delete_task, true, false}},
    {"TOGGLE_TASK",         {&TaskHandlers::toggle_task, true, false}},


    {"GET_FILES",       {&FileHandlers::get_files,       true, false}},
    {"GET_NOTEBOOKS",   {&FileHandlers::get_notebooks,   true, false}},
    {"CREATE_NOTEBOOK", {&FileHandlers::create_notebook, true, false}},
    {"DELETE_NOTEBOOK", {&FileHandlers::delete_notebook,       true, false}},
    {"UPLOAD_FILE",     {&FileHandlers::upload_file,       true, false}},
};

static pthread_t api_pool[API_THREAD_POOL_SIZE];
static std::queue<Conn*> api_client_queue;
static pthread_mutex_t api_queue_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t api_queue_cond = PTHREAD_COND_INITIALIZER;

static Conn* pending_head = nullptr;
static Conn* pending_tail = nullptr;
static size_t pending_count = 0;

static void pending_link(Conn* c) {
    c->prev = pending_tail;
    c->next = nullptr;
    if (pending_tail != nullptr) pending_tail->next = c;
    else pending_head = c;
    pending_tail = c;
    pending_count++;
}

static void pending_unlink(Conn* c) {
    if (c->prev != nullptr) c->prev->next = c->next;
    else pending_head = c->next;

    if (c->next != nullptr) c->next->prev = c->prev;
    else pending_tail = c->prev;

    c->prev = nullptr;
    c->next = nullptr;
    pending_count--;
}

// Refuzăm pachetele de peste 4 KB pentru acțiuni fără imagini
static bool exceeds_action_limit(const Conn* c) {
    if (c->payload_len <= protocol::MAX_PACKET_SIZE_NO_IMG) return false;

    std::string_view head(c->payload.data(), std::min(c->payload_read, MAX_ACTION_LEN + 2));
    size_t end = head.find(']');
    if (end == std::string_view::npos) return head.size() == MAX_ACTION_LEN + 2;

    auto it = action_map.find(head.substr(1, end - 1));
    return it == action_map.end() || !it->second.accepts_image;
}

static void drop_conn(Conn* c) {
    if (c == nullptr) return;
    if (c->fd >= 0) close(c->fd);
    delete c;
}

static int ms_until(int64_t deadline_ms) {
    int64_t diff = deadline_ms - now_ms();
    return diff > 0 ? static_cast<int>(diff) : 0;
}

static void set_blocking_mode(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags != -1) fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
}

static bool enqueue_api_client(Conn* c) {
    pthread_mutex_lock(&api_queue_mutex);
    bool ok = api_client_queue.size() < 64;
    if (ok) {
        api_client_queue.push(c);
        pthread_cond_signal(&api_queue_cond);
    }
    pthread_mutex_unlock(&api_queue_mutex);
    return ok;
}

static Conn* dequeue_api_client() {
    pthread_mutex_lock(&api_queue_mutex);
    while (api_client_queue.empty()) {
        pthread_cond_wait(&api_queue_cond, &api_queue_mutex);
    }
    Conn* c = api_client_queue.front();
    api_client_queue.pop();
    pthread_mutex_unlock(&api_queue_mutex);
    return c;
}

static void process_client_packet(Conn* c) {
    SocketUtils::set_timeouts(c->fd, 5000, 5000);

    ParsedPacket pkt;
    if (!protocol::parse_packet(c->payload, pkt)) {
        PacketBuilder res("0", Status::BAD_REQUEST);
        res.set_status(Status::BAD_REQUEST, "Malformed packet");
        protocol::send_packet(c->fd, res.build());
        drop_conn(c);
        return;
    }

    std::string_view req_id = pkt.get("Request-ID", "0");
    PacketBuilder res(req_id, Status::OK);

    auto it = action_map.find(pkt.action);
    if (it == action_map.end()) {
        res.set_status(Status::NOT_FOUND, "Unknown action");
        protocol::send_packet(c->fd, res.build());
        drop_conn(c);
        return;
    }

    const ActionEntry& entry = it->second;

    // 1. Verificăm limita de dimensiune specifică acțiunii (4 KB vs 10 MB)
    if (!entry.accepts_image && c->payload.size() > protocol::MAX_PACKET_SIZE_NO_IMG) {
        res.set_status(Status::PAYLOAD_TOO_LARGE, "Packet exceeds 4KB limit");
        protocol::send_packet(c->fd, res.build());
        drop_conn(c);
        return;
    }

    if (entry.requires_auth) {
        std::string_view logged = pkt.get("Logged");
        std::string_view user   = pkt.get("User-ID");
        std::string_view token  = pkt.get("Device-Token");

        if (
            (logged != "1" || user.empty() || token.size() != 32) ||
            queries::check_logged_in(DB::conn(), user, token) != Status::OK
        ) {
            res.set_status(Status::UNAUTHORIZED, "Invalid session or token");
            protocol::send_packet(c->fd, res.build());
            drop_conn(c);
            return;
        }
    }

    entry.handler(pkt, res);

    protocol::send_packet(c->fd, res.build());
    drop_conn(c);
}

static void* api_worker_thread(void* arg) {
    (void)arg;

    while (true) {
        Conn* c = dequeue_api_client();
        if (c != nullptr) process_client_packet(c);
    }
    return nullptr;
}

static void accept_ready(int server_fd, int ep) {
    while (true) {
        sockaddr_in client{};
        int client_socket = SocketUtils::tcp_accept(server_fd, client, true); // non-blocking

        if (client_socket < 0) {
            if (errno == EMFILE || errno == ENFILE || errno == ENOBUFS || errno == ENOMEM) {
                epoll_event pause_ev{}; pause_ev.events = 0; pause_ev.data.ptr = nullptr;
                epoll_ctl(ep, EPOLL_CTL_MOD, server_fd, &pause_ev);
                listener_paused = true;
                listener_resume_ms = now_ms() + 100;
            }
            break;
        }

        if (pending_count >= MAX_PENDING_CONNS) {
            close(client_socket);
            continue;
        }

        Conn* c = new (std::nothrow) Conn();
        if (c == nullptr) {
            close(client_socket);
            continue;
        }

        c->fd = client_socket;
        c->peer = client;
        c->deadline_ms = now_ms() + 10000;

        epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.ptr = c;
        if (epoll_ctl(ep, EPOLL_CTL_ADD, client_socket, &ev) < 0) {
            drop_conn(c);
            continue;
        }

        pending_link(c);
    }
}

SocketUtils::server_descriptor create_api_server() {
    SocketUtils::server_descriptor server = SocketUtils::tcp_server(API_SERVER_PORT, "API Server", "");
    if (server.socket_descriptor < 0) return {-1, "", transport_protocol::TCP};

    if (!SocketUtils::set_nonblocking(server.socket_descriptor)) {
        SocketUtils::close_server(server);
        return {-1, "", transport_protocol::TCP};
    }

    int ep = epoll_create1(EPOLL_CLOEXEC);
    if (ep < 0) {
        SocketUtils::close_server(server);
        return {-1, "", transport_protocol::TCP};
    }

    epoll_event listen_ev{};
    listen_ev.events = EPOLLIN;
    listen_ev.data.ptr = nullptr;
    if (epoll_ctl(ep, EPOLL_CTL_ADD, server.socket_descriptor, &listen_ev) < 0) {
        close(ep);
        SocketUtils::close_server(server);
        return {-1, "", transport_protocol::TCP};
    }

    for (int i = 0; i < API_THREAD_POOL_SIZE; i++) {
        if (pthread_create(&api_pool[i], nullptr, api_worker_thread, nullptr) != 0) {
            fprintf(stderr, "[create_api_server] Failed to create worker thread %d\n", i);
            close(ep);
            SocketUtils::close_server(server);
            return {-1, "", transport_protocol::TCP};
        }
        pthread_detach(api_pool[i]);
    }

    epoll_event events[64];

    while (true) {
        int timeout_ms = pending_head ? ms_until(pending_head->deadline_ms) + 1 : -1;
        if (listener_paused) {
            int pause_left = ms_until(listener_resume_ms) + 1;
            if (timeout_ms < 0 || pause_left < timeout_ms) timeout_ms = pause_left;
        }

        int n = epoll_wait(ep, events, 64, timeout_ms);

        for (int i = 0; i < n; i++) {
            Conn* c = static_cast<Conn*>(events[i].data.ptr);
            if (c == nullptr) {
                accept_ready(server.socket_descriptor, ep);
                continue;
            }

            Status status = Status::OK;
            switch (protocol::feed_packet(*c, status)) {
                case Progress::NEED_MORE:
                    if (!exceeds_action_limit(c)) break;
                    [[fallthrough]];
                case Progress::FAILED:
                    epoll_ctl(ep, EPOLL_CTL_DEL, c->fd, nullptr);
                    pending_unlink(c);
                    drop_conn(c);
                    break;
                case Progress::COMPLETE:
                    epoll_ctl(ep, EPOLL_CTL_DEL, c->fd, nullptr);
                    pending_unlink(c);
                    set_blocking_mode(c->fd);
                    if (!enqueue_api_client(c)) drop_conn(c);
                    break;
            }
        }

        int64_t current_ms = now_ms();
        while (pending_head && pending_head->deadline_ms <= current_ms) {
            Conn* expired = pending_head;
            epoll_ctl(ep, EPOLL_CTL_DEL, expired->fd, nullptr);
            pending_unlink(expired);
            drop_conn(expired);
        }

        if (listener_paused && current_ms >= listener_resume_ms) {
            epoll_event ev{}; ev.events = EPOLLIN; ev.data.ptr = nullptr;
            epoll_ctl(ep, EPOLL_CTL_MOD, server.socket_descriptor, &ev);
            listener_paused = false;
        }
    }

    return server;
}


SocketUtils::server_descriptor create_aux_server() {
    SocketUtils::server_descriptor server = SocketUtils::tcp_server(AUX_SERVER_PORT, "AUX Server", "");
    if (server.socket_descriptor < 0) return {-1, "", transport_protocol::TCP};

    if (!SocketUtils::set_nonblocking(server.socket_descriptor)) {
        SocketUtils::close_server(server);
        return {-1, "", transport_protocol::TCP};
    }

    int ep = epoll_create1(EPOLL_CLOEXEC);
    if (ep < 0) {
        SocketUtils::close_server(server);
        return {-1, "", transport_protocol::TCP};
    }

    /*TODO*/
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    // Păstrăm memoria eliberată de poze pentru cererile următoare, în loc s-o dăm înapoi sistemului
    mallopt(M_MMAP_THRESHOLD, 4 * 1024 * 1024);
    mallopt(M_TRIM_THRESHOLD, 8 * 1024 * 1024);

    if (!DB::init()) {
        fprintf(stderr, "Database initialization failed\n");
        return 1;
    }

    std::error_code ec;
    std::filesystem::create_directories("files/profile_photos/users", ec);
    if (ec) fprintf(stderr, "Cannot create files/profile_photos/users: %s\n", ec.message().c_str());
    std::filesystem::create_directories("files/profile_photos/groups", ec);
    if (ec) fprintf(stderr, "Cannot create files/profile_photos/groups: %s\n", ec.message().c_str());

    if (create_api_server().socket_descriptor < 0) {
        fprintf(stderr, "[main::create_api_server] API Server failed to start\n");
        return 1;
    }

    return 0;
}