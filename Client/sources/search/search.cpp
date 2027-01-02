#include "search.h"
#include "../state/appstate.h"

#include <QVariantMap>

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

    sendAuthRequest(m_net, "SEARCH_USERS", REQ_SEARCH_USERS, {{"Query", m_query.toUtf8()}});
}

void Search::addFriend(const QString &username) {
    if (m_net == nullptr) return;
    if (sendAuthRequest(m_net, "ADD_FRIEND", REQ_ADD_FRIEND, {{"Target-Username", username.toUtf8()}}))
        setFriendRequest(username, 0);
}
