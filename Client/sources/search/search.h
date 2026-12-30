#pragma once

#include "../networking/networking.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class Search : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList users MEMBER m_users NOTIFY resultsChanged)   // {username, name, related, photo}
    Q_PROPERTY(QString message MEMBER m_message NOTIFY resultsChanged)    // eroare sau "niciun rezultat"
    Q_PROPERTY(QVariantMap friendRequests MEMBER m_friendRequests NOTIFY friendRequestsChanged)   // username -> cod răspuns, 0 = se trimite

    private:
        NetworkClient *m_net = nullptr;
        QString m_query;
        QVariantList m_users;
        QString m_message;
        QVariantMap m_friendRequests;

        void setResults(const QVariantList &users, const QString &message);
        void setFriendRequest(const QString &username, int status);
        bool sendRequest(const QByteArray &action, RequestId id, const QByteArray &key, const QByteArray &value);

    public:
        explicit Search(NetworkClient *net, QObject *parent = nullptr);

        Q_INVOKABLE void searchUsers(const QString &text);   // text gol = golește rezultatele
        Q_INVOKABLE void addFriend(const QString &username);

    signals:
        void resultsChanged();
        void friendRequestsChanged();
};
