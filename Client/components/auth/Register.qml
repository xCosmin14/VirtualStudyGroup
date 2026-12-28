import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import Client

Item {
    id: root

    readonly property bool isMobile: root.width < 960
    readonly property string errorMessage: RegisterForm.errorMessage

    signal registerSubmitted(string fullName, string username, string password, string confirmPassword)

    Component.onCompleted: nameField.forceActiveFocus()

    Connections {
        target: RegisterForm
        function onRegisterSuccess() {
            PageMgr.setCurrentPath("/login")
        }
    }


    function submitForm() {
        RegisterForm.name = nameField.text
        RegisterForm.username = usernameField.text
        RegisterForm.password = passwordField.text
        RegisterForm.confirmPassword = confirmPasswordField.text
        RegisterForm.register_request()

        root.registerSubmitted(
            nameField.text,
            usernameField.text,
            passwordField.text,
            confirmPasswordField.text
        )
    }

    component FloatingOutlinedField: FocusScope {
        id: field

        property string label: ""
        property string placeholderText: ""
        property alias text: input.text
        property alias validator: input.validator
        property bool isPassword: false
        property bool showPassword: false
        property bool darkMode: false

        signal submitted()

        readonly property color focusColor: darkMode ? Theme.accentBlue : Theme.accentCyan

        activeFocusOnTab: true
        Layout.fillWidth: true
        implicitHeight: 76

        Rectangle {
            id: box
            anchors.left: parent.left
            anchors.right: parent.right
            y: 8
            height: 60
            radius: Theme.space12
            color: "transparent"
            border.width: input.activeFocus ? 2 : 1
            border.color: input.activeFocus
                          ? field.focusColor
                          : (field.darkMode ? Theme.bg : Theme.borderSubtle)

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: input.forceActiveFocus()
            }

            TextInput {
                id: input
                focus: true
                anchors.left: parent.left
                anchors.right: field.isPassword ? eyeBtn.left : parent.right
                anchors.leftMargin: Theme.space16
                anchors.rightMargin: field.isPassword ? Theme.space8 : Theme.space16
                anchors.verticalCenter: parent.verticalCenter

                font.family: Theme.fontFamily
                font.pixelSize: Theme.fsH6
                font.weight: Font.Normal
                color: field.darkMode ? Theme.bg : Theme.text
                selectionColor: field.focusColor
                clip: true

                echoMode: (field.isPassword && !field.showPassword)
                          ? TextInput.Password
                          : TextInput.Normal

                Keys.onReturnPressed: field.submitted()
                Keys.onEnterPressed: field.submitted()

                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    text: field.placeholderText
                    font: input.font
                    color: field.darkMode ? Theme.bg : Theme.text
                    opacity: field.darkMode ? 0.85 : 0.55
                    visible: input.text.length === 0
                }
            }

            Item {
                id: eyeBtn
                visible: field.isPassword
                width: 24
                height: 24
                anchors.right: parent.right
                anchors.rightMargin: Theme.space16
                anchors.verticalCenter: parent.verticalCenter

                Canvas {
                    id: eyeCanvas
                    anchors.fill: parent
                    property color strokeColor: field.showPassword
                                               ? field.focusColor
                                               : (field.darkMode ? Theme.bg : Theme.borderSubtle)
                    property bool hidden: !field.showPassword

                    onStrokeColorChanged: requestPaint()
                    onHiddenChanged: requestPaint()

                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        ctx.strokeStyle = strokeColor
                        ctx.lineWidth = 1.8
                        ctx.lineCap = "round"
                        ctx.lineJoin = "round"

                        ctx.beginPath()
                        ctx.moveTo(2, 12)
                        ctx.quadraticCurveTo(12, 4, 22, 12)
                        ctx.quadraticCurveTo(12, 20, 2, 12)
                        ctx.stroke()

                        ctx.beginPath()
                        ctx.arc(12, 12, 3, 0, Math.PI * 2)
                        ctx.stroke()

                        if (hidden) {
                            ctx.beginPath()
                            ctx.moveTo(4, 20)
                            ctx.lineTo(20, 4)
                            ctx.stroke()
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -6
                    cursorShape: Qt.PointingHandCursor
                    onClicked: field.showPassword = !field.showPassword
                }
            }
        }

        Rectangle {
            x: Theme.space16
            y: -2
            height: 22
            width: labelText.implicitWidth + Theme.space4 * 2
            color: Theme.bg
            radius: 2

            Text {
                id: labelText
                anchors.centerIn: parent
                text: field.label
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fsBase
                font.weight: Font.Normal
                color: input.activeFocus ? Theme.accentCyan : Theme.text
                opacity: (input.activeFocus || field.darkMode) ? 1.0 : 0.75
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Item {
            id: formSection
            Layout.fillHeight: true
            Layout.fillWidth: root.isMobile
            Layout.preferredWidth: root.isMobile ? root.width : Math.min(800, root.width * 0.42)

            Rectangle {
                anchors.fill: parent
                color: Theme.bg

                Image {
                    anchors.fill: parent
                    visible: root.isMobile
                    source: "../../assets/images/FormLeftImg.png"
                    fillMode: Image.PreserveAspectCrop

                    Rectangle {
                        anchors.fill: parent
                        visible: parent.status !== Image.Ready
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "#02124d" }
                            GradientStop { position: 0.5; color: "#053fff" }
                            GradientStop { position: 1.0; color: "#010b30" }
                        }
                    }
                }
            }

            Flickable {
                anchors.fill: parent
                contentWidth: width
                contentHeight: Math.max(height, formColumn.implicitHeight + Theme.space32 * 2)
                clip: true

                ColumnLayout {
                    id: formColumn
                    anchors.centerIn: parent
                    width: root.isMobile
                           ? Math.min(parent.width - Theme.space32 * 2, 420)
                           : Math.min(parent.width - Theme.space32 * 2, 560)
                    spacing: Theme.space32

                    Image {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: root.isMobile ? 170 : 200
                        Layout.preferredHeight: root.isMobile ? 170 : 200
                        source: "../../assets/images/FormLeftImg.png"
                        fillMode: Image.PreserveAspectFit
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Crează un cont")
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: root.isMobile
                                        ? Math.min(Theme.fsH1, Math.max(32, formColumn.width * 0.1))
                                        : Theme.fsH1
                        color: root.isMobile ? Theme.bg : Theme.text
                        elide: Text.ElideRight
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space16

                        FloatingOutlinedField {
                            id: nameField
                            label: qsTr("Nume")
                            placeholderText: qsTr("Vasile Popescu")
                            darkMode: root.isMobile
                            onTextChanged: RegisterForm.name = text
                            onSubmitted: root.submitForm()
                            validator: RegularExpressionValidator { regularExpression: /[\p{L} ]*/ }
                        }

                        FloatingOutlinedField {
                            id: usernameField
                            label: qsTr("Nume de utilizator")
                            placeholderText: qsTr("VaseaCuriosul67")
                            darkMode: root.isMobile
                            onTextChanged: RegisterForm.username = text
                            onSubmitted: root.submitForm()
                            validator: RegularExpressionValidator { regularExpression: /[a-zA-Z0-9]*/ }
                        }

                        FloatingOutlinedField {
                            id: passwordField
                            label: qsTr("Parolă")
                            placeholderText: "********"
                            isPassword: true
                            darkMode: root.isMobile
                            onTextChanged: RegisterForm.password = text
                            onSubmitted: root.submitForm()
                            validator: RegularExpressionValidator { regularExpression: /[a-zA-Z0-9!@#$%^&*|]*/ }
                        }

                        FloatingOutlinedField {
                            id: confirmPasswordField
                            label: qsTr("Confirmare parolă")
                            placeholderText: "********"
                            isPassword: true
                            darkMode: root.isMobile
                            onTextChanged: RegisterForm.confirmPassword = text
                            onSubmitted: root.submitForm()
                            validator: RegularExpressionValidator { regularExpression: /[a-zA-Z0-9!@#$%^&*|]*/ }
                        }

                        Text {
                            id: loginLink
                            visible: true
                            activeFocusOnTab: true
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            horizontalAlignment: Text.AlignRight
                            verticalAlignment: Text.AlignVCenter
                            text: qsTr("Intră în cont")
                            font.family: Theme.fontFamily
                            font.weight: Font.Light
                            font.pixelSize: Theme.fsBase
                            font.underline: loginMouse.containsMouse || activeFocus
                            color: (loginMouse.containsMouse || activeFocus) ? Theme.accentCyan : Theme.text

                            Keys.onReturnPressed: PageMgr.setCurrentPath("/login")
                            Keys.onEnterPressed: PageMgr.setCurrentPath("/login")
                            Keys.onSpacePressed: PageMgr.setCurrentPath("/login")

                            MouseArea {
                                id: loginMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: PageMgr.setCurrentPath("/login")
                            }
                        }
                    }

                    Rectangle {
                        id: submitBtn
                        activeFocusOnTab: true
                        Layout.alignment: Qt.AlignHCenter
                        implicitWidth: submitLabel.implicitWidth + Theme.space32 * 2
                        implicitHeight: submitLabel.implicitHeight + Theme.space16 * 2
                        radius: Theme.space32
                        border.width: activeFocus ? 2 : 0
                        border.color: Theme.darkMode ? Theme.lightBg : Theme.text
                        color: submitMouse.pressed
                               ? Qt.darker(Theme.accentCyan, 1.12)
                               : (submitMouse.containsMouse ? Qt.lighter(Theme.accentCyan, 1.06) : Theme.accentCyan)

                        Keys.onReturnPressed: root.submitForm()
                        Keys.onEnterPressed: root.submitForm()
                        Keys.onSpacePressed: root.submitForm()

                        Text {
                            id: submitLabel
                            anchors.centerIn: parent
                            text: qsTr("Crează contul")
                            font.family: Theme.fontFamily
                            font.weight: Font.Bold
                            font.pixelSize: Theme.fsH5
                            color: Theme.lightBg
                        }

                        MouseArea {
                            id: submitMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.submitForm()
                        }
                    }

                    Text {
                        id: errorMessageDisplay
                        visible: text.length > 0
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignHCenter
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: root.errorMessage
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Theme.fsBase
                        color: Theme.semanticRed
                    }
                }
            }
        }

        Item {
            id: decorationSection
            visible: !root.isMobile
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Image {
                anchors.fill: parent
                source: "../../assets/images/FormBackground.jpg"
                fillMode: Image.PreserveAspectCrop

                Rectangle {
                    anchors.fill: parent
                    visible: parent.status !== Image.Ready
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#02124d" }
                        GradientStop { position: 0.5; color: "#053fff" }
                        GradientStop { position: 1.0; color: "#010b30" }
                    }
                }
            }

            Item {
                id: heroCanvas
                width: 1120
                height: 1080
                anchors.centerIn: parent
                scale: Math.min(parent.width / width, parent.height / height)

                Text {
                    x: 100
                    y: 100
                    width: 520
                    text: qsTr("Învață mai ușor,\nîmpreună.")
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fsH1
                    lineHeight: 1.15
                    color: Theme.lightBg
                }

                Image {
                    x: 582
                    y: 130
                    width: 400
                    height: 400
                    source: "../../assets/images/LearningTogether.png"
                    fillMode: Image.PreserveAspectFit
                }

                Rectangle {
                    x: 448; y: 566
                    width: 276; height: 162
                    radius: Theme.space16
                    color: Qt.rgba(Theme.bg.r, Theme.bg.g, Theme.bg.b, 0.85)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.space32
                        spacing: Theme.space8

                        Text {
                            text: qsTr("Timp de concentrare")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fsSmall
                            color: Theme.text
                        }
                        Text {
                            text: "24:38"
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fsH3
                            color: Theme.accentCyan
                        }
                        Text {
                            text: qsTr("Rămase din 25 de minute")
                            font.family: Theme.fontFamily
                            font.weight: Font.Normal
                            font.pixelSize: Theme.fsSmall
                            color: Theme.text
                        }
                    }
                }

                Rectangle {
                    x: 100
                    y: 666
                    width: 430
                    height: 204
                    radius: Theme.space16
                    color: Qt.rgba(Theme.bg.r, Theme.bg.g, Theme.bg.b, 0.95)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.space32
                        spacing: Theme.space16

                        Text {
                            text: qsTr("Clasa 10B")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fsH6
                            color: Theme.text
                        }

                        RowLayout {
                            spacing: Theme.space8

                            Repeater {
                                model: [
                                    "../../assets/images/Hamster1.jpg",
                                    "../../assets/images/Hamster2.jpg",
                                    "../../assets/images/Hamster3.jpg"
                                ]
                                delegate: Item {
                                    width: 48
                                    height: 48

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 24
                                        color: Theme.accentCyan
                                        visible: avatarImg.status !== Image.Ready
                                    }

                                    Image {
                                        id: avatarImg
                                        anchors.fill: parent
                                        source: modelData
                                        fillMode: Image.PreserveAspectCrop
                                        visible: false
                                    }

                                    Rectangle {
                                        id: avatarMask
                                        anchors.fill: parent
                                        radius: 24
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
                                }
                            }

                            Text {
                                text: "+2"
                                font.family: Theme.fontFamily
                                font.weight: Font.DemiBold
                                font.pixelSize: Theme.fsBase
                                color: Theme.text
                            }
                        }

                        Text {
                            text: qsTr("5 colegi învață împreună")
                            font.family: Theme.fontFamily
                            font.weight: Font.Normal
                            font.pixelSize: Theme.fsBase
                            color: Theme.text
                        }
                    }
                }

                Rectangle {
                    x: 486
                    y: 826
                    width: 520
                    height: 196
                    radius: Theme.space16
                    color: Qt.rgba(Theme.bg.r, Theme.bg.g, Theme.bg.b, 0.85)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.space32
                        spacing: Theme.space12

                        Text {
                            text: qsTr("Notițe comune")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fsH6
                            color: Theme.text
                        }
                        Text {
                            text: qsTr("Biologie · Sistemul nervos")
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Theme.fsBase
                            color: Theme.accentCyan
                        }
                        Text {
                            text: qsTr("• Structura și rolul neuronului\n• Transmiterea impulsului nervos")
                            font.family: Theme.fontFamily
                            font.weight: Font.Normal
                            font.pixelSize: Theme.fsBase
                            color: Theme.text
                        }
                    }
                }
            }
        }
    }
}