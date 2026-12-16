import QtQuick
import QtQuick.Layouts
import "theme.js" as Theme

RowLayout {
    id: root
    property string severity: "error"
    property string where: ""
    property string message: ""

    spacing: 10

    Rectangle {
        width: 7
        height: 7
        radius: 4
        color: root.severity === "error" ? Theme.danger : Theme.warning
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 6
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        Text {
            Layout.fillWidth: true
            text: root.where
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: 11
            font.weight: 600
            elide: Text.ElideRight
        }
        Text {
            Layout.fillWidth: true
            text: root.message
            color: root.severity === "error" ? "#FFB4AE" : "#FFE58A"
            font.family: Theme.fontFamily
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }
}
