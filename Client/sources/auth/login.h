#pragma once

#include "auth_errors.h"

#include <QObject>
#include <QString>
#include <QByteArray>
#include <cstdint>

class Login : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString errorMessage MEMBER error NOTIFY errorMessageChanged)

    Q_PROPERTY(QString username MEMBER formUsername WRITE setUsername)
    Q_PROPERTY(QString password MEMBER formPassword WRITE setPassword)

    private:
        QString error = "";
        QString formUsername = "", formPassword = "";


        void setErrorMessage(AuthError e);
        void setErrorMessage(uint16_t code);


        bool check_username();
        bool check_password();


        void sanitize_inputs();
        QByteArray prepare_payload_data();

    public:
        void setUsername(const QString &u);
        void setPassword(const QString &p);

        Q_INVOKABLE uint8_t login_request();

    signals:
        void errorMessageChanged();
};