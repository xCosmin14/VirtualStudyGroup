#include "networking.h"

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>

#include <QByteArray>
#include <QMetaObject>
#include <QString>
#include <QtEndian>

namespace {

bool writeAll(int fd, const char *data, size_t size) {
    size_t totalSent = 0;

    while (totalSent < size) {
        ssize_t n = ::send(fd, data + totalSent, size - totalSent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        totalSent += static_cast<size_t>(n);
    }
    return true;
}

bool readAll(int fd, char *buffer, size_t size) {
    size_t totalRead = 0;

    while (totalRead < size) {
        ssize_t n = ::read(fd, buffer + totalRead, size - totalRead);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        totalRead += static_cast<size_t>(n);
    }
    return true;
}


QByteArray extractField(const QByteArray &payload, const QByteArray &key) {
    qsizetype pos = payload.indexOf("\r\n");   // sărim peste [RESPONSE]
    if (pos < 0) return {};
    pos += 2;

    while (pos < payload.size()) {
        const qsizetype colon1 = payload.indexOf(':', pos);
        const qsizetype colon2 = payload.indexOf(':', colon1 + 1);
        if (colon1 < 0 || colon2 < 0) return {};

        bool ok = false;
        const qsizetype valStart = colon2 + 1;
        const qsizetype valLen = payload.mid(colon1 + 1, colon2 - colon1 - 1).toLongLong(&ok);
        if (!ok || valLen < 0 || valLen > payload.size() - valStart) return {};

        if (payload.mid(pos, colon1 - pos) == key) return payload.mid(valStart, valLen);
        pos = valStart + valLen + 2;
    }
    return {};
}

}


void SocketSender::doConnect(const QString &address, uint16_t port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        emit errorOccurred(QString::fromUtf8(std::strerror(errno)));
        return;
    }

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(port);

    if (::inet_pton(AF_INET, address.toUtf8().constData(), &server.sin_addr) <= 0) {
        ::close(fd);
        emit errorOccurred(QStringLiteral("Adresă IP invalidă."));
        return;
    }

    if (::connect(fd, reinterpret_cast<sockaddr *>(&server), sizeof(server)) == -1) {
        QString err = QString::fromUtf8(std::strerror(errno));
        ::close(fd);
        emit errorOccurred(err);
        return;
    }

    emit connected(fd);
}

void SocketSender::doSend(int fd, const QByteArray &packet) {
    if (fd == -1) {
        emit errorOccurred(QStringLiteral("Nu e conectat la server."));
        return;
    }

    if (!writeAll(fd, packet.constData(), static_cast<size_t>(packet.size()))) {
        emit errorOccurred(QString::fromUtf8(std::strerror(errno)));
    }
}

void SocketSender::doSendRequest(const QString &address, uint16_t port, const QByteArray &packet, bool quiet) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        if (!quiet) emit errorOccurred(QString::fromUtf8(std::strerror(errno)));
        return;
    }

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(port);

    if (::inet_pton(AF_INET, address.toUtf8().constData(), &server.sin_addr) <= 0) {
        ::close(fd);
        if (!quiet) emit errorOccurred(QStringLiteral("Adresă IP invalidă."));
        return;
    }

    if (::connect(fd, reinterpret_cast<sockaddr *>(&server), sizeof(server)) == -1) {
        QString err = QString::fromUtf8(std::strerror(errno));
        ::close(fd);
        if (!quiet) emit errorOccurred(err);
        return;
    }

    if (!writeAll(fd, packet.constData(), static_cast<size_t>(packet.size()))) {
        QString err = QString::fromUtf8(std::strerror(errno));
        ::close(fd);
        if (!quiet) emit errorOccurred(err);
        return;
    }

    emit connected(fd);
}


NetworkClient::NetworkClient(QObject *parent) : QObject(parent) {
    m_sender = new SocketSender();
    m_sender->moveToThread(&m_sendThread);

    QObject::connect(&m_sendThread, &QThread::finished, m_sender, &QObject::deleteLater);

    QObject::connect(m_sender, &SocketSender::connected, this, [this](int fd) {
        m_sd.store(fd);

        QThread *thread = QThread::create([this, fd]() { receiveLoop(fd); });
        m_recvThreads.insert(fd, thread);

        QObject::connect(thread, &QThread::finished, this, [this, fd, thread]() {
            m_recvThreads.remove(fd);
            int expected = fd;
            m_sd.compare_exchange_strong(expected, -1);
            ::close(fd);
            thread->deleteLater();
            emit disconnected();
        });
        thread->start();

        emit connected();
    });

    QObject::connect(m_sender, &SocketSender::errorOccurred, this, &NetworkClient::socketError);

    m_sendThread.start();
}

NetworkClient::~NetworkClient() {
    for (int fd : m_recvThreads.keys()) ::shutdown(fd, SHUT_RDWR);

    m_sendThread.quit();
    m_sendThread.wait();

    for (auto it = m_recvThreads.cbegin(); it != m_recvThreads.cend(); ++it) {
        it.value()->wait();
        ::close(it.key());
        delete it.value();
    }
}

void NetworkClient::connectToServer(const QString &ip, uint16_t port) {
    QMetaObject::invokeMethod(m_sender, [this, ip, port]() {
        m_sender->doConnect(ip, port);
    }, Qt::QueuedConnection);
}

void NetworkClient::sendPacket(const QByteArray &packet) {
    int fd = m_sd.load();
    QMetaObject::invokeMethod(m_sender, [this, fd, packet]() {
        m_sender->doSend(fd, packet);
    }, Qt::QueuedConnection);
}

void NetworkClient::sendApiRequest(const QString &ip, uint16_t port, const QByteArray &packet, bool quiet) {
    QMetaObject::invokeMethod(m_sender, [this, ip, port, packet, quiet]() {
        m_sender->doSendRequest(ip, port, packet, quiet);
    }, Qt::QueuedConnection);
}

void NetworkClient::receiveLoop(int fd) {
    while (true) {
        quint32 netLen = 0;
        if (!readAll(fd, reinterpret_cast<char *>(&netLen), sizeof(netLen))) {
            break;
        }

        quint32 payloadLen = qFromBigEndian(netLen);
        if (payloadLen == 0 || payloadLen > 10 * 1024 * 1024 + 1024) break;

        QByteArray response(static_cast<int>(payloadLen), '\0');
        if (!readAll(fd, response.data(), payloadLen)) break;


        uint16_t status  = static_cast<uint16_t>(extractField(response, "Status").toUShort());
        QByteArray reqId = extractField(response, "Request-ID");
        QByteArray token = extractField(response, "Device-Token");
        QByteArray uid   = extractField(response, "User-ID");

        QByteArray name  = extractField(response, "Name");
        QByteArray username  = extractField(response, "Username");
        QByteArray photo  = extractField(response, "Photo");
        
        bool ok = false;
        const int id = reqId.toInt(&ok);
        if (!ok) continue;
        switch (id) {
            case REQ_REGISTER:
                emit registerResponse(status);
                break;
            case REQ_LOGIN:
                emit loginResponse(status, QString::fromUtf8(uid), QString::fromUtf8(token));
                break;
            case REQ_LOGIN_CHECK:
                emit loginCheckResponse(status);
                break;
            case REQ_LOGOUT:
                emit logoutResponse(status);
                break;
            case REQ_GET_MY_DATA:
                emit getMyDataResponse(status, name, username, photo);
                break;
            case REQ_CHANGE_USER_DATA:
                emit changeUserDataResponse(status);
                break;
            case REQ_SEARCH_USERS:
                emit searchUsersResponse(status, extractField(response, "Query"), extractField(response, "Users"));
                break;
            case REQ_ADD_FRIEND:
                emit addFriendResponse(status, QString::fromUtf8(extractField(response, "Target-Username")));
                break;
            case REQ_GET_NOTIFICATIONS:
                emit notificationsResponse(status, extractField(response, "Notifications"));
                break;
            case REQ_NOTIFICATION_ACTION:
                emit notificationActionResponse(status);
                break;
            case REQ_GET_FRIENDS:
                emit friendsResponse(status, extractField(response, "Friends"));
                break;
            case REQ_REMOVE_FRIEND:
                emit removeFriendResponse(status);
                break;
            default:
                break;
        }
    }
}