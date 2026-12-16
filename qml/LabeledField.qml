import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "theme.js" as Theme

ColumnLayout {
    id: root
    property string label: "Label"
    property string value: ""
    property string placeholder: ""
    property bool multiline: false
    property int fieldHeight: 38
    signal committed(string value)

    // The field is not bound to ``value``: typing breaks such a binding, and
    // then a new selection would keep the old text. Refresh both fields
    // whenever the model value changes instead.
    onValueChanged: {
        if (field.text !== root.value) field.text = root.value
        if (area.text !== root.value) area.text = root.value
    }

    spacing: 6

    Text {
        text: root.label
        color: Theme.muted
        font.family: Theme.fontFamily
        font.pixelSize: 12
        font.weight: 500
    }

    TextField {
        id: field
        visible: !root.multiline
        Layout.fillWidth: true
        implicitHeight: root.fieldHeight
        text: root.value
        placeholderText: root.placeholder
        placeholderTextColor: Theme.disabled
        color: Theme.text
        selectionColor: Theme.accent
        selectedTextColor: "#FFFFFF"
        font.family: Theme.fontFamily
        font.pixelSize: 14
        leftPadding: 12
        rightPadding: 12
        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.bgInput
            border.width: 1
            border.color: field.activeFocus ? Theme.accent : Theme.border
        }
        onEditingFinished: root.committed(text)
    }

    TextArea {
        id: area
        visible: root.multiline
        Layout.fillWidth: true
        implicitHeight: 84
        text: root.value
        placeholderText: root.placeholder
        placeholderTextColor: Theme.disabled
        color: Theme.text
        selectionColor: Theme.accent
        selectedTextColor: "#FFFFFF"
        wrapMode: TextArea.Wrap
        font.family: Theme.fontFamily
        font.pixelSize: 14
        leftPadding: 10
        rightPadding: 10
        topPadding: 8
        bottomPadding: 8
        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.bgInput
            border.width: 1
            border.color: area.activeFocus ? Theme.accent : Theme.border
        }
        onActiveFocusChanged: if (!activeFocus) root.committed(text)
    }
}
