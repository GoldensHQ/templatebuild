import QtQuick
import QtQuick.Controls
import "theme.js" as Theme

ComboBox {
    id: root
    property var values: []
    property var labels: []
    property string selectedValue: ""
    signal chosen(string value)

    implicitHeight: 38
    implicitWidth: 160
    model: labels.length ? labels : values
    currentIndex: Math.max(0, values.indexOf(selectedValue))
    font.family: Theme.fontFamily
    font.pixelSize: 14

    onSelectedValueChanged: currentIndex = Math.max(0, values.indexOf(selectedValue))
    Component.onCompleted: currentIndex = Math.max(0, values.indexOf(selectedValue))
    onActivated: root.chosen(root.values[currentIndex])

    contentItem: Text {
        leftPadding: 12
        rightPadding: 26
        text: root.displayText
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: 14
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: root.width - width - 12
        anchors.verticalCenter: parent.verticalCenter
        text: "\u2304"
        color: Theme.muted
        font.pixelSize: 14
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: Theme.bgInput
        border.width: 1
        border.color: root.activeFocus ? Theme.accent : Theme.border
    }

    popup: Popup {
        y: root.height + 4
        width: root.width
        implicitHeight: contentItem.implicitHeight + 8
        padding: 4
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.bgSecondary
            border.width: 1
            border.color: Theme.border
        }
    }

    delegate: ItemDelegate {
        width: root.width - 8
        height: 34
        contentItem: Text {
            text: modelData
            color: highlighted ? "#FFFFFF" : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: 14
            verticalAlignment: Text.AlignVCenter
            leftPadding: 8
        }
        background: Rectangle {
            radius: 7
            color: highlighted ? Theme.accent : "transparent"
        }
        highlighted: root.highlightedIndex === index
    }
}
