#pragma once

#include "auth_errors.h"
#include "../networking/networking.h"

#include <QObject>
#include <QString>
#include <cstdint>

class Register : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString errorMessage MEMBER error NOTIFY errorMessageChanged)

    Q_PROPERTY(QString username MEMBER formUsername WRITE setUsername)
    Q_PROPERTY(QString name MEMBER formName WRITE setName)
    Q_PROPERTY(QString password MEMBER formPassword WRITE setPassword)
    Q_PROPERTY(QString confirmPassword MEMBER formConfirmPassword WRITE setConfirmPassword)

private:
    NetworkClient *m_net = nullptr;
    QString error = "";
    QString formUsername = "", formName = "", formPassword = "", formConfirmPassword = "";

    void setErrorMessage(AuthError e);
    void setErrorMessage(uint16_t code);

    bool check_username();
    bool check_name();
    bool check_password();

    void sanitize_inputs();
    QByteArray prepare_payload_data();

public:
    explicit Register(NetworkClient *net, QObject *parent = nullptr);

    void setUsername(const QString &u);
    void setName(const QString &n);
    void setPassword(const QString &p);
    void setConfirmPassword(const QString &cp);

    Q_INVOKABLE uint16_t register_request();

signals:
    void errorMessageChanged();
    void registerSuccess();
};