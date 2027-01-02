#pragma once

#include "../networking/networking.h"

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>

class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name MEMBER m_name NOTIFY myDataChanged)
    Q_PROPERTY(QString username MEMBER m_username NOTIFY myDataChanged)
    Q_PROPERTY(QString photo MEMBER m_photo NOTIFY myDataChanged)
    Q_PROPERTY(QString errorMessage MEMBER m_error NOTIFY errorMessageChanged)
    Q_PROPERTY(QVariantList friends MEMBER m_friends NOTIFY friendsChanged)   // {uid, username, name, photo}

    private:
        NetworkClient *m_net = nullptr;
        QString m_name, m_username;
        QString m_photo;
        QString m_error;
        QVariantList m_friends;

        void setErrorMessage(const QString &message);

    public:
        explicit Settings(NetworkClient *net, QObject *parent = nullptr);

        Q_INVOKABLE void getMyData();
        Q_INVOKABLE void changeUserData(
            const QString &newUsername, const QString &newName,
            const QString &newPassword, const QString &confirmPassword
        );
        Q_INVOKABLE void changePhoto(const QUrl &file);
        Q_INVOKABLE void get_friends();
        Q_INVOKABLE void remove_friend(const QString &uid);

    signals:
        void myDataChanged();
        void errorMessageChanged();
        void userDataSaved();
        void friendsChanged();
};
