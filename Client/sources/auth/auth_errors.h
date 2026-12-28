#pragma once

#pragma once

#include <QHash>
#include <QString>
#include <cstdint>

enum class AuthError : uint16_t {
    None                    = 0,
    EmptyFields             = 8,
    ConnectionError         = 9,

    UsernameLength          = 1,
    UsernameInvalidChars    = 2,
    UsernameExists          = 10,
    InvalidLoginFormat      = 11,

    NameLength              = 3,
    NameInvalidChars        = 4,

    PasswordsMismatch       = 5,
    PasswordLength          = 6,
    PasswordInvalidChars    = 7,
    WrongInputs             = 12
};

inline QString authErrorMessage(uint16_t code) {
    static const QHash<uint16_t, QString> messages = {
        { static_cast<uint16_t>(AuthError::None),                 QString() },
        { static_cast<uint16_t>(AuthError::EmptyFields), QStringLiteral("Toate câmpurile sunt obligatorii.") },
        { static_cast<uint16_t>(AuthError::ConnectionError), QStringLiteral("Conexiunea cu serverul nu a fost realizată.") },

        { static_cast<uint16_t>(AuthError::UsernameLength),       QStringLiteral("Numele de utilizator trebuie să aibă între 8 și 32 de caractere.") },
        { static_cast<uint16_t>(AuthError::UsernameInvalidChars), QStringLiteral("Numele de utilizator poate conține doar litere și cifre.") },
        { static_cast<uint16_t>(AuthError::UsernameExists), QStringLiteral("Utilizatorul există deja.") },
        { static_cast<uint16_t>(AuthError::InvalidLoginFormat), QStringLiteral("Numele de utilizator sau parola au un format invalid.") },

        { static_cast<uint16_t>(AuthError::NameLength),           QStringLiteral("Numele trebuie să aibă între 8 și 32 de caractere.") },
        { static_cast<uint16_t>(AuthError::NameInvalidChars),     QStringLiteral("Numele poate conține doar litere și spații.") },

        { static_cast<uint16_t>(AuthError::WrongInputs), QStringLiteral("Date de conectare greșite") },
        { static_cast<uint16_t>(AuthError::PasswordsMismatch),    QStringLiteral("Parolele nu coincid.") },
        { static_cast<uint16_t>(AuthError::PasswordLength),       QStringLiteral("Parola trebuie să aibă între 8 și 32 de caractere.") },
        { static_cast<uint16_t>(AuthError::PasswordInvalidChars), QStringLiteral("Parola conține caractere nepermise.") },
    };

    const auto it = messages.constFind(code);
    if (it != messages.constEnd()) return it.value();

    return QStringLiteral("Eroare necunoscută (cod %1).").arg(code);
}

inline QString authErrorMessage(AuthError error) {
    return authErrorMessage(static_cast<uint16_t>(error));
}