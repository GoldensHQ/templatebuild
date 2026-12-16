import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "theme.js" as Theme

RowLayout {
    id: root
    spacing: 24

    NuggetPreview {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 660
        Layout.alignment: Qt.AlignVCenter
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 420
        Layout.minimumWidth: 360
        Layout.maximumWidth: 460
        Layout.alignment: Qt.AlignVCenter
        implicitHeight: checkColumn.implicitHeight + 32
        radius: Theme.radius
        color: Theme.bgSecondary
        border.width: 1
        border.color: Theme.border

        ScrollView {
            anchors.fill: parent
            anchors.margins: 16
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                id: checkColumn
                width: parent.width
                spacing: 10

                Text {
                    text: "Template check"
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: 18
                    font.weight: 700
                }

                Text {
                    Layout.fillWidth: true
                    text: controller.tweakCount + " tweaks"
                          + (controller.filePath ? "  •  " + controller.fileName : "  •  not saved yet")
                    color: Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    elide: Text.ElideMiddle
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: Theme.divider
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        width: errorLabel.implicitWidth + 20
                        height: 26
                        radius: 13
                        color: Qt.rgba(1, 0.27, 0.23, 0.13)
                        Text {
                            id: errorLabel
                            anchors.centerIn: parent
                            text: controller.errorCount + " errors"
                            color: controller.errorCount ? Theme.danger : Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            font.weight: 600
                        }
                    }
                    Rectangle {
                        width: warningLabel.implicitWidth + 20
                        height: 26
                        radius: 13
                        color: Qt.rgba(1, 0.84, 0.04, 0.12)
                        Text {
                            id: warningLabel
                            anchors.centerIn: parent
                            text: controller.warningCount + " warnings"
                            color: controller.warningCount ? Theme.warning : Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            font.weight: 600
                        }
                    }
                    Item { Layout.fillWidth: true }
                    AppButton {
                        text: "Back to editor"
                        implicitHeight: 32
                        onClicked: window.view = "editor"
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: controller.issues.length === 0
                    text: "No problems found. The template is ready to save."
                    color: Theme.success
                    font.family: Theme.fontFamily
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                }

                Repeater {
                    model: controller.issues
                    delegate: IssueRow {
                        Layout.fillWidth: true
                        severity: modelData.severity
                        where: modelData.where
                        message: modelData.text
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: Theme.divider
                }

                Text {
                    text: "GOLDENNUGGET CHECK"
                    color: Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    font.weight: 600
                    font.letterSpacing: 0.5
                }

                Text {
                    Layout.fillWidth: true
                    text: controller.goldenAvailable
                          ? (controller.goldenStatus || "Not run yet. The editor rules already mirror GoldenNugget's loader.")
                          : "GoldenNugget was not found next to this app. The editor rules still mirror its loader."
                    color: controller.goldenOk ? Theme.success : Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                AppButton {
                    text: "Check in GoldenNugget"
                    enabled: controller.goldenAvailable
                    onClicked: controller.verifyWithGoldenNugget()
                }

                Item { Layout.fillHeight: true }
            }
        }
    }
}
