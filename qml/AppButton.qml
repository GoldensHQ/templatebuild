import QtQuick
import "theme.js" as Theme

// One command-button geometry, like GoldenNugget: radius 14, 15px DemiBold.
Rectangle {
    id: root
    property string text: "Button"
    property string role: "secondary" // primary | secondary | ghost | danger
    signal clicked()

    implicitWidth: Math.max(64, label.implicitWidth + 36)
    implicitHeight: 40
    radius: Theme.radius
    opacity: enabled ? 1 : 0.45
    border.width: role === "secondary" ? 1 : 0
    border.color: Theme.border

    readonly property bool primary: role === "primary"
    readonly property bool dangerRole: role === "danger"
    readonly property bool ghost: role === "ghost"

    color: {
        if (!enabled) return Theme.bgTertiary
        if (primary) return mouse.pressed ? Theme.accentPressed : mouse.containsMouse ? Theme.accentHover : Theme.accent
        if (dangerRole) return mouse.pressed ? "#C2322A" : mouse.containsMouse ? "#FF5A50" : Theme.danger
        if (ghost) return mouse.pressed ? Theme.bgTertiary : mouse.containsMouse ? Theme.bgTertiary : "transparent"
        return mouse.pressed ? Theme.border : mouse.containsMouse ? Theme.bgTertiary : Theme.bgSecondary
    }

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.primary || root.dangerRole ? "#FFFFFF"
             : root.ghost ? (mouse.containsMouse ? Theme.text : Theme.muted) : Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: 15
        font.weight: 600
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
