import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import QtQuick.Dialogs
import Client

Item {
    id: root

    readonly property bool isMobile: root.width < 960
    readonly property bool showDecorationColumn: !root.isMobile && root.width >= 1240

    property string searchQuery: ""
    property bool savedBannerVisible: false
    property bool notificationsOpen: false

    signal profileSaved(string newUsername, string newFullName)
    signal avatarChanged(url newAvatar)

    signal logoutRequested()
    onLogoutRequested: LoginForm.logout()

    readonly property color navBorderColor: Theme.darkMode
                                          ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.14)
                                          : "#c5cade"
    readonly property color cardBorderColor: Theme.darkMode
                                           ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.16)
                                           : "#c1c6da"
    readonly property color inputBorderColor: Theme.darkMode
                                            ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.28)
                                            : (root.isMobile ? "#a1a6ba" : "#686d81")
    readonly property color surfaceTintSubtle: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.05 : 0.03)
    readonly property color surfaceTintCard: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.07 : 0.05)
    readonly property color searchBgColor: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.09 : 0.10)
    readonly property color searchBorderColor: Theme.darkMode
                                             ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.22)
                                             : (root.isMobile ? "#9fa3b2" : "#9399ad")
    readonly property color rowDividerColor: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.10)

    readonly property int visibleFriendsCount: {
        var q = root.searchQuery.trim().toLowerCase()
        var count = 0
        for (var i = 0; i < friendsModel.count; ++i) {
            var item = friendsModel.get(i)
            if (q.length === 0
                    || item.username.toLowerCase().indexOf(q) !== -1
                    || item.fullName.toLowerCase().indexOf(q) !== -1) {
                count++
            }
        }
        return count
    }

    function savePersonalDetails() {
        SettingsForm.changeUserData(usernameInput.text.trim(), fullNameInput.text.trim(),
                                    passwordFields.itemAt(0).text, passwordFields.itemAt(1).text)
    }

    Connections {
        target: SettingsForm
        function onUserDataSaved() {
            passwordFields.itemAt(0).text = ""
            passwordFields.itemAt(1).text = ""
            savedTimer.restart()
            root.profileSaved(usernameInput.text.trim(), fullNameInput.text.trim())
            root.savedBannerVisible = true
        }
    }

    Timer {
        id: savedTimer
        interval: 2500
        onTriggered: root.savedBannerVisible = false
    }

    // Explorer nativ pentru alegerea pozei de profil
    FileDialog {
        id: avatarFileDialog
        title: qsTr("Alege o poză de profil")
        nameFilters: [
            qsTr("Imagini (*.png *.jpg *.jpeg *.bmp)"),
            qsTr("Toate fișierele (*)")
        ]
        onAccepted: {
            if (selectedFile && selectedFile.toString().length > 0) {
                SettingsForm.changePhoto(selectedFile)
                root.avatarChanged(selectedFile)
            }
        }
    }

    ListModel {
        id: notificationsModel

        ListElement {
            title: "Ana Ionescu ți-a răspuns în Bac la matematică"
            meta: "Acum 5 min"
        }
        ListElement {
            title: "Ioana a încărcat Schema_eseu_sub3.pdf"
            meta: "Acum 24 min"
        }
        ListElement {
            title: "Deadline mâine: Simulare BAC — Subiectul III"
            meta: "Acum 1 oră"
        }
    }

    ListModel {
        id: friendsModel

        ListElement {
            username: "VaseaCuriosul67"
            fullName: "Vasile Popescu"
            avatar: "../assets/images/Hamster1.jpg"
        }
        ListElement {
            username: "VaseaCuriosul67"
            fullName: "Vasile Popescu"
            avatar: "../assets/images/Hamster2.jpg"
        }
        ListElement {
            username: "VaseaCuriosul67"
            fullName: "Vasile Popescu"
            avatar: "../assets/images/Hamster3.jpg"
        }
    }

    // --- Avatar circular reutilizabil cu contur cyan ---
    component CircularAvatar: Item {
        id: avatarRoot
        property string source: ""
        property string fallbackText: "VP"
        property bool showRing: false

        width: 48
        height: 48

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.18)
            visible: avatarImg.status !== Image.Ready

            Text {
                anchors.centerIn: parent
                text: avatarRoot.fallbackText
                font.family: Theme.fontFamily
                font.weight: 400
                font.pixelSize: avatarRoot.width * 0.34
                color: Theme.focusColor
            }
        }

        Image {
            id: avatarImg
            anchors.fill: parent
            source: avatarRoot.source
            fillMode: Image.PreserveAspectCrop
            visible: false
        }

        Rectangle {
            id: avatarMask
            anchors.fill: parent
            radius: width / 2
            visible: false
            layer.enabled: true
            layer.smooth: true
        }

        MultiEffect {
            anchors.fill: parent
            source: avatarImg
            maskEnabled: true
            maskSource: avatarMask
            visible: avatarImg.status === Image.Ready
        }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: avatarRoot.showRing ? 2 : 0
            border.color: Theme.accentCyan
            visible: avatarRoot.showRing
        }
    }

    // --- Iconițe vectoriale (Canvas) adaptate automat la Theme ---
    component VectorIcon: Canvas {
        id: iconCanvas
        property string kind: "settings" // "chat" | "settings" | "moon" | "sun" | "bell" | "search" | "check" | "camera"
        property color iconColor: Theme.text
        property real strokeWidth: 2.0

        width: 24
        height: 24

        onKindChanged: requestPaint()
        onIconColorChanged: requestPaint()
        onStrokeWidthChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = iconColor
            ctx.fillStyle = iconColor
            ctx.lineWidth = strokeWidth
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            var w = width
            var h = height

            if (kind === "chat") {
                ctx.beginPath()
                ctx.roundedRect(w * 0.14, h * 0.18, w * 0.72, h * 0.56, w * 0.16, h * 0.16)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(w * 0.30, h * 0.74)
                ctx.lineTo(w * 0.22, h * 0.86)
                ctx.lineTo(w * 0.44, h * 0.74)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(w * 0.36, h * 0.46, w * 0.035, 0, Math.PI * 2)
                ctx.arc(w * 0.50, h * 0.46, w * 0.035, 0, Math.PI * 2)
                ctx.arc(w * 0.64, h * 0.46, w * 0.035, 0, Math.PI * 2)
                ctx.fill()
            } else if (kind === "settings") {
                var cx = w * 0.5
                var cy = h * 0.5
                ctx.beginPath()
                ctx.arc(cx, cy, w * 0.15, 0, Math.PI * 2)
                ctx.stroke()
                for (var i = 0; i < 8; ++i) {
                    var a = i * Math.PI / 4
                    ctx.beginPath()
                    ctx.moveTo(cx + Math.cos(a) * w * 0.26, cy + Math.sin(a) * h * 0.26)
                    ctx.lineTo(cx + Math.cos(a) * w * 0.37, cy + Math.sin(a) * h * 0.37)
                    ctx.stroke()
                }
                ctx.beginPath()
                ctx.arc(cx, cy, w * 0.27, 0, Math.PI * 2)
                ctx.stroke()
            } else if (kind === "moon") {
                ctx.beginPath()
                ctx.arc(w * 0.52, h * 0.50, w * 0.32, 0.35 * Math.PI, 1.65 * Math.PI, false)
                ctx.quadraticCurveTo(w * 0.42, h * 0.50, w * 0.68, h * 0.78)
                ctx.closePath()
                ctx.fill()
            } else if (kind === "sun") {
                var scx = w * 0.5
                var scy = h * 0.5
                ctx.beginPath()
                ctx.arc(scx, scy, w * 0.20, 0, Math.PI * 2)
                ctx.stroke()
                for (var s = 0; s < 8; ++s) {
                    var sa = s * Math.PI / 4
                    ctx.beginPath()
                    ctx.moveTo(scx + Math.cos(sa) * w * 0.29, scy + Math.sin(sa) * h * 0.29)
                    ctx.lineTo(scx + Math.cos(sa) * w * 0.39, scy + Math.sin(sa) * h * 0.39)
                    ctx.stroke()
                }
            } else if (kind === "bell") {
                ctx.beginPath()
                ctx.moveTo(w * 0.26, h * 0.68)
                ctx.lineTo(w * 0.74, h * 0.68)
                ctx.lineTo(w * 0.68, h * 0.58)
                ctx.lineTo(w * 0.68, h * 0.40)
                ctx.arc(w * 0.50, h * 0.40, w * 0.18, 0, Math.PI, true)
                ctx.lineTo(w * 0.32, h * 0.58)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(w * 0.50, h * 0.76, w * 0.06, 0, Math.PI, false)
                ctx.stroke()
            } else if (kind === "search") {
                ctx.beginPath()
                ctx.arc(w * 0.45, h * 0.45, w * 0.27, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(w * 0.65, h * 0.65)
                ctx.lineTo(w * 0.84, h * 0.84)
                ctx.stroke()
            } else if (kind === "check") {
                ctx.beginPath()
                ctx.moveTo(w * 0.22, h * 0.52)
                ctx.lineTo(w * 0.42, h * 0.72)
                ctx.lineTo(w * 0.78, h * 0.30)
                ctx.stroke()
            } else if (kind === "camera") {
                ctx.beginPath()
                ctx.roundedRect(w * 0.14, h * 0.28, w * 0.72, h * 0.52, w * 0.12, h * 0.12)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(w * 0.34, h * 0.28)
                ctx.lineTo(w * 0.40, h * 0.18)
                ctx.lineTo(w * 0.60, h * 0.18)
                ctx.lineTo(w * 0.66, h * 0.28)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(w * 0.50, h * 0.54, w * 0.14, 0, Math.PI * 2)
                ctx.stroke()
            }
        }
    }

    // --- Fundal general ---
    Rectangle {
        anchors.fill: parent
        color: Theme.bg
    }

    // --- Layout principal ---
    GridLayout {
        anchors.fill: parent
        columns: root.isMobile ? 1 : 2
        rows: root.isMobile ? 2 : 1
        columnSpacing: 0
        rowSpacing: 0

        // =========================================================================
        // 1. BARA DE NAVIGARE (Rail vertical pe Desktop / Header sus pe Mobil)
        // =========================================================================
        Rectangle {
            id: navBar
            Layout.fillWidth: root.isMobile
            Layout.fillHeight: !root.isMobile
            Layout.preferredWidth: root.isMobile ? root.width : 96
            Layout.preferredHeight: root.isMobile ? 64 : root.height
            color: root.surfaceTintSubtle

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: root.navBorderColor
                visible: !root.isMobile
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: root.navBorderColor
                visible: root.isMobile
            }

            GridLayout {
                anchors.fill: parent
                anchors.topMargin: root.isMobile ? Theme.space8 : Theme.space16
                anchors.bottomMargin: root.isMobile ? Theme.space8 : Theme.space16
                anchors.leftMargin: root.isMobile ? Theme.space16 : 0
                anchors.rightMargin: root.isMobile ? Theme.space16 : 0
                columns: root.isMobile ? 3 : 1
                rows: root.isMobile ? 1 : 3
                rowSpacing: 28
                columnSpacing: Theme.space12

                // Tab 1: Grupuri / Chats (inactiv)
                Rectangle {
                    Layout.alignment: Qt.AlignCenter
                    Layout.column: root.isMobile ? 1 : 0
                    Layout.row: 0
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    radius: Theme.space12
                    color: chatsHover.hovered
                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                           : "transparent"

                    VectorIcon {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        kind: "chat"
                        iconColor: Theme.text
                    }

                    HoverHandler {
                        id: chatsHover
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        onTapped: PageMgr.setCurrentPath("/chats")
                    }
                }

                // Tab 2: Setări (activ)
                Rectangle {
                    Layout.alignment: Qt.AlignCenter
                    Layout.column: root.isMobile ? 0 : 0
                    Layout.row: root.isMobile ? 0 : 1
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    radius: Theme.space12
                    color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.16)

                    VectorIcon {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        kind: "settings"
                        iconColor: Theme.accentCyan
                    }

                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: PageMgr.setCurrentPath("/settings")
                    }
                }

                // Comutator Dark / Light Mode (jos pe Desktop, dreapta pe Mobil)
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.column: root.isMobile ? 2 : 0
                    Layout.row: root.isMobile ? 0 : 2

                    Rectangle {
                        width: 44
                        height: 44
                        radius: Theme.space12
                        anchors.bottom: root.isMobile ? undefined : parent.bottom
                        anchors.horizontalCenter: root.isMobile ? undefined : parent.horizontalCenter
                        anchors.right: root.isMobile ? parent.right : undefined
                        anchors.verticalCenter: root.isMobile ? parent.verticalCenter : undefined
                        color: themeHover.hovered
                               ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                               : "transparent"

                        VectorIcon {
                            anchors.centerIn: parent
                            width: 28
                            height: 28
                            kind: Theme.darkMode ? "sun" : "moon"
                            iconColor: Theme.darkMode ? Theme.accentCyan : Theme.text
                        }

                        HoverHandler {
                            id: themeHover
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: Theme.darkMode = !Theme.darkMode
                        }
                    }
                }
            }
        }

        // =========================================================================
        // 2. ZONA DE LUCRU (Search Header + Conținut Setări)
        // =========================================================================
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // --- Header Global Search ---
            Rectangle {
                id: searchHeader
                Layout.fillWidth: true
                Layout.preferredHeight: root.isMobile ? 64 : 78
                color: root.surfaceTintSubtle

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: root.navBorderColor
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.isMobile ? Theme.space16 : Theme.space8
                    anchors.rightMargin: Theme.space16
                    spacing: root.isMobile ? Theme.space12 : Theme.space16

                    // Clopoțel notificări (evidențiat ca iconița activă din nav când lista e deschisă)
                    Rectangle {
                        id: bellButton
                        width: 48
                        height: 48
                        radius: Theme.space12
                        color: root.notificationsOpen
                               ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.16)
                               : (bellHover.hovered
                                  ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                  : "transparent")

                        VectorIcon {
                            anchors.centerIn: parent
                            width: 26
                            height: 26
                            kind: "bell"
                            iconColor: root.notificationsOpen ? Theme.accentCyan : Theme.text
                        }

                        // Indicator discret dacă există notificări neconfirmate
                        Rectangle {
                            visible: notificationsModel.count > 0 && !root.notificationsOpen
                            width: 8
                            height: 8
                            radius: 4
                            color: Theme.accentCyan
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.topMargin: 10
                            anchors.rightMargin: 11
                        }

                        HoverHandler {
                            id: bellHover
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: root.notificationsOpen = !root.notificationsOpen
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: root.isMobile
                        Layout.preferredWidth: root.isMobile ? -1 : Math.min(659, parent.width - 84)
                        Layout.preferredHeight: 44
                        radius: Theme.space16
                        color: root.searchBgColor
                        border.width: searchInput.activeFocus ? 2 : 1
                        border.color: searchInput.activeFocus ? Theme.focusColor : root.searchBorderColor

                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: searchInput.forceActiveFocus() }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.space16
                            anchors.rightMargin: Theme.space16
                            spacing: Theme.space8

                            TextInput {
                                id: searchInput
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                font.family: Theme.fontFamily
                                font.weight: Font.Medium
                                font.pixelSize: root.isMobile ? Theme.fsSmall : Theme.fsBase
                                font.letterSpacing: root.isMobile ? 0.75 : 0.9
                                color: activeFocus ? Theme.focusColor : Theme.text
                                selectionColor: Theme.focusColor
                                clip: true
                                onTextChanged: root.searchQuery = text

                                Text {
                                    anchors.fill: parent
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Caută grupuri sau prieteni...")
                                    font: searchInput.font
                                    color: searchInput.activeFocus ? Theme.focusColor : Theme.text
                                    opacity: root.isMobile ? 0.65 : 0.75
                                    visible: searchInput.text.length === 0
                                }
                            }

                            VectorIcon {
                                width: 22
                                height: 22
                                kind: "search"
                                iconColor: searchInput.activeFocus ? Theme.focusColor : Theme.text
                                opacity: 0.8
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: !root.isMobile
                        visible: !root.isMobile
                    }
                }
            }

            // --- Zona principală derulabilă (Settings Workspace) ---
            Flickable {
                id: settingsFlick
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: workspaceRow.implicitHeight + (root.isMobile ? Theme.space24 * 2 : 76)
                clip: true

                RowLayout {
                    id: workspaceRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.topMargin: root.isMobile ? Theme.space24 : Theme.space16
                    anchors.leftMargin: root.isMobile ? Theme.space16 : Math.min(112, Math.max(32, root.width * 0.055))
                    anchors.rightMargin: root.isMobile ? Theme.space16 : Math.min(86, Math.max(32, root.width * 0.045))
                    spacing: root.showDecorationColumn ? Math.min(106, Math.max(36, root.width * 0.045)) : 0

                    // =============================================================
                    // COLOANA PRINCIPALĂ: Setări
                    // =============================================================
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.maximumWidth: root.isMobile ? -1 : 1120
                        Layout.alignment: Qt.AlignTop
                        spacing: root.isMobile ? Theme.space16 : Theme.space24

                        // 1. Page header ("Setări")
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.bottomMargin: root.isMobile ? 0 : 12
                            spacing: root.isMobile ? Theme.space4 : 7

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Setări")
                                font.family: Theme.fontFamily
                                font.weight: Font.DemiBold
                                font.pixelSize: root.isMobile ? Theme.fsH4 : 44.8
                                color: Theme.text
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Profilul tău, așa cum vrei să fie.")
                                font.family: Theme.fontFamily
                                font.weight: Font.Normal
                                font.pixelSize: root.isMobile ? Theme.fsSmall : Theme.fsBase
                                color: Theme.text
                                opacity: 0.65
                            }
                        }

                        // 2. Profile summary card
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: profileCardLayout.implicitHeight + (root.isMobile ? Theme.space16 * 2 : Theme.space24 * 2)
                            radius: Theme.space16
                            color: root.surfaceTintCard
                            border.width: 1
                            border.color: root.cardBorderColor

                            GridLayout {
                                id: profileCardLayout
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.margins: root.isMobile ? Theme.space16 : Theme.space24
                                columns: root.isMobile ? 1 : 2
                                rows: root.isMobile ? 2 : 1
                                columnSpacing: Theme.space24
                                rowSpacing: Theme.space12

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: root.isMobile ? Theme.space12 : Theme.space16

                                    // Poza de profil cu hover (cursor pointer + întunecare) și click -> FileDialog
                                    Item {
                                        width: root.isMobile ? 48 : 72
                                        height: root.isMobile ? 48 : 72

                                        CircularAvatar {
                                            anchors.fill: parent
                                            source: SettingsForm.photo
                                            showRing: true
                                        }

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: width / 2
                                            color: profileAvatarHover.hovered
                                                   ? Qt.rgba(0, 0, 0, Theme.darkMode ? 0.34 : 0.24)
                                                   : "transparent"

                                            Behavior on color {
                                                ColorAnimation { duration: 120 }
                                            }

                                            VectorIcon {
                                                anchors.centerIn: parent
                                                width: root.isMobile ? 20 : 26
                                                height: root.isMobile ? 20 : 26
                                                kind: "camera"
                                                iconColor: "#ffffff"
                                                visible: profileAvatarHover.hovered
                                            }
                                        }

                                        HoverHandler {
                                            id: profileAvatarHover
                                            cursorShape: Qt.PointingHandCursor
                                        }

                                        TapHandler {
                                            onTapped: avatarFileDialog.open()
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: Theme.space8

                                        Text {
                                            Layout.fillWidth: true
                                            text: SettingsForm.username
                                            font.family: Theme.fontFamily
                                            font.weight: Font.DemiBold
                                            font.pixelSize: root.isMobile ? Theme.fsBase : Theme.fsH6
                                            color: Theme.text
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: SettingsForm.name
                                            font.family: Theme.fontFamily
                                            font.weight: Font.Normal
                                            font.pixelSize: root.isMobile ? Theme.fsSmall : Theme.fsBase
                                            color: Theme.text
                                            opacity: 0.65
                                            elide: Text.ElideRight
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: root.isMobile
                                    Layout.preferredWidth: root.isMobile ? -1 : 154
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: root.isMobile ? Theme.space8 : Theme.space12

                                    // Buton "Modifică"
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: root.isMobile ? 44 : 52
                                        radius: Theme.space12
                                        color: editHover.hovered
                                               ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.24)
                                               : Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.15)
                                        border.width: 1
                                        border.color: Theme.darkMode
                                                      ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.55)
                                                      : "#81d2f9"

                                        Text {
                                            anchors.centerIn: parent
                                            text: qsTr("Modifică")
                                            font.family: Theme.fontFamily
                                            font.weight: 400
                                            font.pixelSize: Theme.fsBase
                                            color: Theme.text
                                        }

                                        HoverHandler {
                                            id: editHover
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                        TapHandler {
                                            onTapped: {
                                                usernameInput.forceActiveFocus()
                                                usernameInput.selectAll()
                                            }
                                        }
                                    }

                                    // Buton "Log out"
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: root.isMobile ? 44 : 52
                                        radius: Theme.space12
                                        color: logoutTap.pressed
                                               ? Qt.darker(Theme.semanticRed, 1.16)
                                               : (logoutHover.hovered
                                                  ? Qt.darker(Theme.semanticRed, 1.08)
                                                  : Theme.semanticRed)

                                        Behavior on color {
                                            ColorAnimation { duration: 120 }
                                        }

                                        Text {
                                            anchors.centerIn: parent
                                            text: qsTr("Log out")
                                            font.family: Theme.fontFamily
                                            font.weight: 400
                                            font.pixelSize: Theme.fsBase
                                            color: Theme.white
                                        }

                                        HoverHandler {
                                            id: logoutHover
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                        TapHandler {
                                            id: logoutTap
                                            onTapped: {
                                                root.logoutRequested()
                                                SettingsForm.name = ""
                                                SettingsForm.username = ""
                                                SettingsForm.photo = ""
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // 3. Personal details card ("Date personale")
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: personalCol.implicitHeight + (root.isMobile ? Theme.space16 * 2 : 45)
                            radius: Theme.space16
                            color: root.surfaceTintCard
                            border.width: 1
                            border.color: root.cardBorderColor

                            ColumnLayout {
                                id: personalCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.topMargin: root.isMobile ? Theme.space16 : 21
                                anchors.leftMargin: root.isMobile ? Theme.space16 : Theme.space24
                                anchors.rightMargin: root.isMobile ? Theme.space16 : Theme.space24
                                spacing: 0

                                // Header secțiune
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 5

                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("Date personale")
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: root.isMobile ? Theme.fsH6 : Theme.fsH5
                                        color: Theme.text
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("Schimbă numele, numele de utilizator sau parola. Lasă parola goală ca să rămână aceeași.")
                                        wrapMode: Text.WordWrap
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Normal
                                        font.pixelSize: Theme.fsSmall
                                        color: Theme.text
                                        opacity: 0.65
                                    }
                                }

                                // Câmpuri formular
                                GridLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: root.isMobile ? Theme.space16 : 28
                                    Layout.bottomMargin: root.isMobile ? Theme.space16 : Theme.space32
                                    columns: root.isMobile ? 1 : 2
                                    uniformCellWidths: true
                                    columnSpacing: Theme.space24
                                    rowSpacing: Theme.space16

                                    // Câmp 1: Nume de utilizator
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: Theme.space8

                                        Text {
                                            text: qsTr("Nume de utilizator")
                                            font.family: Theme.fontFamily
                                            font.weight: Font.Medium
                                            font.pixelSize: Theme.fsSmall
                                            color: usernameInput.activeFocus ? Theme.focusColor : Theme.text
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: root.isMobile ? 48 : 56
                                            radius: Theme.space8
                                            color: Theme.bg
                                            border.width: usernameInput.activeFocus ? 2 : 1
                                            border.color: usernameInput.activeFocus ? Theme.focusColor : root.inputBorderColor

                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: usernameInput.forceActiveFocus() }

                                            TextInput {
                                                id: usernameInput
                                                anchors.fill: parent
                                                anchors.leftMargin: Theme.space16
                                                anchors.rightMargin: Theme.space16
                                                verticalAlignment: TextInput.AlignVCenter
                                                text: SettingsForm.username
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsBase
                                                color: activeFocus ? Theme.focusColor : Theme.text
                                                selectionColor: Theme.focusColor
                                                clip: true
                                                onAccepted: root.savePersonalDetails()
                                            }
                                        }
                                    }

                                    // Câmp 2: Nume
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: Theme.space8

                                        Text {
                                            text: qsTr("Nume")
                                            font.family: Theme.fontFamily
                                            font.weight: Font.Medium
                                            font.pixelSize: Theme.fsSmall
                                            color: fullNameInput.activeFocus ? Theme.focusColor : Theme.text
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: root.isMobile ? 48 : 56
                                            radius: Theme.space8
                                            color: Theme.bg
                                            border.width: fullNameInput.activeFocus ? 2 : 1
                                            border.color: fullNameInput.activeFocus ? Theme.focusColor : root.inputBorderColor

                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            TapHandler { onTapped: fullNameInput.forceActiveFocus() }

                                            TextInput {
                                                id: fullNameInput
                                                anchors.fill: parent
                                                anchors.leftMargin: Theme.space16
                                                anchors.rightMargin: Theme.space16
                                                verticalAlignment: TextInput.AlignVCenter
                                                text: SettingsForm.name
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsBase
                                                color: activeFocus ? Theme.focusColor : Theme.text
                                                selectionColor: Theme.focusColor
                                                clip: true
                                                onAccepted: root.savePersonalDetails()
                                            }
                                        }
                                    }

                                    // Câmpurile 3 și 4: parola nouă (itemAt(0)) și confirmarea ei (itemAt(1))
                                    Repeater {
                                        id: passwordFields
                                        model: [qsTr("Parola nouă"), qsTr("Confirmă parola")]

                                        ColumnLayout {
                                            id: passwordField
                                            required property string modelData
                                            property alias text: passwordInput.text

                                            Layout.fillWidth: true
                                            spacing: Theme.space8

                                            Text {
                                                text: passwordField.modelData
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsSmall
                                                color: passwordInput.activeFocus ? Theme.focusColor : Theme.text
                                            }

                                            Rectangle {
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: root.isMobile ? 48 : 56
                                                radius: Theme.space8
                                                color: Theme.bg
                                                border.width: passwordInput.activeFocus ? 2 : 1
                                                border.color: passwordInput.activeFocus ? Theme.focusColor : root.inputBorderColor

                                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                                TapHandler { onTapped: passwordInput.forceActiveFocus() }

                                                TextInput {
                                                    id: passwordInput
                                                    anchors.fill: parent
                                                    anchors.leftMargin: Theme.space16
                                                    anchors.rightMargin: Theme.space16
                                                    verticalAlignment: TextInput.AlignVCenter
                                                    echoMode: TextInput.Password
                                                    font.family: Theme.fontFamily
                                                    font.weight: Font.Medium
                                                    font.pixelSize: Theme.fsBase
                                                    color: activeFocus ? Theme.focusColor : Theme.text
                                                    selectionColor: Theme.focusColor
                                                    clip: true
                                                    onAccepted: root.savePersonalDetails()
                                                }
                                            }
                                        }
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.bottomMargin: Theme.space16
                                    visible: SettingsForm.errorMessage !== ""
                                    text: SettingsForm.errorMessage
                                    wrapMode: Text.WordWrap
                                    font.family: Theme.fontFamily
                                    font.weight: Font.Medium
                                    font.pixelSize: Theme.fsSmall
                                    color: Theme.semanticRed
                                }

                                // Acțiuni formular
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.space16

                                    Text {
                                        visible: root.savedBannerVisible && !root.isMobile
                                        text: qsTr("Modificările au fost salvate.")
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Medium
                                        font.pixelSize: Theme.fsSmall
                                        color: Theme.focusColor
                                    }

                                    Item {
                                        Layout.fillWidth: !root.isMobile
                                        visible: !root.isMobile
                                    }

                                    Rectangle {
                                        Layout.fillWidth: root.isMobile
                                        Layout.preferredWidth: root.isMobile ? -1 : 246
                                        Layout.preferredHeight: root.isMobile ? 48 : 52
                                        radius: Theme.space12
                                        color: saveMouse.pressed
                                               ? Qt.darker(Theme.accentCyan, 1.12)
                                               : (saveMouse.containsMouse ? Qt.lighter(Theme.accentCyan, 1.06) : Theme.accentCyan)

                                        Text {
                                            anchors.centerIn: parent
                                            text: qsTr("Salvează modificările")
                                            font.family: Theme.fontFamily
                                            font.weight: 400
                                            font.pixelSize: Theme.fsBase
                                            color: root.isMobile ? Theme.lightBg : Theme.darkBg
                                        }

                                        MouseArea {
                                            id: saveMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: root.savePersonalDetails()
                                        }
                                    }
                                }
                            }
                        }

                        // 4. Friends card ("Prieteni")
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: friendsCol.implicitHeight + Theme.space16 * 2
                            radius: Theme.space16
                            color: root.surfaceTintCard
                            border.width: 1
                            border.color: root.cardBorderColor

                            ColumnLayout {
                                id: friendsCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.topMargin: Theme.space16
                                anchors.leftMargin: root.isMobile ? Theme.space16 : Theme.space24
                                anchors.rightMargin: root.isMobile ? Theme.space16 : Theme.space24
                                spacing: root.isMobile ? Theme.space8 : 15

                                // Header Prieteni + badge numeric
                                RowLayout {
                                    Layout.fillWidth: true

                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("Prieteni")
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: root.isMobile ? Theme.fsH6 : Theme.fsH5
                                        color: Theme.text
                                    }

                                    Rectangle {
                                        width: 48
                                        height: 32
                                        radius: Theme.space8
                                        color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.13)

                                        Text {
                                            anchors.centerIn: parent
                                            text: root.visibleFriendsCount
                                            font.family: Theme.fontFamily
                                            font.weight: 400
                                            font.pixelSize: Theme.fsSmall
                                            color: Theme.text
                                        }
                                    }
                                }

                                // Lista prieteni
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: root.isMobile ? 0 : Theme.space16

                                    Repeater {
                                        model: friendsModel

                                        delegate: Item {
                                            id: friendRow
                                            readonly property bool matchesSearch: {
                                                var q = root.searchQuery.trim().toLowerCase()
                                                return q.length === 0
                                                       || model.username.toLowerCase().indexOf(q) !== -1
                                                       || model.fullName.toLowerCase().indexOf(q) !== -1
                                            }

                                            Layout.fillWidth: true
                                            Layout.preferredHeight: matchesSearch ? (root.isMobile ? 60 : 72) : 0
                                            visible: matchesSearch

                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.topMargin: Theme.space8
                                                anchors.bottomMargin: Theme.space8
                                                spacing: root.isMobile ? Theme.space12 : Theme.space16

                                                CircularAvatar {
                                                    width: root.isMobile ? 40 : 48
                                                    height: root.isMobile ? 40 : 48
                                                    source: model.avatar
                                                }

                                                ColumnLayout {
                                                    Layout.fillWidth: true
                                                    spacing: Theme.space4

                                                    Text {
                                                        Layout.fillWidth: true
                                                        text: model.username
                                                        font.family: Theme.fontFamily
                                                        font.weight: Font.DemiBold
                                                        font.pixelSize: root.isMobile ? Theme.fsSmall : Theme.fsBase
                                                        color: Theme.text
                                                        elide: Text.ElideRight
                                                    }

                                                    Text {
                                                        Layout.fillWidth: true
                                                        text: model.fullName
                                                        font.family: Theme.fontFamily
                                                        font.weight: Font.Normal
                                                        font.pixelSize: Theme.fsSmall
                                                        color: Theme.text
                                                        opacity: 0.65
                                                        elide: Text.ElideRight
                                                    }
                                                }
                                            }

                                            // Linie despărțitoare între rânduri
                                            Rectangle {
                                                visible: index < friendsModel.count - 1
                                                anchors.left: parent.left
                                                anchors.leftMargin: root.isMobile ? 52 : 64
                                                anchors.right: parent.right
                                                anchors.bottom: parent.bottom
                                                height: 1
                                                color: root.rowDividerColor
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // =============================================================
                    // COLOANA DECORATIVĂ DREAPTA: Orbite concentrice (Desktop)
                    // =============================================================
                    Item {
                        id: decorationColumn
                        visible: root.showDecorationColumn
                        Layout.preferredWidth: 400
                        Layout.preferredHeight: 555
                        Layout.alignment: Qt.AlignTop

                        Item {
                            id: decorativeOrbits
                            width: 400
                            height: 440
                            y: 115

                            Canvas {
                                id: orbitsCanvas
                                anchors.fill: parent
                                property bool dark: Theme.darkMode
                                onDarkChanged: requestPaint()

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)

                                    var cx = 200
                                    var cy = 200
                                    var radii = [80, 124, 168]

                                    ctx.strokeStyle = Theme.darkMode
                                                      ? "rgba(5, 189, 255, 0.24)"
                                                      : "rgba(5, 189, 255, 0.28)"
                                    ctx.lineWidth = 1.5

                                    for (var i = 0; i < radii.length; ++i) {
                                        ctx.beginPath()
                                        ctx.arc(cx, cy, radii[i], 0, Math.PI * 2)
                                        ctx.stroke()
                                    }
                                }
                            }

                            Rectangle {
                                x: 310
                                y: 79
                                width: 22
                                height: 22
                                radius: 11
                                color: Theme.accentCyan
                            }

                            Rectangle {
                                x: 61
                                y: 258
                                width: 10
                                height: 10
                                radius: 5
                                color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.65)
                            }

                            Text {
                                x: 105
                                y: 355
                                text: qsTr("PROFILUL TĂU")
                                font.family: Theme.fontFamily
                                font.weight: Font.Medium
                                font.pixelSize: Theme.fsMin
                                color: Theme.text
                                opacity: 0.65
                            }
                        }
                    }
                }
            }
        }
    }

    // =========================================================================
    // 3. MENIU NOTIFICĂRI (pornește exact de la linia separatoare de sub header)
    // =========================================================================
    MouseArea {
        anchors.fill: parent
        z: 99
        visible: root.notificationsOpen
        onClicked: root.notificationsOpen = false
    }

    Rectangle {
        id: notificationsPopup
        z: 100
        visible: root.notificationsOpen
        x: root.isMobile ? Theme.space16 : (navBar.width + Theme.space8)
        y: searchHeader.mapToItem(root, 0, searchHeader.height).y
        width: root.isMobile ? (root.width - Theme.space32) : Math.min(380, root.width - navBar.width - Theme.space32)
        height: notifPopupCol.implicitHeight + Theme.space16 * 2
        radius: Theme.space12
        color: Theme.bg
        border.width: 1
        border.color: root.cardBorderColor

        // Strat de nuanță peste fundalul opac
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: root.surfaceTintCard
        }

        ColumnLayout {
            id: notifPopupCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space16
            spacing: Theme.space12

            RowLayout {
                Layout.fillWidth: true

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Notificări")
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fsBase
                    color: Theme.text
                }

                Text {
                    visible: notificationsModel.count > 0
                    text: qsTr("Confirmă tot")
                    font.family: Theme.fontFamily
                    font.weight: Font.Medium
                    font.pixelSize: Theme.fsMin
                    color: Theme.focusColor

                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: notificationsModel.clear() }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: root.rowDividerColor
            }

            Text {
                visible: notificationsModel.count === 0
                Layout.fillWidth: true
                Layout.topMargin: Theme.space8
                Layout.bottomMargin: Theme.space8
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Nu ai notificări noi.")
                font.family: Theme.fontFamily
                font.weight: Font.Normal
                font.pixelSize: Theme.fsSmall
                color: Theme.text
                opacity: 0.65
            }

            Repeater {
                model: notificationsModel

                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: notifRow.implicitHeight + Theme.space8 * 2
                    radius: Theme.space8
                    color: notifItemHover.hovered
                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.04)
                           : "transparent"

                    HoverHandler { id: notifItemHover }

                    RowLayout {
                        id: notifRow
                        anchors.fill: parent
                        anchors.margins: Theme.space8
                        spacing: Theme.space12

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Text {
                                Layout.fillWidth: true
                                text: model.title
                                font.family: Theme.fontFamily
                                font.weight: Font.Medium
                                font.pixelSize: Theme.fsSmall
                                color: Theme.text
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                Layout.fillWidth: true
                                text: model.meta
                                font.family: Theme.fontFamily
                                font.weight: Font.Normal
                                font.pixelSize: Theme.fsMin
                                color: Theme.text
                                opacity: 0.58
                            }
                        }

                        // Bifă în dreapta fiecărei notificări
                        Rectangle {
                            width: 32
                            height: 32
                            radius: Theme.space8
                            color: checkHover.hovered
                                   ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.18)
                                   : Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.06)

                            VectorIcon {
                                anchors.centerIn: parent
                                width: 18
                                height: 18
                                kind: "check"
                                iconColor: checkHover.hovered ? Theme.accentCyan : Theme.text
                            }

                            HoverHandler {
                                id: checkHover
                                cursorShape: Qt.PointingHandCursor
                            }
                            TapHandler {
                                onTapped: notificationsModel.remove(index)
                            }
                        }
                    }
                }
            }
        }
    }
}