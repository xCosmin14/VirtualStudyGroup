import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Client

Item {
    id: root

    readonly property bool isMobile: root.width < 960
    property bool mobileViewingChat: false
    property bool desktopDetailsOpen: true
    property bool mobileDetailsOpen: false
    readonly property bool isDetailsVisible: root.isMobile ? root.mobileDetailsOpen : root.desktopDetailsOpen

    property bool notificationsOpen: false
    property bool emojiPickerOpen: false
    property bool confirmLeavePending: false

    property string selectedFilter: "all" // "all" | "unread"
    property string searchQuery: ""
    property int selectedGroupIndex: 0

    signal groupLeft(string groupId)
    signal materialClicked(string fileName)

    // Culori derivate din Theme pentru Light & Dark Mode
    readonly property color borderColor: Theme.darkMode
                                       ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.14)
                                       : "#cfd4e8"
    readonly property color navBorderColor: Theme.darkMode
                                          ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.14)
                                          : "#c5cade"
    readonly property color surfaceTintSubtle: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.05 : 0.03)
    readonly property color surfaceTintCard: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.07 : 0.04)
    readonly property color surfaceTintDetails: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.04 : 0.02)
    readonly property color searchBgColor: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.09 : 0.07)
    readonly property color searchBorderColor: Theme.darkMode
                                             ? Qt.rgba(Theme.lightBg.r, Theme.lightBg.g, Theme.lightBg.b, 0.22)
                                             : "#9fa3b2"
    readonly property color rowDividerColor: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.10)

    // Roșu conform standardelor WCAG AA pe ambele teme (5.36:1 pe #e6ebff, 6.82:1 pe #00061a)
    readonly property color dangerColor: Theme.darkMode ? "#ff6b78" : "#b91c1c"

    readonly property var currentGroup: groupsModel.count > 0 && selectedGroupIndex >= 0 && selectedGroupIndex < groupsModel.count
                                        ? groupsModel.get(selectedGroupIndex)
                                        : null

    readonly property int unreadGroupsCount: {
        var count = 0
        for (var i = 0; i < groupsModel.count; ++i) {
            if (groupsModel.get(i).unreadCount > 0)
                count++
        }
        return count
    }

    function matchesFilterAndSearch(groupItem) {
        if (root.selectedFilter === "unread" && groupItem.unreadCount <= 0)
            return false

        var q = root.searchQuery.trim().toLowerCase()
        if (q.length === 0)
            return true

        return groupItem.name.toLowerCase().indexOf(q) !== -1
                || groupItem.lastMessage.toLowerCase().indexOf(q) !== -1
                || groupItem.subjectName.toLowerCase().indexOf(q) !== -1
    }

    function selectGroup(idx) {
        if (idx < 0 || idx >= groupsModel.count)
            return
        selectedGroupIndex = idx
        root.confirmLeavePending = false
        root.mobileDetailsOpen = false
        groupsModel.setProperty(idx, "unreadCount", 0)
        if (root.isMobile)
            root.mobileViewingChat = true
    }

    function handleLeaveGroup() {
        if (!root.currentGroup)
            return
        if (!root.confirmLeavePending) {
            root.confirmLeavePending = true
            leaveConfirmTimer.restart()
            return
        }

        var leftId = root.currentGroup.groupId
        groupsModel.remove(selectedGroupIndex)
        root.confirmLeavePending = false
        root.mobileDetailsOpen = false
        root.mobileViewingChat = false

        if (groupsModel.count === 0)
            selectedGroupIndex = -1
        else if (selectedGroupIndex >= groupsModel.count)
            selectedGroupIndex = groupsModel.count - 1

        root.groupLeft(leftId)
    }

    function sendCurrentMessage() {
        var trimmed = composerInput.text.trim()
        if (trimmed.length === 0 || !root.currentGroup)
            return

        var now = new Date()
        var hh = ("0" + now.getHours()).slice(-2)
        var mm = ("0" + now.getMinutes()).slice(-2)
        var timeStr = hh + ":" + mm

        messagesModel.append({
            groupId: root.currentGroup.groupId,
            sender: "VaseaCuriosul67",
            time: timeStr,
            text: trimmed,
            isOwn: true,
            attachmentName: "",
            attachmentMeta: ""
        })

        groupsModel.setProperty(selectedGroupIndex, "lastMessage", "Tu: " + trimmed)
        groupsModel.setProperty(selectedGroupIndex, "lastTime", timeStr)
        composerInput.text = ""
        root.emojiPickerOpen = false
        Qt.callLater(function() {
            messagesList.positionViewAtEnd()
        })
    }

    function friendRequestText(status) {
        switch (status) {
            case 0:   return qsTr("Se trimite...")
            case 201: return qsTr("Cerere trimisă")
            case 401: return qsTr("Sesiunea a expirat. Conectează-te din nou.")
            case 404: return qsTr("Utilizatorul nu mai există.")
            case 409: return qsTr("Prieteni sau în așteptare")
            default:  return qsTr("Eroare server (cod %1).").arg(status)
        }
    }

    // Căutarea pleacă doar după ce utilizatorul se oprește din tastat
    Timer {
        id: searchTimer
        interval: 300
        onTriggered: SearchForm.searchUsers(root.searchQuery)
    }
    Component.onDestruction: SearchForm.searchUsers("")

    Connections {
        target: SearchForm
        function onResultsChanged() {
            if (SearchForm.users.length > 0 || SearchForm.message !== "") searchPopup.open()
            else searchPopup.close()
        }
    }

    Timer {
        id: leaveConfirmTimer
        interval: 3500
        onTriggered: root.confirmLeavePending = false
    }

    // --- Notificări globale ---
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

    // --- Datele grupurilor ---
    ListModel {
        id: groupsModel

        ListElement {
            groupId: "math"
            symbol: "∫"
            name: "Bac la matematică"
            lastTime: "09:45"
            lastMessage: "Ana: Exact! Calculezi F(1) − F(0)."
            unreadCount: 0
            membersSummary: "12 membri · 4 online"
            membersCountText: "12 colegi învață împreună"
            description: "Ne pregătim pentru BAC. Rezolvăm exerciții, explicăm și împărtășim materiale utile."
            subjectName: "Matematică"
            latestMaterialName: "Integrale_rezolvări.pdf"
            latestMaterialSize: "2,4 MB"
            secondMaterialName: "Formule_de_reținut.pdf"
            secondMaterialMeta: "PDF · 840 KB"
            noteTitle: "Pas cu pas, până la BAC."
            noteSubtitle: "Orice întrebare e un început bun."
            muteMessages: false
            muteCalls: false
            onlyMentions: false
        }
        ListElement {
            groupId: "ro"
            symbol: "Aa"
            name: "Română · eseuri"
            lastTime: "09:41"
            lastMessage: "Ioana: Am adăugat schema de eseu."
            unreadCount: 2
            membersSummary: "15 membri · 6 online"
            membersCountText: "15 colegi învață împreună"
            description: "Structuri pentru subiectul al III-lea, caracterizări de personaje și eseuri argumentate."
            subjectName: "Limba română"
            latestMaterialName: "Schema_eseu_sub3.pdf"
            latestMaterialSize: "1,1 MB"
            secondMaterialName: "Curente_literare.pdf"
            secondMaterialMeta: "PDF · 620 KB"
            noteTitle: "Claritate și argumente solide."
            noteSubtitle: "Exersăm câte un eseu pe săptămână."
            muteMessages: false
            muteCalls: true
            onlyMentions: false
        }
        ListElement {
            groupId: "phys"
            symbol: "F"
            name: "Fizică pe înțeles"
            lastTime: "09:26"
            lastMessage: "Andrei: Cine verifică problema 4?"
            unreadCount: 1
            membersSummary: "9 membri · 3 online"
            membersCountText: "9 colegi învață împreună"
            description: "Mecanică, termodinamică și electricitate explicate pe pași simpli."
            subjectName: "Fizică"
            latestMaterialName: "Probleme_mecanica.pdf"
            latestMaterialSize: "3,2 MB"
            secondMaterialName: "Constante_fizice.pdf"
            secondMaterialMeta: "PDF · 410 KB"
            noteTitle: "Desenează forțele înainte de calcul."
            noteSubtitle: "Orice problemă devine mai ușoară."
            muteMessages: false
            muteCalls: false
            onlyMentions: true
        }
        ListElement {
            groupId: "bio"
            symbol: "BB"
            name: "Biologie · BAC"
            lastTime: "Ieri"
            lastMessage: "Maria: Ne auzim după ore."
            unreadCount: 3
            membersSummary: "18 membri · 5 online"
            membersCountText: "18 colegi învață împreună"
            description: "Anatomie, genetică și grile recapitulative pentru examen."
            subjectName: "Biologie"
            latestMaterialName: "Sistemul_nervos.pdf"
            latestMaterialSize: "1,9 MB"
            secondMaterialName: "Sinteza_genetica.pdf"
            secondMaterialMeta: "PDF · 950 KB"
            noteTitle: "Recapitulare vizuală zilnică."
            noteSubtitle: "Schemele fixează cel mai bine noțiunile."
            muteMessages: false
            muteCalls: false
            onlyMentions: false
        }
        ListElement {
            groupId: "en"
            symbol: "En"
            name: "English study club"
            lastTime: "Ieri"
            lastMessage: "Alex: Thanks for the notes!"
            unreadCount: 0
            membersSummary: "14 membri · 2 online"
            membersCountText: "14 colegi învață împreună"
            description: "Speaking practice, essay writing and Cambridge exam preparation."
            subjectName: "Limba engleză"
            latestMaterialName: "Linking_Words_C1.pdf"
            latestMaterialSize: "780 KB"
            secondMaterialName: "Idioms_Practice.pdf"
            secondMaterialMeta: "PDF · 510 KB"
            noteTitle: "Practice makes progress."
            noteSubtitle: "A new topic every Tuesday."
            muteMessages: false
            muteCalls: false
            onlyMentions: false
        }
        ListElement {
            groupId: "hist"
            symbol: "H"
            name: "Istorie în pași mici"
            lastTime: "Lun."
            lastMessage: "Elena: Recapitulăm perioada interbelică."
            unreadCount: 0
            membersSummary: "11 membri · 2 online"
            membersCountText: "11 colegi învață împreună"
            description: "Cronologii, autonomii locale și evoluția statului român modern."
            subjectName: "Istorie"
            latestMaterialName: "Perioada_interbelica.pdf"
            latestMaterialSize: "2,1 MB"
            secondMaterialName: "Cronologie_BAC.pdf"
            secondMaterialMeta: "PDF · 730 KB"
            noteTitle: "Conectează cauzele cu efectele."
            noteSubtitle: "Datele devin ușor de reținut."
            muteMessages: false
            muteCalls: false
            onlyMentions: false
        }
        ListElement {
            groupId: "info"
            symbol: "C++"
            name: "Info · algoritmi"
            lastTime: "Lun."
            lastMessage: "Radu: Merge și cu căutare binară."
            unreadCount: 0
            membersSummary: "16 membri · 7 online"
            membersCountText: "16 colegi învață împreună"
            description: "Grafuri, programare dinamică, backtracking și probleme de olimpiadă."
            subjectName: "Informatică"
            latestMaterialName: "Grafuri_teorie.pdf"
            latestMaterialSize: "1,6 MB"
            secondMaterialName: "Complexitati_O.pdf"
            secondMaterialMeta: "PDF · 490 KB"
            noteTitle: "Gândește întâi complexitatea."
            noteSubtitle: "Apoi scrie codul curat."
            muteMessages: false
            muteCalls: false
            onlyMentions: false
        }
    }

    // --- Deadlines pe grupuri ---
    ListModel {
        id: deadlinesModel

        ListElement {
            groupId: "math"
            title: "Simulare BAC — Subiectul III"
            dueDate: "28 nov. 2026"
        }
        ListElement {
            groupId: "math"
            title: "Fișă integrale definite"
            dueDate: "2 dec. 2026"
        }
        ListElement {
            groupId: "ro"
            title: "Eseu argumentativ: Ion"
            dueDate: "29 nov. 2026"
        }
        ListElement {
            groupId: "phys"
            title: "Test recapitulativ Mecanică"
            dueDate: "1 dec. 2026"
        }
        ListElement {
            groupId: "bio"
            title: "Grile Sistemul nervos"
            dueDate: "30 nov. 2026"
        }
        ListElement {
            groupId: "en"
            title: "C1 Opinion Essay Draft"
            dueDate: "3 dec. 2026"
        }
        ListElement {
            groupId: "hist"
            title: "Sinteză Constitutiile României"
            dueDate: "4 dec. 2026"
        }
        ListElement {
            groupId: "info"
            title: "Probleme Grafuri orientate"
            dueDate: "27 nov. 2026"
        }
    }

    ListModel {
        id: messagesModel

        ListElement {
            groupId: "math"
            sender: "Ana Ionescu"
            time: "09:32"
            text: "Bună! La exercițiul 5, punctul b, folosim formula de integrare prin părți?"
            isOwn: false
            attachmentName: ""
            attachmentMeta: ""
        }
        ListElement {
            groupId: "math"
            sender: "Mihai Dobre"
            time: "09:36"
            text: "Da, alegi u = x și dv = eˣ dx. Am pus mai jos pașii mei."
            isOwn: false
            attachmentName: "Integrale_rezolvări.pdf"
            attachmentMeta: "PDF · 2,4 MB"
        }
        ListElement {
            groupId: "math"
            sender: "VaseaCuriosul67"
            time: "09:42"
            text: "Mulțumesc! După ce obțin primitiva, înlocuiesc capetele intervalului, nu?"
            isOwn: true
            attachmentName: ""
            attachmentMeta: ""
        }
        ListElement {
            groupId: "math"
            sender: "Ana Ionescu"
            time: "09:45"
            text: "Exact! Calculezi F(1) − F(0). Așa îți rămâne rezultatul final."
            isOwn: false
            attachmentName: ""
            attachmentMeta: ""
        }
    }

    // --- Comutator tip Instagram (Pill Switch) ---
    component SettingSwitch: Rectangle {
        id: swRoot
        property bool checked: false
        signal toggled(bool newValue)

        width: 44
        height: 24
        radius: 12
        color: checked
               ? Theme.accentCyan
               : Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.24 : 0.18)

        Behavior on color { ColorAnimation { duration: 140 } }

        Rectangle {
            width: 18
            height: 18
            radius: 9
            y: 3
            x: swRoot.checked ? (parent.width - width - 3) : 3
            color: swRoot.checked ? Theme.darkBg : Theme.lightBg

            Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        }

        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler {
            onTapped: swRoot.toggled(!swRoot.checked)
        }
    }

    // --- Iconițe vectoriale (Canvas) adaptate automat la Theme ---
    component VectorIcon: Canvas {
        id: iconCanvas
        property string kind: "chat" // "chat" | "settings" | "moon" | "sun" | "bell" | "search" | "more" | "file" | "chevron" | "clip" | "smile" | "back" | "check" | "leave" | "calendar"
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
            } else if (kind === "more") {
                ctx.beginPath()
                ctx.arc(w * 0.22, h * 0.50, w * 0.07, 0, Math.PI * 2)
                ctx.arc(w * 0.50, h * 0.50, w * 0.07, 0, Math.PI * 2)
                ctx.arc(w * 0.78, h * 0.50, w * 0.07, 0, Math.PI * 2)
                ctx.fill()
            } else if (kind === "file") {
                ctx.beginPath()
                ctx.moveTo(w * 0.24, h * 0.14)
                ctx.lineTo(w * 0.58, h * 0.14)
                ctx.lineTo(w * 0.76, h * 0.32)
                ctx.lineTo(w * 0.76, h * 0.86)
                ctx.lineTo(w * 0.24, h * 0.86)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(w * 0.58, h * 0.14)
                ctx.lineTo(w * 0.58, h * 0.32)
                ctx.lineTo(w * 0.76, h * 0.32)
                ctx.stroke()
            } else if (kind === "chevron") {
                ctx.beginPath()
                ctx.moveTo(w * 0.38, h * 0.24)
                ctx.lineTo(w * 0.65, h * 0.50)
                ctx.lineTo(w * 0.38, h * 0.76)
                ctx.stroke()
            } else if (kind === "clip") {
                ctx.beginPath()
                ctx.moveTo(w * 0.65, h * 0.30)
                ctx.lineTo(w * 0.36, h * 0.59)
                ctx.arc(w * 0.43, h * 0.66, w * 0.10, 0.75 * Math.PI, 1.75 * Math.PI, true)
                ctx.lineTo(w * 0.72, h * 0.37)
                ctx.arc(w * 0.61, h * 0.26, w * 0.15, 1.75 * Math.PI, 0.75 * Math.PI, true)
                ctx.lineTo(w * 0.30, h * 0.57)
                ctx.stroke()
            } else if (kind === "smile") {
                ctx.beginPath()
                ctx.arc(w * 0.50, h * 0.50, w * 0.36, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(w * 0.38, h * 0.42, w * 0.04, 0, Math.PI * 2)
                ctx.arc(w * 0.62, h * 0.42, w * 0.04, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(w * 0.50, h * 0.52, w * 0.18, 0.15 * Math.PI, 0.85 * Math.PI, false)
                ctx.stroke()
            } else if (kind === "back") {
                ctx.beginPath()
                ctx.moveTo(w * 0.65, h * 0.22)
                ctx.lineTo(w * 0.35, h * 0.50)
                ctx.lineTo(w * 0.65, h * 0.78)
                ctx.stroke()
            } else if (kind === "check") {
                ctx.beginPath()
                ctx.moveTo(w * 0.22, h * 0.52)
                ctx.lineTo(w * 0.42, h * 0.72)
                ctx.lineTo(w * 0.78, h * 0.30)
                ctx.stroke()
            } else if (kind === "leave") {
                ctx.beginPath()
                ctx.moveTo(w * 0.52, h * 0.18)
                ctx.lineTo(w * 0.22, h * 0.18)
                ctx.lineTo(w * 0.22, h * 0.82)
                ctx.lineTo(w * 0.52, h * 0.82)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(w * 0.44, h * 0.50)
                ctx.lineTo(w * 0.82, h * 0.50)
                ctx.moveTo(w * 0.66, h * 0.34)
                ctx.lineTo(w * 0.82, h * 0.50)
                ctx.lineTo(w * 0.66, h * 0.66)
                ctx.stroke()
            } else if (kind === "calendar") {
                ctx.beginPath()
                ctx.roundedRect(w * 0.18, h * 0.24, w * 0.64, h * 0.58, w * 0.10, h * 0.10)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(w * 0.34, h * 0.16)
                ctx.lineTo(w * 0.34, h * 0.30)
                ctx.moveTo(w * 0.66, h * 0.16)
                ctx.lineTo(w * 0.66, h * 0.30)
                ctx.moveTo(w * 0.18, h * 0.42)
                ctx.lineTo(w * 0.82, h * 0.42)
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

                // Tab 1: Grupuri / Chats (activ)
                Rectangle {
                    Layout.alignment: Qt.AlignCenter
                    Layout.column: root.isMobile ? 1 : 0
                    Layout.row: 0
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    radius: Theme.space12
                    color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.16)

                    VectorIcon {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        kind: "chat"
                        iconColor: Theme.accentCyan
                    }

                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: {
                            root.mobileViewingChat = false
                            root.mobileDetailsOpen = false
                            PageMgr.setCurrentPath("/chats")
                        }
                    }
                }

                // Tab 2: Setări
                Rectangle {
                    Layout.alignment: Qt.AlignCenter
                    Layout.column: root.isMobile ? 0 : 0
                    Layout.row: root.isMobile ? 0 : 1
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    radius: Theme.space12
                    color: settingsHover.hovered
                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                           : "transparent"

                    VectorIcon {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        kind: "settings"
                        iconColor: Theme.text
                    }

                    HoverHandler {
                        id: settingsHover
                        cursorShape: Qt.PointingHandCursor
                    }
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
        // 2. ZONA DE LUCRU (Search Header + Inbox cu 3 coloane pe Desktop)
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

                    // Câmp căutare
                    Rectangle {
                        id: searchBox
                        Layout.fillWidth: root.isMobile
                        Layout.preferredWidth: root.isMobile ? -1 : Math.min(659, parent.width - 84)
                        Layout.preferredHeight: 44
                        radius: Theme.space16
                        color: root.searchBgColor
                        border.width: searchInput.activeFocus ? 2 : 1
                        border.color: searchInput.activeFocus ? Theme.focusColor : root.searchBorderColor

                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: searchInput.forceActiveFocus() }

                        // Utilizatorii găsiți
                        Popup {
                            id: searchPopup
                            y: searchBox.height + Theme.space8
                            width: searchBox.width
                            padding: Theme.space8
                            closePolicy: Popup.CloseOnPressOutsideParent

                            background: Rectangle {
                                radius: Theme.space12
                                color: Theme.bg
                                border.width: 1
                                border.color: root.borderColor
                            }

                            contentItem: ListView {
                                implicitHeight: SearchForm.message !== "" ? 48 : Math.min(contentHeight, 360)
                                clip: true
                                model: SearchForm.users

                                Text {
                                    anchors.fill: parent
                                    visible: SearchForm.message !== ""
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    text: SearchForm.message
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fsSmall
                                    color: Theme.text
                                    opacity: 0.65
                                }

                                delegate: RowLayout {
                                    readonly property var requestStatus: SearchForm.friendRequests[modelData.username]
                                                                          ?? (modelData.related ? 409 : undefined)

                                    width: ListView.view.width
                                    height: 60
                                    spacing: Theme.space12

                                    Settings.CircularAvatar {
                                        Layout.preferredWidth: 40
                                        Layout.preferredHeight: 40
                                        Layout.leftMargin: Theme.space8
                                        source: modelData.photo
                                        fallbackText: modelData.name.charAt(0).toUpperCase()
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: Theme.space4

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.username
                                            font.family: Theme.fontFamily
                                            font.weight: Font.DemiBold
                                            font.pixelSize: Theme.fsSmall
                                            color: Theme.text
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: requestStatus === undefined ? modelData.name : root.friendRequestText(requestStatus)
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fsSmall
                                            color: Theme.text
                                            opacity: 0.65
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Button {
                                        Layout.preferredWidth: 40
                                        Layout.preferredHeight: 40
                                        Layout.rightMargin: Theme.space8
                                        // Rămâne vizibil la eroare de server, ca să poți încerca din nou
                                        visible: modelData.username !== SettingsForm.username
                                                 && (requestStatus === undefined || requestStatus >= 500)
                                        text: qsTr("Adaugă prieten")
                                        display: AbstractButton.IconOnly
                                        focusPolicy: Qt.TabFocus   // clicul nu scoate cursorul din căutare
                                        icon.source: "../assets/icons/AddFriend.svg"
                                        icon.width: 22
                                        icon.height: 22
                                        icon.color: hovered ? Theme.accentCyan : Theme.text
                                        background: Rectangle {
                                            radius: Theme.space8
                                            color: parent.hovered
                                                   ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.18)
                                                   : Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.06)
                                        }
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        onClicked: SearchForm.addFriend(modelData.username)
                                    }
                                }
                            }
                        }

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
                                onTextChanged: {
                                    root.searchQuery = text
                                    searchTimer.restart()
                                }
                                Keys.onEscapePressed: searchPopup.close()
                                TapHandler { onTapped: if (SearchForm.users.length > 0) searchPopup.open() }

                                Text {
                                    anchors.fill: parent
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Caută grupuri sau utilizatori...")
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

            // --- Conținut principal: Study Inbox ---
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // =================================================================
                // COLOANA A: Lista grupurilor de studiu
                // =================================================================
                Item {
                    id: groupsColumn
                    visible: !root.isMobile || !root.mobileViewingChat
                    Layout.fillHeight: true
                    Layout.fillWidth: root.isMobile
                    Layout.preferredWidth: root.isMobile
                                           ? root.width
                                           : Math.min(420, Math.max(300, root.width * 0.24))

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 1
                        color: root.borderColor
                        visible: !root.isMobile
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.topMargin: 28
                        anchors.bottomMargin: Theme.space24
                        anchors.leftMargin: Theme.space24
                        anchors.rightMargin: Theme.space24
                        spacing: Theme.space24

                        // Titlu și subtitlu
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Theme.space4

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Grupuri")
                                font.family: Theme.fontFamily
                                font.weight: Font.DemiBold
                                font.pixelSize: Theme.fsH4
                                font.letterSpacing: 1.55
                                color: Theme.text
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Un loc pentru fiecare materie.")
                                font.family: Theme.fontFamily
                                font.weight: Font.Normal
                                font.pixelSize: Theme.fsSmall
                                color: Theme.text
                                opacity: 0.58
                            }
                        }

                        // Filtre ("Toate · 7", "Necitite · 3")
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            spacing: Theme.space8

                            Rectangle {
                                implicitWidth: allLabel.implicitWidth + Theme.space12 * 2
                                implicitHeight: 36
                                radius: Theme.space8
                                color: root.selectedFilter === "all"
                                       ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.15)
                                       : "transparent"

                                Text {
                                    id: allLabel
                                    anchors.centerIn: parent
                                    text: qsTr("Toate · ") + groupsModel.count
                                    font.family: Theme.fontFamily
                                    font.weight: root.selectedFilter === "all" ? Font.DemiBold : Font.Medium
                                    font.pixelSize: Theme.fsSmall
                                    color: Theme.text
                                    opacity: root.selectedFilter === "all" ? 1.0 : 0.58
                                }

                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: root.selectedFilter = "all" }
                            }

                            Rectangle {
                                implicitWidth: unreadLabel.implicitWidth + Theme.space12 * 2
                                implicitHeight: 36
                                radius: Theme.space8
                                color: root.selectedFilter === "unread"
                                       ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.15)
                                       : "transparent"

                                Text {
                                    id: unreadLabel
                                    anchors.centerIn: parent
                                    text: qsTr("Necitite · ") + root.unreadGroupsCount
                                    font.family: Theme.fontFamily
                                    font.weight: root.selectedFilter === "unread" ? Font.DemiBold : Font.Medium
                                    font.pixelSize: Theme.fsSmall
                                    color: Theme.text
                                    opacity: root.selectedFilter === "unread" ? 1.0 : 0.58
                                }

                                HoverHandler { cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: root.selectedFilter = "unread" }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        // Lista conversațiilor
                        ListView {
                            id: groupsList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            model: groupsModel
                            spacing: Theme.space8
                            clip: true

                            delegate: Item {
                                id: groupDelegate
                                readonly property bool isVisibleItem: root.matchesFilterAndSearch(model)
                                readonly property bool isSelected: index === root.selectedGroupIndex

                                width: groupsList.width
                                height: isVisibleItem ? 100 : 0
                                visible: isVisibleItem

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.space12
                                    color: groupDelegate.isSelected
                                           ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)
                                           : (groupHover.hovered
                                              ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.04)
                                              : "transparent")

                                    HoverHandler {
                                        id: groupHover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler {
                                        onTapped: root.selectGroup(index)
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: Theme.space12
                                        anchors.rightMargin: Theme.space12
                                        anchors.topMargin: Theme.space16
                                        anchors.bottomMargin: Theme.space16
                                        spacing: Theme.space12

                                        Rectangle {
                                            width: 44
                                            height: 44
                                            radius: Theme.space12
                                            color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)

                                            Text {
                                                anchors.centerIn: parent
                                                text: model.symbol
                                                font.family: Theme.fontFamily
                                                font.weight: Font.DemiBold
                                                font.pixelSize: Theme.fsH6
                                                color: Theme.focusColor
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: Theme.space8

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: Theme.space8

                                                Text {
                                                    Layout.fillWidth: true
                                                    text: model.name
                                                    font.family: Theme.fontFamily
                                                    font.weight: Font.DemiBold
                                                    font.pixelSize: Theme.fsBase
                                                    color: Theme.text
                                                    elide: Text.ElideRight
                                                }

                                                Text {
                                                    text: model.lastTime
                                                    font.family: Theme.fontFamily
                                                    font.weight: Font.Normal
                                                    font.pixelSize: Theme.fsMin
                                                    color: Theme.text
                                                    opacity: 0.58
                                                }
                                            }

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: Theme.space8

                                                Text {
                                                    Layout.fillWidth: true
                                                    text: model.lastMessage
                                                    font.family: Theme.fontFamily
                                                    font.weight: Font.Normal
                                                    font.pixelSize: Theme.fsSmall
                                                    color: Theme.text
                                                    opacity: 0.58
                                                    elide: Text.ElideRight
                                                }

                                                Rectangle {
                                                    visible: model.unreadCount > 0
                                                    width: 24
                                                    height: 24
                                                    radius: Theme.space8
                                                    color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.22)

                                                    Text {
                                                        anchors.centerIn: parent
                                                        text: model.unreadCount
                                                        font.family: Theme.fontFamily
                                                        font.weight: Font.DemiBold
                                                        font.pixelSize: Theme.fsMin
                                                        color: Theme.text
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // =================================================================
                // COLOANA B: Conversația activă
                // =================================================================
                Item {
                    id: conversationColumn
                    visible: !root.isMobile || (root.mobileViewingChat && !root.mobileDetailsOpen)
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 1
                        color: root.borderColor
                        visible: !root.isMobile && detailsColumn.visible
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        // --- Header conversație ---
                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.isMobile ? 76 : 104

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 2
                                color: root.borderColor
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: root.isMobile ? Theme.space16 : Theme.space32
                                anchors.rightMargin: root.isMobile ? Theme.space16 : Theme.space32
                                spacing: Theme.space16

                                // Buton înapoi pe mobil
                                Rectangle {
                                    visible: root.isMobile
                                    width: 36
                                    height: 36
                                    radius: Theme.space8
                                    color: mobileBackHover.hovered
                                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                           : "transparent"

                                    VectorIcon {
                                        anchors.centerIn: parent
                                        width: 22
                                        height: 22
                                        kind: "back"
                                        iconColor: Theme.text
                                    }

                                    HoverHandler {
                                        id: mobileBackHover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler { onTapped: root.mobileViewingChat = false }
                                }

                                // Simbol materie (56x56 pe desktop)
                                Rectangle {
                                    width: root.isMobile ? 44 : 56
                                    height: root.isMobile ? 44 : 56
                                    radius: Theme.space12
                                    color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)

                                    Text {
                                        anchors.centerIn: parent
                                        text: root.currentGroup ? root.currentGroup.symbol : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: root.isMobile ? Theme.fsH6 : Theme.fsH4
                                        color: Theme.accentCyan
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.space4

                                    Text {
                                        Layout.fillWidth: true
                                        text: root.currentGroup ? root.currentGroup.name : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: root.isMobile ? Theme.fsH6 : Theme.fsH5
                                        color: Theme.text
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: root.currentGroup ? root.currentGroup.membersSummary : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Normal
                                        font.pixelSize: Theme.fsSmall
                                        color: Theme.text
                                        opacity: 0.58
                                        elide: Text.ElideRight
                                    }
                                }

                                // Buton 3 puncte -> Toggle pentru meniul lateral al conversației
                                Rectangle {
                                    width: 36
                                    height: 36
                                    radius: Theme.space8
                                    color: moreConvHover.hovered
                                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                           : (root.isDetailsVisible
                                              ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)
                                              : "transparent")

                                    VectorIcon {
                                        anchors.centerIn: parent
                                        width: 24
                                        height: 24
                                        kind: "more"
                                        iconColor: root.isDetailsVisible ? Theme.accentCyan : Theme.text
                                    }

                                    HoverHandler {
                                        id: moreConvHover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler {
                                        onTapped: {
                                            if (root.isMobile)
                                                root.mobileDetailsOpen = !root.mobileDetailsOpen
                                            else
                                                root.desktopDetailsOpen = !root.desktopDetailsOpen
                                        }
                                    }
                                }
                            }
                        }

                        // --- Bară ultimul material partajat (cu efect de hover) ---
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 64
                            color: latestMaterialHover.hovered
                                   ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.05)
                                   : "transparent"

                            Behavior on color { ColorAnimation { duration: 120 } }

                            HoverHandler {
                                id: latestMaterialHover
                                cursorShape: Qt.PointingHandCursor
                            }
                            TapHandler {
                                onTapped: {
                                    if (root.currentGroup)
                                        root.materialClicked(root.currentGroup.latestMaterialName)
                                }
                            }

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 1
                                color: root.borderColor
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: root.isMobile ? Theme.space16 : Theme.space32
                                anchors.rightMargin: root.isMobile ? Theme.space16 : Theme.space32
                                spacing: Theme.space12

                                VectorIcon {
                                    width: 22
                                    height: 22
                                    kind: "file"
                                    iconColor: latestMaterialHover.hovered ? Theme.accentCyan : Theme.text
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        text: qsTr("ULTIMUL MATERIAL PARTAJAT")
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: Theme.fsMin
                                        color: Theme.text
                                        opacity: 0.58
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: root.currentGroup ? root.currentGroup.latestMaterialName : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Medium
                                        font.pixelSize: Theme.fsSmall
                                        color: Theme.text
                                        elide: Text.ElideRight
                                    }
                                }

                                Text {
                                    text: root.currentGroup ? root.currentGroup.latestMaterialSize : ""
                                    font.family: Theme.fontFamily
                                    font.weight: Font.Normal
                                    font.pixelSize: Theme.fsMin
                                    color: Theme.text
                                    opacity: 0.58
                                }
                            }
                        }

                        // --- Lista mesajelor ---
                        ListView {
                            id: messagesList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            model: messagesModel
                            topMargin: Theme.space24
                            bottomMargin: Theme.space24
                            leftMargin: root.isMobile ? Theme.space16 : Theme.space32
                            rightMargin: root.isMobile ? Theme.space16 : Theme.space32
                            spacing: Theme.space24
                            clip: true

                            header: Item {
                                width: messagesList.width - messagesList.leftMargin - messagesList.rightMargin
                                height: 36

                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    anchors.top: parent.top
                                    text: qsTr("Astăzi, 18 mai")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.Medium
                                    font.pixelSize: Theme.fsMin
                                    color: Theme.text
                                    opacity: 0.58
                                }
                            }

                            delegate: Item {
                                id: msgDelegate
                                readonly property bool belongsToGroup: root.currentGroup
                                                                     && model.groupId === root.currentGroup.groupId
                                readonly property real availableW: messagesList.width - messagesList.leftMargin - messagesList.rightMargin

                                width: availableW
                                height: belongsToGroup ? msgCol.implicitHeight : 0
                                visible: belongsToGroup

                                ColumnLayout {
                                    id: msgCol
                                    width: parent.width
                                    spacing: Theme.space8

                                    // Metadata: Nume expeditor + oră
                                    RowLayout {
                                        Layout.alignment: model.isOwn ? Qt.AlignRight : Qt.AlignLeft
                                        spacing: Theme.space8

                                        Text {
                                            text: model.sender
                                            font.family: Theme.fontFamily
                                            font.weight: Font.DemiBold
                                            font.pixelSize: Theme.fsSmall
                                            color: Theme.text
                                        }

                                        Text {
                                            text: model.time
                                            font.family: Theme.fontFamily
                                            font.weight: Font.Normal
                                            font.pixelSize: Theme.fsMin
                                            color: Theme.text
                                            opacity: 0.58
                                        }
                                    }

                                    // Bula de mesaj
                                    Rectangle {
                                        Layout.alignment: model.isOwn ? Qt.AlignRight : Qt.AlignLeft
                                        Layout.preferredWidth: Math.min(msgDelegate.availableW * 0.85, model.isOwn ? 640 : 690)
                                        implicitHeight: bubbleCol.implicitHeight + Theme.space16 * 2
                                        radius: Theme.space12
                                        color: model.isOwn
                                               ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.16)
                                               : root.surfaceTintCard

                                        ColumnLayout {
                                            id: bubbleCol
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            anchors.leftMargin: 20
                                            anchors.rightMargin: 20
                                            spacing: Theme.space12

                                            Text {
                                                Layout.fillWidth: true
                                                text: model.text
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Normal
                                                font.pixelSize: Theme.fsBase
                                                lineHeight: 1.35
                                                color: Theme.text
                                                wrapMode: Text.WordWrap
                                            }

                                            // Atașament PDF opțional
                                            Rectangle {
                                                visible: model.attachmentName.length > 0
                                                Layout.fillWidth: true
                                                implicitHeight: 68
                                                radius: Theme.space8
                                                color: attachHover.hovered
                                                       ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.16)
                                                       : Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.10)

                                                HoverHandler {
                                                    id: attachHover
                                                    cursorShape: Qt.PointingHandCursor
                                                }

                                                RowLayout {
                                                    anchors.fill: parent
                                                    anchors.margins: Theme.space12
                                                    spacing: Theme.space12

                                                    VectorIcon {
                                                        width: 28
                                                        height: 28
                                                        kind: "file"
                                                        iconColor: Theme.text
                                                    }

                                                    ColumnLayout {
                                                        Layout.fillWidth: true
                                                        spacing: Theme.space4

                                                        Text {
                                                            Layout.fillWidth: true
                                                            text: model.attachmentName
                                                            font.family: Theme.fontFamily
                                                            font.weight: Font.DemiBold
                                                            font.pixelSize: Theme.fsSmall
                                                            color: Theme.text
                                                            elide: Text.ElideRight
                                                        }

                                                        Text {
                                                            text: model.attachmentMeta
                                                            font.family: Theme.fontFamily
                                                            font.weight: Font.Normal
                                                            font.pixelSize: Theme.fsMin
                                                            color: Theme.text
                                                            opacity: 0.58
                                                        }
                                                    }

                                                    VectorIcon {
                                                        width: 18
                                                        height: 18
                                                        kind: "chevron"
                                                        iconColor: Theme.text
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // --- Zona de compunere mesaj ---
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: root.isMobile ? Theme.space16 : Theme.space32
                            Layout.rightMargin: root.isMobile ? Theme.space16 : Theme.space32
                            Layout.topMargin: Theme.space16
                            Layout.bottomMargin: Theme.space24
                            spacing: Theme.space12

                            // Selector rapid emoji (deschis la click pe iconița emoji)
                            Rectangle {
                                visible: root.emojiPickerOpen
                                implicitWidth: emojiRow.implicitWidth + Theme.space16 * 2
                                implicitHeight: 44
                                radius: Theme.space12
                                color: Theme.bg
                                border.width: 1
                                border.color: root.borderColor

                                Rectangle {
                                    anchors.fill: parent
                                    radius: parent.radius
                                    color: root.surfaceTintCard
                                }

                                RowLayout {
                                    id: emojiRow
                                    anchors.centerIn: parent
                                    spacing: Theme.space8

                                    Repeater {
                                        model: ["👍", "✅", "📚", "💡", "🔥", "🎉", "🤔"]

                                        delegate: Rectangle {
                                            width: 32
                                            height: 32
                                            radius: Theme.space8
                                            color: singleEmojiHover.hovered
                                                   ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                                   : "transparent"

                                            Text {
                                                anchors.centerIn: parent
                                                text: modelData
                                                font.pixelSize: 18
                                            }

                                            HoverHandler {
                                                id: singleEmojiHover
                                                cursorShape: Qt.PointingHandCursor
                                            }
                                            TapHandler {
                                                onTapped: {
                                                    composerInput.insert(composerInput.cursorPosition, modelData)
                                                    composerInput.forceActiveFocus()
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: Math.max(96, composerCol.implicitHeight + Theme.space16 * 2)
                                radius: Theme.space12
                                color: root.surfaceTintCard
                                border.width: composerInput.activeFocus ? 1 : 0
                                border.color: Theme.focusColor

                                ColumnLayout {
                                    id: composerCol
                                    anchors.fill: parent
                                    anchors.margins: Theme.space16
                                    spacing: Theme.space12

                                    TextArea {
                                        id: composerInput
                                        Layout.fillWidth: true
                                        implicitHeight: Math.max(28, contentHeight)
                                        padding: 0
                                        background: null
                                        wrapMode: TextEdit.Wrap
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Normal
                                        font.pixelSize: Theme.fsBase
                                        color: Theme.text
                                        selectionColor: Theme.focusColor
                                        placeholderText: qsTr("Scrie un mesaj pentru grup…")
                                        placeholderTextColor: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.58)

                                        Keys.onReturnPressed: function(event) {
                                            if (event.modifiers & Qt.ShiftModifier) {
                                                event.accepted = false
                                            } else {
                                                event.accepted = true
                                                root.sendCurrentMessage()
                                            }
                                        }
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 36
                                        spacing: Theme.space12

                                        // Atașare fișier
                                        Rectangle {
                                            width: 36
                                            height: 36
                                            radius: Theme.space8
                                            color: clipHover.hovered
                                                   ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                                   : "transparent"

                                            VectorIcon {
                                                anchors.centerIn: parent
                                                width: 22
                                                height: 22
                                                kind: "clip"
                                                iconColor: Theme.text
                                            }

                                            HoverHandler {
                                                id: clipHover
                                                cursorShape: Qt.PointingHandCursor
                                            }
                                        }

                                        // Emoji (același efect de hover cu cele 3 puncte din header)
                                        Rectangle {
                                            width: 36
                                            height: 36
                                            radius: Theme.space8
                                            color: emojiHover.hovered
                                                   ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                                   : (root.emojiPickerOpen
                                                      ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)
                                                      : "transparent")

                                            VectorIcon {
                                                anchors.centerIn: parent
                                                width: 22
                                                height: 22
                                                kind: "smile"
                                                iconColor: root.emojiPickerOpen ? Theme.accentCyan : Theme.text
                                            }

                                            HoverHandler {
                                                id: emojiHover
                                                cursorShape: Qt.PointingHandCursor
                                            }
                                            TapHandler {
                                                onTapped: root.emojiPickerOpen = !root.emojiPickerOpen
                                            }
                                        }

                                        Item { Layout.fillWidth: true }

                                        Rectangle {
                                            width: 110
                                            height: 36
                                            radius: Theme.space16
                                            color: sendMouse.pressed
                                                   ? Qt.darker(Theme.accentCyan, 1.12)
                                                   : (sendMouse.containsMouse ? Qt.lighter(Theme.accentCyan, 1.06) : Theme.accentCyan)

                                            Text {
                                                anchors.centerIn: parent
                                                text: qsTr("Trimite")
                                                font.family: Theme.fontFamily
                                                font.weight: Font.DemiBold
                                                font.pixelSize: Theme.fsSmall
                                                color: Theme.lightBg
                                            }

                                            MouseArea {
                                                id: sendMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: root.sendCurrentMessage()
                                            }
                                        }
                                    }
                                }
                            }

                            Text {
                                visible: !root.isMobile
                                text: qsTr("Enter pentru a trimite · Shift + Enter pentru un rând nou")
                                font.family: Theme.fontFamily
                                font.weight: Font.Normal
                                font.pixelSize: Theme.fsMin
                                color: Theme.text
                                opacity: 0.58
                            }
                        }
                    }
                }

                // =================================================================
                // COLOANA C: Meniul lateral al conversației (Detalii grup)
                // =================================================================
                Rectangle {
                    id: detailsColumn
                    visible: root.isDetailsVisible
                    Layout.fillHeight: true
                    Layout.fillWidth: root.isMobile
                    Layout.preferredWidth: root.isMobile
                                           ? root.width
                                           : Math.min(400, Math.max(300, root.width * 0.22))
                    color: root.surfaceTintDetails

                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: Math.max(height, detailsContent.implicitHeight + 52)
                        clip: true

                        ColumnLayout {
                            id: detailsContent
                            width: parent.width - Theme.space24 * 2
                            x: Theme.space24
                            y: 28
                            height: Math.max(implicitHeight, detailsColumn.height - 52)
                            spacing: Theme.space24

                            // Header panou lateral (cu buton înapoi pe Mobil)
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space12

                                Rectangle {
                                    visible: root.isMobile
                                    width: 36
                                    height: 36
                                    radius: Theme.space8
                                    color: detailsBackHover.hovered
                                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                           : "transparent"

                                    VectorIcon {
                                        anchors.centerIn: parent
                                        width: 22
                                        height: 22
                                        kind: "back"
                                        iconColor: Theme.text
                                    }

                                    HoverHandler {
                                        id: detailsBackHover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler { onTapped: root.mobileDetailsOpen = false }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("Detalii grup")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsH6
                                    color: Theme.text
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space16

                                Rectangle {
                                    Layout.alignment: Qt.AlignHCenter
                                    width: 80
                                    height: 80
                                    radius: Theme.space12
                                    color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)

                                    Text {
                                        anchors.centerIn: parent
                                        text: root.currentGroup ? root.currentGroup.symbol : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: Theme.fsH4
                                        color: Theme.focusColor
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: root.currentGroup ? root.currentGroup.name : ""
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsH5
                                    color: Theme.text
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: root.currentGroup ? root.currentGroup.membersCountText : ""
                                    font.family: Theme.fontFamily
                                    font.weight: Font.Normal
                                    font.pixelSize: Theme.fsSmall
                                    color: Theme.text
                                    opacity: 0.58
                                }
                            }

                            // Descriere
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space12

                                Text {
                                    text: qsTr("DESCRIERE")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsMin
                                    color: Theme.text
                                    opacity: 0.58
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: root.currentGroup ? root.currentGroup.description : ""
                                    font.family: Theme.fontFamily
                                    font.weight: Font.Normal
                                    font.pixelSize: Theme.fsBase
                                    lineHeight: 1.35
                                    color: Theme.text
                                    wrapMode: Text.WordWrap
                                }
                            }

                            // Materie
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space12

                                Text {
                                    text: qsTr("MATERIE")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsMin
                                    color: Theme.text
                                    opacity: 0.58
                                }

                                Rectangle {
                                    implicitWidth: subjectTagText.implicitWidth + Theme.space12 * 2
                                    implicitHeight: 36
                                    radius: Theme.space8
                                    color: Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.14)

                                    Text {
                                        id: subjectTagText
                                        anchors.centerIn: parent
                                        text: root.currentGroup ? root.currentGroup.subjectName : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Medium
                                        font.pixelSize: Theme.fsSmall
                                        color: Theme.text
                                    }
                                }
                            }

                            // =====================================================
                            // DEADLINES (titlu + dată scadentă)
                            // =====================================================
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space12

                                Text {
                                    text: qsTr("DEADLINES")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsMin
                                    color: Theme.text
                                    opacity: 0.58
                                }

                                Repeater {
                                    model: deadlinesModel

                                    delegate: Rectangle {
                                        readonly property bool belongsToGroup: root.currentGroup
                                                                             && model.groupId === root.currentGroup.groupId

                                        visible: belongsToGroup
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: belongsToGroup ? (deadlineRow.implicitHeight + Theme.space12 * 2) : 0
                                        radius: Theme.space12
                                        color: root.surfaceTintCard

                                        RowLayout {
                                            id: deadlineRow
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            anchors.margins: Theme.space12
                                            spacing: Theme.space12

                                            VectorIcon {
                                                width: 20
                                                height: 20
                                                kind: "calendar"
                                                iconColor: Theme.focusColor
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2

                                                Text {
                                                    Layout.fillWidth: true
                                                    text: model.title
                                                    font.family: Theme.fontFamily
                                                    font.weight: Font.DemiBold
                                                    font.pixelSize: Theme.fsSmall
                                                    color: Theme.text
                                                    wrapMode: Text.WordWrap
                                                }

                                                Text {
                                                    Layout.fillWidth: true
                                                    text: qsTr("Termen: ") + model.dueDate
                                                    font.family: Theme.fontFamily
                                                    font.weight: Font.Normal
                                                    font.pixelSize: Theme.fsMin
                                                    color: Theme.text
                                                    opacity: 0.65
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // Materiale partajate
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space16

                                Text {
                                    text: qsTr("Materiale partajate")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsH6
                                    color: Theme.text
                                }

                                // Resursa 1
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: 76
                                    radius: Theme.space12
                                    color: res1Hover.hovered
                                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                           : root.surfaceTintCard

                                    HoverHandler {
                                        id: res1Hover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler {
                                        onTapped: {
                                            if (root.currentGroup)
                                                root.materialClicked(root.currentGroup.latestMaterialName)
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: Theme.space12
                                        spacing: Theme.space12

                                        VectorIcon {
                                            Layout.alignment: Qt.AlignTop
                                            width: 24
                                            height: 24
                                            kind: "file"
                                            iconColor: Theme.text
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: Theme.space4

                                            Text {
                                                Layout.fillWidth: true
                                                text: root.currentGroup ? root.currentGroup.latestMaterialName : ""
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsSmall
                                                color: Theme.text
                                                elide: Text.ElideRight
                                            }

                                            Text {
                                                text: root.currentGroup ? ("PDF · " + root.currentGroup.latestMaterialSize) : ""
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Normal
                                                font.pixelSize: Theme.fsMin
                                                color: Theme.text
                                                opacity: 0.58
                                            }
                                        }
                                    }
                                }

                                // Resursa 2
                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: 76
                                    radius: Theme.space12
                                    color: res2Hover.hovered
                                           ? Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.08)
                                           : root.surfaceTintCard

                                    HoverHandler {
                                        id: res2Hover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler {
                                        onTapped: {
                                            if (root.currentGroup)
                                                root.materialClicked(root.currentGroup.secondMaterialName)
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: Theme.space12
                                        spacing: Theme.space12

                                        VectorIcon {
                                            Layout.alignment: Qt.AlignTop
                                            width: 24
                                            height: 24
                                            kind: "file"
                                            iconColor: Theme.text
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: Theme.space4

                                            Text {
                                                Layout.fillWidth: true
                                                text: root.currentGroup ? root.currentGroup.secondMaterialName : ""
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsSmall
                                                color: Theme.text
                                                elide: Text.ElideRight
                                            }

                                            Text {
                                                text: root.currentGroup ? root.currentGroup.secondMaterialMeta : ""
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Normal
                                                font.pixelSize: Theme.fsMin
                                                color: Theme.text
                                                opacity: 0.58
                                            }
                                        }
                                    }
                                }
                            }

                            // =====================================================
                            // NOTIFICĂRI GRUP (stil Instagram: Mute messages, Mute calls, Only enable @)
                            // =====================================================
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space12

                                Text {
                                    text: qsTr("NOTIFICĂRI")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fsMin
                                    color: Theme.text
                                    opacity: 0.58
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: notifSettingsCol.implicitHeight + Theme.space16 * 2
                                    radius: Theme.space12
                                    color: root.surfaceTintCard

                                    ColumnLayout {
                                        id: notifSettingsCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.margins: Theme.space16
                                        spacing: Theme.space12

                                        // 1. Mute messages
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: Theme.space12

                                            Text {
                                                Layout.fillWidth: true
                                                text: qsTr("Dezactivează mesajele")
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsSmall
                                                color: Theme.text
                                                wrapMode: Text.WordWrap
                                            }

                                            SettingSwitch {
                                                checked: root.currentGroup ? root.currentGroup.muteMessages : false
                                                onToggled: function(newVal) {
                                                    if (root.selectedGroupIndex >= 0)
                                                        groupsModel.setProperty(root.selectedGroupIndex, "muteMessages", newVal)
                                                }
                                            }
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 1
                                            color: root.rowDividerColor
                                        }

                                        // 2. Mute calls
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: Theme.space12

                                            Text {
                                                Layout.fillWidth: true
                                                text: qsTr("Dezactivează apelurile")
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsSmall
                                                color: Theme.text
                                                wrapMode: Text.WordWrap
                                            }

                                            SettingSwitch {
                                                checked: root.currentGroup ? root.currentGroup.muteCalls : false
                                                onToggled: function(newVal) {
                                                    if (root.selectedGroupIndex >= 0)
                                                        groupsModel.setProperty(root.selectedGroupIndex, "muteCalls", newVal)
                                                }
                                            }
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 1
                                            color: root.rowDividerColor
                                        }

                                        // 3. Only enable @
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: Theme.space12

                                            Text {
                                                Layout.fillWidth: true
                                                text: qsTr("Permite doar mențiunile (@)")
                                                font.family: Theme.fontFamily
                                                font.weight: Font.Medium
                                                font.pixelSize: Theme.fsSmall
                                                color: Theme.text
                                                wrapMode: Text.WordWrap
                                            }

                                            SettingSwitch {
                                                checked: root.currentGroup ? root.currentGroup.onlyMentions : false
                                                onToggled: function(newVal) {
                                                    if (root.selectedGroupIndex >= 0)
                                                        groupsModel.setProperty(root.selectedGroupIndex, "onlyMentions", newVal)
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // Spacer pentru a împinge butonul Părăsește Grupul jos de tot
                            Item {
                                Layout.fillHeight: true
                                Layout.minimumHeight: Theme.space8
                            }

                            // =====================================================
                            // PĂRĂSEȘTE GRUPUL (WCAG AA compliant în Light & Dark Mode)
                            // =====================================================
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 48
                                radius: Theme.space12
                                color: leaveHover.hovered
                                       ? Qt.rgba(root.dangerColor.r, root.dangerColor.g, root.dangerColor.b, 0.20)
                                       : Qt.rgba(root.dangerColor.r, root.dangerColor.g, root.dangerColor.b, 0.11)
                                border.width: 1
                                border.color: Qt.rgba(root.dangerColor.r, root.dangerColor.g, root.dangerColor.b, 0.48)

                                RowLayout {
                                    anchors.centerIn: parent
                                    spacing: Theme.space8

                                    VectorIcon {
                                        width: 20
                                        height: 20
                                        kind: "leave"
                                        iconColor: root.dangerColor
                                    }

                                    Text {
                                        text: root.confirmLeavePending
                                              ? qsTr("Confirmă părăsirea grupului")
                                              : qsTr("Părăsește Grupul")
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: Theme.fsSmall
                                        color: root.dangerColor
                                    }
                                }

                                HoverHandler {
                                    id: leaveHover
                                    cursorShape: Qt.PointingHandCursor
                                }
                                TapHandler {
                                    onTapped: root.handleLeaveGroup()
                                }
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
        border.color: root.borderColor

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
                                iconColor: checkHover.hovered ? Theme.accentCyan : Theme.lightBg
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