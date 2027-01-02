#pragma once

#include "../networking/networking.h"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <utility>

void appendField(QByteArray &buf, const QByteArray &key, const QByteArray &value);
QJsonObject readSessionObject();

// Cerere către API cu datele sesiunii. false = nu există sesiune salvată
using RequestFields = QList<std::pair<QByteArray, QByteArray>>;
bool sendAuthRequest(NetworkClient *net, const QByteArray &action, RequestId id, const RequestFields &fields = {}, bool quiet = false);

// Starea comună paginilor  și cererile recurente
class AppState : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList notifications MEMBER m_notifications NOTIFY notificationsChanged)   // {id, isRequest, actorUid, title, createdAt, name, photo}, cele noi primele

    private:
        NetworkClient *m_net = nullptr;
        QTimer m_timer;
        QVariantList m_notifications;
        qint64 m_lastId = 0;      // ultima notificare primită; 0 = cere lista întreagă
        qint64 m_sentAfter = 0;
        int m_waitTicks = 0;

        void poll();
        void removeNotification(qint64 id);

    public:
        explicit AppState(NetworkClient *net, QObject *parent = nullptr);

        Q_INVOKABLE void start();
        Q_INVOKABLE void stop();

        Q_INVOKABLE void answerFriendRequest(qint64 id, const QString &actorUid, bool accept);
        Q_INVOKABLE void dismissNotification(qint64 id);
        Q_INVOKABLE void dismissAllNotifications();   // cererile de prietenie rămân până primesc răspuns

    signals:
        void notificationsChanged();
        void friendsChanged();   // lista de prieteni s-a putut schimba
};
