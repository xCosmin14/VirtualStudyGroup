#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlEngine>

#include "sources/pagemgr/pagemgr.h"
#include "sources/settings/settings.h"
#include "sources/search/search.h"
#include "sources/state/appstate.h"

#include "sources/auth/register.h"
#include "sources/auth/login.h"

constexpr uint16_t API_SERVER_PORT = 6767;
constexpr uint16_t AUX_SERVER_PORT = 6768;
constexpr uint16_t FILE_SERVER_PORT = 6769;

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("Virtual Study Group");

    Pages pageMgr;

    NetworkClient netClient;
    // De activat când există serverele; altfel apare o eroare de conexiune la fiecare pornire
    // netClient.connectToServer("127.0.0.1", AUX_SERVER_PORT);
    // netClient.connectToServer("127.0.0.1", FILE_SERVER_PORT);

    Register registerForm(&netClient);
    Login loginForm(&netClient);
    Settings settings(&netClient);
    Search search(&netClient);
    AppState appState(&netClient);


    qmlRegisterSingletonInstance("Client", 1, 0, "PageMgr", &pageMgr);

    qmlRegisterSingletonInstance("Client", 1, 0, "SettingsForm", &settings);
    qmlRegisterSingletonInstance("Client", 1, 0, "SearchForm", &search);
    qmlRegisterSingletonInstance("Client", 1, 0, "AppState", &appState);

    qmlRegisterSingletonInstance("Client", 1, 0, "RegisterForm", &registerForm);
    qmlRegisterSingletonInstance("Client", 1, 0, "LoginForm", &loginForm);


    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Client", "Main");

    return QGuiApplication::exec();
}