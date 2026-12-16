import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "theme.js" as Theme

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth
    ScrollBar.vertical.policy: ScrollBar.AsNeeded

    ColumnLayout {
        width: root.availableWidth
        spacing: 12

        // ---------------------------------------------------------- identity
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: identity.implicitHeight + 28
            radius: Theme.radius
            color: Theme.bgSecondary
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                id: identity
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true

                    Text {
                        text: "Tweak"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: 16
                        font.weight: 700
                    }

                    Rectangle {
                        width: riskText.implicitWidth + 18
                        height: 22
                        radius: 11
                        color: Qt.rgba(riskColor.r, riskColor.g, riskColor.b, 0.14)
                        readonly property color riskColor: controller.selRisk === "High" ? Theme.danger
                                                       : controller.selRisk === "Medium" ? Theme.warning : Theme.success
                        Text {
                            id: riskText
                            anchors.centerIn: parent
                            text: controller.selRisk + " risk"
                            color: parent.riskColor
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            font.weight: 600
                        }
                    }

                    Item { Layout.fillWidth: true }

                    AppButton {
                        text: "Delete"
                        role: "ghost"
                        implicitHeight: 32
                        onClicked: controller.removeTweak(controller.selectedIndex)
                    }
                }

                LabeledField {
                    Layout.fillWidth: true
                    label: "Switch label"
                    value: controller.selLabel
                    placeholder: "Hide Dock Background"
                    onCommitted: function(value) { controller.setSelectedText("label", value) }
                }

                LabeledField {
                    Layout.fillWidth: true
                    label: "ID (presets remember this)"
                    value: controller.selId
                    placeholder: "hide-dock"
                    onCommitted: function(value) { controller.setSelectedText("id", value) }
                }

                LabeledField {
                    Layout.fillWidth: true
                    label: "Description under the switch"
                    value: controller.selDescription
                    placeholder: "Optional. One or two sentences."
                    multiline: true
                    onCommitted: function(value) { controller.setSelectedText("description", value) }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    LabeledField {
                        Layout.fillWidth: true
                        label: "iOS from"
                        value: controller.selMinVersion
                        placeholder: "26.0"
                        onCommitted: function(value) { controller.setSelectedText("min_version", value) }
                    }
                    LabeledField {
                        Layout.fillWidth: true
                        label: "iOS to"
                        value: controller.selMaxVersion
                        placeholder: "empty = any"
                        onCommitted: function(value) { controller.setSelectedText("max_version", value) }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: "Starts switched on"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: 14
                    }
                    Toggle {
                        checked: controller.selDefault
                        onToggled: controller.setSelectedDefault(checked)
                    }
                }
            }
        }

        // ----------------------------------------------------------- control
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: control.implicitHeight + 28
            radius: Theme.radius
            color: Theme.bgSecondary
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                id: control
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 10

                Text {
                    text: "EXTRA CONTROL"
                    color: Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    font.weight: 600
                    font.letterSpacing: 0.5
                }

                ComboBoxStyled {
                    Layout.fillWidth: true
                    values: ["switch", "slider", "text", "choice"]
                    labels: ["Switch only", "Slider", "Text box", "Choice list"]
                    selectedValue: controller.selControlType
                    onChosen: function(value) { controller.setControlType(value) }
                }

                // Slider settings
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: controller.selControlType === "slider"
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        LabeledField {
                            Layout.fillWidth: true
                            label: "Minimum"
                            value: controller.selCtrlMin
                            onCommitted: function(value) { controller.setControlNumber("min", value) }
                        }
                        LabeledField {
                            Layout.fillWidth: true
                            label: "Maximum"
                            value: controller.selCtrlMax
                            onCommitted: function(value) { controller.setControlNumber("max", value) }
                        }
                        LabeledField {
                            Layout.fillWidth: true
                            label: "Step"
                            value: controller.selCtrlStep
                            onCommitted: function(value) { controller.setControlNumber("step", value) }
                        }
                    }
                    LabeledField {
                        Layout.fillWidth: true
                        label: "Default value"
                        value: controller.selCtrlDefault
                        onCommitted: function(value) { controller.setControlDefault(value) }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Use $value as a value in a plist write to insert the slider or text value."
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }
                }

                // Text box settings
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: controller.selControlType === "text"
                    spacing: 8

                    LabeledField {
                        Layout.fillWidth: true
                        label: "Maximum length"
                        value: controller.selCtrlMaxLength
                        onCommitted: function(value) { controller.setMaxLength(value) }
                    }
                    LabeledField {
                        Layout.fillWidth: true
                        label: "Default text"
                        value: controller.selCtrlDefault
                        onCommitted: function(value) { controller.setControlDefault(value) }
                    }
                }

                // Choice settings
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: controller.selControlType === "choice"
                    spacing: 8

                    LabeledField {
                        Layout.fillWidth: true
                        label: "Choices: one per line, Label = value"
                        value: controller.selChoices
                        placeholder: "Small = 1\nBig = 2"
                        multiline: true
                        onCommitted: function(value) { controller.setChoices(value) }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: controller.selControlType === "switch"
                    text: "A plain switch. No extra input is shown in GoldenNugget."
                    color: Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }
            }
        }

        // ------------------------------------------------------------ writes
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: onWrites.implicitHeight + 28
            radius: Theme.radius
            color: Theme.bgSecondary
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                id: onWrites
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "WHILE SWITCHED ON"
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        font.weight: 600
                        font.letterSpacing: 0.5
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: controller.selectedWriteCount + " write"
                              + (controller.selectedWriteCount === 1 ? "" : "s")
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                    }
                }

                WriteEditor {
                    Layout.fillWidth: true
                    writes: controller.selectedWrites
                    offWrites: false
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: offWrites.implicitHeight + 28
            radius: Theme.radius
            color: Theme.bgSecondary
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                id: offWrites
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "WHILE SWITCHED OFF"
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        font.weight: 600
                        font.letterSpacing: 0.5
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: controller.selWritesOffCount + " write"
                              + (controller.selWritesOffCount === 1 ? "" : "s")
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                    }
                }

                WriteEditor {
                    Layout.fillWidth: true
                    writes: controller.selectedWritesOff
                    offWrites: true
                }
            }
        }

        Item { Layout.preferredHeight: 12 }
    }
}
