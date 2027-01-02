#pragma once

#include <QHash>
#include <QObject>
#include <QThread>
#include <QByteArray>
#include <QString>

#include <atomic>
#include <cstdint>

enum RequestId {
    REQ_REGISTER = 1, REQ_LOGIN, REQ_LOGIN_CHECK, REQ_LOGOUT,
    REQ_GET_MY_DATA, REQ_CHANGE_USER_DATA, REQ_SEARCH_USERS,
    REQ_ADD_FRIEND, REQ_GET_NOTIFICATIONS, REQ_NOTIFICATION_ACTION, REQ_GET_FRIENDS, REQ_REMOVE_FRIEND
};

class SocketSender : public QObject {
    Q_OBJECT

    public:
        explicit SocketSender(QObject *parent = nullptr) : QObject(parent) {}

    public slots:
        void doConnect(const QString &address, uint16_t port);
        void doSend(int fd, const QByteArray &packet);
        void doSendRequest(const QString &address, uint16_t port, const QByteArray &packet, bool quiet);

    signals:
        void connected(int fd);
        void errorOccurred(const QString &reason);
};

class NetworkClient : public QObject {
    Q_OBJECT

    private:
        std::atomic<int> m_sd{-1};

        QThread m_sendThread;
        QHash<int, QThread *> m_recvThreads;  
        SocketSender *m_sender = nullptr;

        void receiveLoop(int fd);

    public:
        explicit NetworkClient(QObject *parent = nullptr);
        ~NetworkClient() override;

        void connectToServer(const QString &ip, uint16_t port);
        void sendPacket(const QByteArray &packet);
        bool isConnected() const { return m_sd.load() != -1; }
        // quiet = fără socketError, pentru cererile recurente
        void sendApiRequest(const QString &ip, uint16_t port, const QByteArray &packet, bool quiet = false);

    signals:
        void connected();
        void disconnected();
        void socketError(const QString &message);

        void registerResponse(uint16_t statusCode);
        void loginResponse(uint16_t statusCode, const QString &uid, const QString &deviceToken);
        void logoutResponse(uint16_t statusCode);
        void loginCheckResponse(uint16_t statusCode);
        void chatPacketReceived(const QByteArray &payload);
        void getMyDataResponse(uint16_t statusCode, const QString name, const QString username, const QByteArray &photo);
        void changeUserDataResponse(uint16_t statusCode);
        void searchUsersResponse(uint16_t statusCode, const QByteArray &query, const QByteArray &users);
        void addFriendResponse(uint16_t statusCode, const QString &targetUsername);
        void notificationsResponse(uint16_t statusCode, const QByteArray &notifications);
        void notificationActionResponse(uint16_t statusCode);
        void friendsResponse(uint16_t statusCode, const QByteArray &friends);
        void removeFriendResponse(uint16_t statusCode);
};