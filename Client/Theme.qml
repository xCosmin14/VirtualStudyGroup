pragma Singleton
import QtQuick

QtObject {
    property bool darkMode: false

    readonly property color lightBg: "#e6ebff"
    readonly property color darkBg: "#00061a"

    readonly property color bg: darkMode ? darkBg : lightBg
    readonly property color text: darkMode ? lightBg : darkBg
    readonly property color accentCyan: "#05bdff"; readonly property color accentBlue: "#053fff"
    readonly property color semanticRed: "#ff053f";
    readonly property color borderSubtle: darkMode ? "#8a92b2" : "#3a3f53"
    readonly property color white: "#ffffff"

    readonly property color focusColor: darkMode ? accentBlue : accentCyan

    readonly property int space4: 4
    readonly property int space8: 8
    readonly property int space12: 12
    readonly property int space16: 16
    readonly property int space24: 24
    readonly property int space32: 32

    readonly property string fontFamily: "Inter"
    readonly property real fsMin: 12.5
    readonly property real fsSmall: 15
    readonly property real fsBase: 18
    readonly property real fsH6: 21.6
    readonly property real fsH5: 26
    readonly property real fsH4: 31
    readonly property real fsH3: 37.3
    readonly property real fsH1: 53.75
}