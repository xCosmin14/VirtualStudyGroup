#pragma once

#include "../networking/networking.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>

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
};
