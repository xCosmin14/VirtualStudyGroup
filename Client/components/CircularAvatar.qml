import QtQuick
import QtQuick.Effects
import Client

// Avatar circular reutilizabil cu contur cyan
Item {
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
