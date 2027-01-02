import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

ApplicationWindow {
    id: mainRoot
    title: qsTr("Virtual Study Group")

    minimumWidth: 360; minimumHeight: 640
    visibility: Window.Maximized; visible: true

    color: Theme.bg

    property bool isLogged: false
    onIsLoggedChanged: mainRoot.updateRoute()

    Component.onCompleted: {
        Theme.darkMode = LoginForm.loadDarkMode()
        updateRoute()
        LoginForm.get_startup_status()
    }

    Connections {
        target: Theme
        function onDarkModeChanged() {
            LoginForm.saveDarkMode(Theme.darkMode)
        }
    }

    Connections {
        target: LoginForm
        function onLoginSuccess() {
            mainRoot.isLogged = true
            PageMgr.setCurrentPath("/chats")
            SettingsForm.getMyData()
            AppState.start()
        }
    }
    Connections {
        target: LoginForm
        function onLogoutSuccess() {
            AppState.stop()
            SettingsForm.friends = []
            mainRoot.isLogged = false
            PageMgr.setCurrentPath("/login")
        }
    }

    Connections {
        target: PageMgr
        function onCurrentPathChanged() {
            mainRoot.updateRoute()
        }
    }

    Shortcut {
        sequence: "F11"
        onActivated: mainRoot.visibility = (mainRoot.visibility === Window.Maximized) ? Window.FullScreen : Window.Maximized
    }

    function resolveRouteSource(pathArr) {
        const route = pathArr.length > 0 ? pathArr[0].toLowerCase() : ""

        if (!mainRoot.isLogged) {
            return route === "register"
               ? "components/auth/Register.qml"
               : "components/auth/Login.qml"
        }

        if (route === "" || route === "login" || route === "register")
            return "components/Chats.qml"

        switch (route) {
            case "chats": return "components/Chats.qml"
            case "settings": return "components/Settings.qml"
            default: return ""
        }
    }

    function resolveFallbackComponent(pathArr) {
        if (resolveRouteSource(pathArr) !== "")
            return null

        const route = pathArr[0].toLowerCase()
        switch (route) {
            case "groups": return groupsPlaceholder
            default: return notFoundPlaceholder
        }
    }

    Loader {
        id: routerView
        anchors.fill: parent
    }

    MouseArea {
        anchors.fill: parent
        z: -1
        acceptedButtons: Qt.BackButton | Qt.ForwardButton
        onClicked: function(mouse) {
            if (mouse.button === Qt.BackButton) PageMgr.goBack()
            else if (mouse.button === Qt.ForwardButton) PageMgr.goForward()
        }
    }

    function updateRoute() {
        const src = resolveRouteSource(PageMgr.currentPathArr)
        if (src !== "") routerView.source = src
        else routerView.sourceComponent = resolveFallbackComponent(PageMgr.currentPathArr)
    }

    Component {
        id: notFoundPlaceholder
        Item {
            Text {
                anchors.centerIn: parent
                text: "404 — Ruta nu există:"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fsH4
                color: Theme.text
            }
        }
    }
}