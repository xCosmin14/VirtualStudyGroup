#include "search.h"
#include "../auth/login.h"

#include <QJsonObject>
#include <QtEndian>

void Search::setResults(const QVariantList &users, const QString &message) {
    m_users = users;
    m_message = message;
    emit resultsChanged();
}

void Search::setFriendRequest(const QString &username, int status) {
    m_friendRequests[username] = status;
    emit friendRequestsChanged();
}

Search::Search(NetworkClient *net, QObject *parent) : QObject(parent), m_net(net) {
    if (m_net == nullptr) return;

    QObject::connect(
        m_net, &NetworkClient::searchUsersResponse, this,
        [this](uint16_t status, const QByteArray &query, const QByteArray &users) {
            if (m_query.isEmpty()) return;
            if (status == 401) return setResults({}, tr("Sesiunea a expirat. Conectează-te din nou."));
            if (status != 200) return setResults({}, tr("Eroare server (cod %1).").arg(status));

            if (query != m_query.toUtf8()) return;

            QVariantList list;
            for (const QByteArray &user : users.split('\x1E')) {
                const QList<QByteArray> parts = user.split('\x1F');
                if (parts.size() != 4) continue;
                list.append(QVariantMap{
                    {"username", QString::fromUtf8(parts[0])},
                    {"name",     QString::fromUtf8(parts[1])},
                    {"related",  parts[2] == "1"},   // prieteni sau cerere în așteptare
                    {"photo",    parts[3].isEmpty() ? QString() : "data:image/png;base64," + QString::fromLatin1(parts[3])}
                });
            }

            m_friendRequests.removeIf([](QVariantMap::iterator it) { return it.value().toInt() != 0; });
            emit friendRequestsChanged();
            setResults(list, list.isEmpty() ? tr("Niciun utilizator găsit.") : QString());
        }
    );

    QObject::connect(
        m_net, &NetworkClient::addFriendResponse, this,
        [this](uint16_t status, const QString &username) {
            // Lipsește din listă dacă între timp s-a golit căutarea (ex. logout)
            if (m_friendRequests.contains(username)) setFriendRequest(username, status);
        }
    );

    QObject::connect(m_net, &NetworkClient::socketError, this, [this](const QString &err) {
        // Cererile netrimise se pot încerca din nou
        m_friendRequests.removeIf([](QVariantMap::iterator it) { return it.value().toInt() == 0; });
        emit friendRequestsChanged();
        if (!m_query.isEmpty()) setResults({}, tr("Eroare conexiune: %1").arg(err));
    });
}

void Search::searchUsers(const QString &text) {
    if (m_net == nullptr) return;

    m_query = text.trimmed().normalized(QString::NormalizationForm_C);
    if (m_query.isEmpty()) {
        m_friendRequests.clear();
        emit friendRequestsChanged();
        return setResults({}, QString());
    }
    if (m_query.length() > 32) {
        m_query.clear();
        return setResults({}, tr("Niciun utilizator găsit."));
    }

    sendRequest("[SEARCH_USERS]\r\n", REQ_SEARCH_USERS, "Query", m_query.toUtf8());
}

void Search::addFriend(const QString &username) {
    if (m_net == nullptr) return;
    if (sendRequest("[ADD_FRIEND]\r\n", REQ_ADD_FRIEND, "Target-Username", username.toUtf8()))
        setFriendRequest(username, 0);
}

bool Search::sendRequest(const QByteArray &action, RequestId id, const QByteArray &key, const QByteArray &value) {
    const QJsonObject obj  = readSessionObject();
    const QByteArray uid   = obj.value(QStringLiteral("uid")).toString().toUtf8();
    const QByteArray token = obj.value(QStringLiteral("device_token")).toString().toUtf8();
    if (uid.isEmpty() || token.isEmpty()) return false;

    QByteArray body;
    body.reserve(256);
    body.append(action);
    appendField(body, "Version",      "1");
    appendField(body, "Request-ID",   QByteArray::number(id));
    appendField(body, "Logged",       "1");
    appendField(body, "User-ID",      uid);
    appendField(body, "Device-Token", token);
    appendField(body, key,            value);

    const quint32 netTotalLen = qToBigEndian(static_cast<quint32>(body.size()));

    QByteArray packet;
    packet.reserve(static_cast<int>(sizeof(netTotalLen)) + body.size());
    packet.append(reinterpret_cast<const char*>(&netTotalLen), sizeof(netTotalLen));
    packet.append(body);
    body.fill('\0');

    m_net->sendApiRequest("127.0.0.1", 6767, packet);
    packet.fill('\0');
    return true;
}
