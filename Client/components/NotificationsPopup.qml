import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Client

// Meniul de notificări, comun paginilor. Datele vin din AppState
Item {
    id: root

    property real panelX: 0
    property real panelY: 0
    property real panelWidth: 380
    property color borderColor: Theme.borderSubtle

    signal closeRequested()

    readonly property bool canDismiss: AppState.notifications.some(n => !n.isRequest)

    function timeAgo(seconds) {
        const minutes = Math.floor((Date.now() / 1000 - seconds) / 60)
        if (minutes < 1) return qsTr("Acum")
        if (minutes < 60) return qsTr("Acum %1 min").arg(minutes)
        if (minutes < 24 * 60) return qsTr("Acum %1 h").arg(Math.floor(minutes / 60))
        return new Date(seconds * 1000).toLocaleDateString(Qt.locale("ro_RO"), "d MMM yyyy")
    }

    component ActionButton: Button {
        id: actionButton
        property bool primary: false

        Layout.fillWidth: true
        implicitHeight: 36
        font.family: Theme.fontFamily
        font.weight: Font.Medium
        font.pixelSize: Theme.fsSmall
        palette.buttonText: Theme.text
        background: Rectangle {
            radius: Theme.space8
            color: actionButton.primary
                   ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, actionButton.hovered ? 0.32 : 0.18)
                   : Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, actionButton.hovered ? 0.12 : 0.06)
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.closeRequested()
    }

    Rectangle {
        x: root.panelX
        y: root.panelY
        width: root.panelWidth
        height: panelCol.implicitHeight + Theme.space16 * 2
        radius: Theme.space12
        color: Theme.bg
        border.width: 1
        border.color: root.borderColor

        // Strat de nuanță peste fundalul opac; oprește și clicurile spre fundal
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, Theme.darkMode ? 0.07 : 0.04)
            MouseArea { anchors.fill: parent }
        }

        ColumnLayout {
            id: panelCol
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
                    visible: root.canDismiss
                    text: qsTr("Confirmă tot")
                    font.family: Theme.fontFamily
                    font.weight: Font.Medium
                    font.pixelSize: Theme.fsMin
                    color: Theme.focusColor

                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: AppState.dismissAllNotifications() }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.10)
            }

            Text {
                visible: AppState.notifications.length === 0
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

            Flickable {
                visible: AppState.notifications.length > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, root.height - root.panelY - 120)
                contentHeight: listCol.implicitHeight
                clip: true

                ColumnLayout {
                    id: listCol
                    width: parent.width
                    spacing: Theme.space12

                    Repeater {
                        model: AppState.notifications

                        delegate: ColumnLayout {
                            id: notification
                            required property var modelData

                            Layout.fillWidth: true
                            Layout.margins: Theme.space8
                            spacing: Theme.space8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.space12

                                CircularAvatar {
                                    Layout.preferredWidth: 40
                                    Layout.preferredHeight: 40
                                    Layout.alignment: Qt.AlignTop
                                    source: notification.modelData.photo
                                    fallbackText: notification.modelData.name.charAt(0).toUpperCase()
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        Layout.fillWidth: true
                                        text: notification.modelData.title
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Medium
                                        font.pixelSize: Theme.fsSmall
                                        color: Theme.text
                                        wrapMode: Text.WordWrap
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        // Se recalculează la fiecare deschidere a meniului
                                        text: root.visible ? root.timeAgo(notification.modelData.createdAt) : ""
                                        font.family: Theme.fontFamily
                                        font.weight: Font.Normal
                                        font.pixelSize: Theme.fsMin
                                        color: Theme.text
                                        opacity: 0.58
                                    }
                                }

                                // Bifă în dreapta; cererile de prietenie dispar doar prin răspuns
                                Rectangle {
                                    visible: !notification.modelData.isRequest
                                    Layout.preferredWidth: 32
                                    Layout.preferredHeight: 32
                                    radius: Theme.space8
                                    color: checkHover.hovered
                                           ? Qt.rgba(Theme.accentCyan.r, Theme.accentCyan.g, Theme.accentCyan.b, 0.18)
                                           : Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.06)

                                    Canvas {
                                        property color iconColor: checkHover.hovered ? Theme.accentCyan : Theme.text

                                        anchors.centerIn: parent
                                        width: 18
                                        height: 18
                                        onIconColorChanged: requestPaint()
                                        onPaint: {
                                            const ctx = getContext("2d")
                                            ctx.clearRect(0, 0, width, height)
                                            ctx.strokeStyle = iconColor
                                            ctx.lineWidth = 2
                                            ctx.lineCap = "round"
                                            ctx.lineJoin = "round"
                                            ctx.beginPath()
                                            ctx.moveTo(width * 0.22, height * 0.52)
                                            ctx.lineTo(width * 0.42, height * 0.72)
                                            ctx.lineTo(width * 0.78, height * 0.30)
                                            ctx.stroke()
                                        }
                                    }

                                    HoverHandler {
                                        id: checkHover
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler { onTapped: AppState.dismissNotification(notification.modelData.id) }
                                }
                            }

                            RowLayout {
                                visible: notification.modelData.isRequest
                                Layout.fillWidth: true
                                spacing: Theme.space8

                                ActionButton {
                                    primary: true
                                    text: qsTr("Acceptă")
                                    onClicked: AppState.answerFriendRequest(notification.modelData.id, notification.modelData.actorUid, true)
                                }
                                ActionButton {
                                    text: qsTr("Respinge")
                                    onClicked: AppState.answerFriendRequest(notification.modelData.id, notification.modelData.actorUid, false)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
