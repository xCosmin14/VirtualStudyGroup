#pragma once

#include "../auth/auth_errors.h"
#include "../networking/networking.h"

#include <QObject>
#include <QString>
#include <QUrl>

class Settings : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name MEMBER m_name NOTIFY myDataChanged)
    Q_PROPERTY(QString username MEMBER m_username NOTIFY myDataChanged)
    Q_PROPERTY(QString photo MEMBER m_photo NOTIFY myDataChanged)
    Q_PROPERTY(QString errorMessage MEMBER m_error NOTIFY errorMessageChanged)

    private:
        NetworkClient *m_net = nullptr;
        QString m_name, m_username;
        QString m_photo;
        QString m_error;

        void setErrorMessage(const QString &message);

    public:
        explicit Settings(NetworkClient *net, QObject *parent = nullptr);

        Q_INVOKABLE void getMyData();
        Q_INVOKABLE void changeUserData(
            const QString &newUsername, const QString &newName,
            const QString &newPassword, const QString &confirmPassword
        );
        Q_INVOKABLE void changePhoto(const QUrl &file);

    signals:
        void myDataChanged();
        void errorMessageChanged();
        void userDataSaved();
};
