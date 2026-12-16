import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "theme.js" as Theme

// The write list of one tweak: plist key/value pairs, whole files or empty files.
ColumnLayout {
    id: root
    property var writes: []
    property bool offWrites: false
    spacing: 10

    Repeater {
        model: root.writes
        delegate: Rectangle {
            id: card
            property int writeIndex: modelData.index
            property string writeType: modelData.type

            Layout.fillWidth: true
            implicitHeight: body.implicitHeight + 24
            radius: 12
            color: "#232326"
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                id: body
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ComboBoxStyled {
                        Layout.fillWidth: true
                        values: ["plist", "file", "empty"]
                        labels: ["Plist keys", "Whole file", "Empty file"]
                        selectedValue: modelData.type
                        onChosen: function(value) { controller.setWriteField(card.writeIndex, "type", value, root.offWrites) }
                    }

                    AppButton {
                        text: "Remove"
                        role: "ghost"
                        implicitHeight: 32
                        onClicked: controller.removeWrite(card.writeIndex, root.offWrites)
                    }
                }

                LabeledField {
                    Layout.fillWidth: true
                    label: "Device path"
                    value: modelData.path
                    placeholder: "/var/Managed Preferences/mobile/com.apple.springboard.plist"
                    onCommitted: function(value) { controller.setWriteField(card.writeIndex, "path", value, root.offWrites) }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ComboBoxStyled {
                        Layout.preferredWidth: 150
                        values: ["501", "0"]
                        labels: ["mobile (501)", "root (0)"]
                        selectedValue: String(modelData.owner)
                        onChosen: function(value) { controller.setWriteField(card.writeIndex, "owner", value, root.offWrites) }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: modelData.risk + " risk"
                        color: modelData.risk === "High" ? Theme.danger
                             : modelData.risk === "Medium" ? Theme.warning : Theme.success
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        font.weight: 600
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: card.writeType === "file"
                    spacing: 8

                    LabeledField {
                        Layout.fillWidth: true
                        label: "File inside the template"
                        value: modelData.source
                        placeholder: "files/example.plist"
                        onCommitted: function(value) { controller.setWriteField(card.writeIndex, "source", value, root.offWrites) }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        AppButton {
                            text: "Attach a file"
                            onClicked: attachDialog.open()
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.source ? "Packed in the .batter" : "No file attached"
                            color: Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }

                    FileDialog {
                        id: attachDialog
                        title: "Attach a file to the template"
                        nameFilters: ["All files (*)"]
                        onAccepted: controller.attachFile(card.writeIndex, selectedFile, root.offWrites)
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: card.writeType === "empty"
                    text: "Writes an empty file. A .plist path gets an empty plist, not zero bytes."
                    color: Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: card.writeType === "plist"
                    spacing: 8

                    Repeater {
                        model: modelData.values
                        delegate: RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            TextField {
                                id: keyField
                                Layout.preferredWidth: 132
                                text: modelData.key
                                color: Theme.text
                                placeholderText: "Key"
                                placeholderTextColor: Theme.disabled
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                leftPadding: 10
                                rightPadding: 10
                                implicitHeight: 34
                                background: Rectangle {
                                    radius: 8
                                    color: Theme.bgInput
                                    border.width: 1
                                    border.color: keyField.activeFocus ? Theme.accent : Theme.border
                                }
                                onEditingFinished: controller.setWriteValue(
                                    card.writeIndex, index, text, valueField.text, root.offWrites)
                            }

                            TextField {
                                id: valueField
                                Layout.fillWidth: true
                                text: modelData.valueText
                                color: Theme.text
                                placeholderText: "text, 1, true, JSON"
                                placeholderTextColor: Theme.disabled
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                leftPadding: 10
                                rightPadding: 10
                                implicitHeight: 34
                                background: Rectangle {
                                    radius: 8
                                    color: Theme.bgInput
                                    border.width: 1
                                    border.color: valueField.activeFocus ? Theme.accent : Theme.border
                                }
                                onEditingFinished: controller.setWriteValue(
                                    card.writeIndex, index, keyField.text, text, root.offWrites)
                            }

                            AppButton {
                                text: "\u2212"
                                role: "ghost"
                                implicitWidth: 32
                                implicitHeight: 32
                                onClicked: controller.removeWriteValue(
                                    card.writeIndex, index, root.offWrites)
                            }
                        }
                    }

                    AppButton {
                        text: "+ Key"
                        implicitHeight: 32
                        onClicked: controller.addWriteValue(card.writeIndex, root.offWrites)
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        visible: root.writes.length === 0
        Text {
            Layout.fillWidth: true
            text: root.offWrites
                  ? "Nothing is written while the tweak is off."
                  : "Add what this tweak writes on the iPhone."
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        AppButton {
            text: "+ Plist keys"
            implicitHeight: 32
            onClicked: controller.addWrite("plist", root.offWrites)
        }
        AppButton {
            text: "+ File"
            implicitHeight: 32
            onClicked: controller.addWrite("file", root.offWrites)
        }
        AppButton {
            text: "+ Empty"
            implicitHeight: 32
            onClicked: controller.addWrite("empty", root.offWrites)
        }
    }
}
