#pragma once

#include "auth_errors.h"
#include "../networking/networking.h"

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <cstdint>
#include <utility>

// Folosite și de Settings
void appendField(QByteArray &buf, const QByteArray &key, const QByteArray &value);
QJsonObject readSessionObject();

// Cerere către API cu datele sesiunii. false = nu există sesiune salvată
using RequestFields = QList<std::pair<QByteArray, QByteArray>>;
bool sendAuthRequest(NetworkClient *net, const QByteArray &action, RequestId id, const RequestFields &fields, bool quiet = false);

class Login : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString errorMessage MEMBER error NOTIFY errorMessageChanged)

    Q_PROPERTY(QString username MEMBER formUsername WRITE setUsername)
    Q_PROPERTY(QString password MEMBER formPassword WRITE setPassword)

    private:
        QString error = "";
        NetworkClient *m_net = nullptr;
        QString formUsername = "", formPassword = "";
        bool m_startupCheckPending = false;
        bool m_loginPending = false;

        bool m_darkMode = false;

        void setErrorMessage(AuthError e);
        void setErrorMessage(uint16_t code);


        bool check_username();
        bool check_password();


        void sanitize_inputs();
        QByteArray prepare_payload_data();
        bool saveSession(const QString &uid, const QString &token);
        bool m_logoutPending = false;
        void clearSession();

    public:
        explicit Login(NetworkClient *net, QObject *parent = nullptr);

        void setUsername(const QString &u);
        void setPassword(const QString &p);

        Q_INVOKABLE uint8_t login_request();
        Q_INVOKABLE void logout();
        Q_INVOKABLE bool get_startup_status();

        Q_INVOKABLE bool loadDarkMode();
        Q_INVOKABLE bool saveDarkMode(bool darkMode);

    signals:
        void errorMessageChanged();
        void loginSuccess();
        void logoutSuccess();
};