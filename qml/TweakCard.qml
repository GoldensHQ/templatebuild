import QtQuick
import QtQuick.Layouts
import "theme.js" as Theme

Rectangle {
    id: root
    property string label: ""
    property string subtitle: ""
    property string kind: "switch"
    property string pathText: ""
    property string risk: "Low"
    property bool selected: false
    property bool defaultOn: false
    signal clicked()

    implicitHeight: 80
    radius: Theme.radius
    color: selected ? "#24262B" : Theme.bgSecondary
    border.width: 1
    border.color: selected ? Theme.accent : Theme.border

    readonly property string glyph: kind === "slider" ? "SL" : kind === "text" ? "TX"
                                  : kind === "choice" ? "CH" : "ON"
    readonly property color riskColor: risk === "High" ? Theme.danger
                                      : risk === "Medium" ? Theme.warning : Theme.success

    Rectangle {
        id: badge
        x: 14
        anchors.verticalCenter: parent.verticalCenter
        width: 38
        height: 38
        radius: 10
        color: Theme.accentSoft
        Text {
            anchors.centerIn: parent
            text: root.glyph
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: 11
            font.weight: 700
        }
    }

    Column {
        anchors.left: badge.right
        anchors.leftMargin: 12
        anchors.right: riskPill.left
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3
        Text {
            width: parent.width
            text: root.label
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: 15
            font.weight: 600
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: root.pathText
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: 12
            elide: Text.ElideMiddle
        }
    }

    Rectangle {
        id: riskPill
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        width: riskLabel.implicitWidth + 18
        height: 22
        radius: 11
        color: Qt.rgba(root.riskColor.r, root.riskColor.g, root.riskColor.b, 0.14)
        Text {
            id: riskLabel
            anchors.centerIn: parent
            text: root.risk
            color: root.riskColor
            font.family: Theme.fontFamily
            font.pixelSize: 11
            font.weight: 600
        }
    }

    Rectangle {
        visible: root.defaultOn
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 14
        anchors.bottomMargin: -1
        width: 3
        height: 14
        radius: 2
        color: Theme.accent
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
