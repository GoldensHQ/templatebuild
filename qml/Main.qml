import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "theme.js" as Theme

ApplicationWindow {
    id: window
    visible: true
    width: 1320
    height: 860
    minimumWidth: 1080
    minimumHeight: 680
    color: Theme.bg
    title: "TemplateBuild"

    property string view: "editor"
    property int pendingAction: 0 // 1 new, 2 open, 3 close
    property bool allowClose: false

    function askNew() {
        if (controller.dirty) { window.pendingAction = 1; confirmDialog.open() }
        else controller.newTemplate()
    }

    function askOpen() {
        if (controller.dirty) { window.pendingAction = 2; confirmDialog.open() }
        else openDialog.open()
    }

    function saveNow() {
        if (controller.filePath.length > 0) controller.saveUrl(controller.filePath)
        else saveDialog.open()
    }

    onClosing: function(close) {
        if (controller.dirty && !window.allowClose) {
            close.accepted = false
            window.pendingAction = 3
            confirmDialog.open()
        }
    }

    // ------------------------------------------------------------------ header
    header: Rectangle {
        height: 64
        color: Theme.bg

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Theme.divider
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            spacing: 12

            Image {
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                source: "../assets/icon.svg"
                sourceSize: Qt.size(76, 76)
                fillMode: Image.PreserveAspectFit
                smooth: true
            }

            ColumnLayout {
                spacing: 0
                Text {
                    text: "TemplateBuild"
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: 16
                    font.weight: 700
                }
                Text {
                    text: controller.fileName + (controller.dirty ? "  •  edited" : "")
                    color: Theme.muted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                Layout.preferredWidth: 184
                Layout.preferredHeight: 38
                radius: 10
                color: Theme.bgSecondary
                border.width: 1
                border.color: Theme.border

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 8
                        color: window.view === "editor" ? Theme.bgTertiary : "transparent"
                        Text {
                            anchors.centerIn: parent
                            text: "Editor"
                            color: window.view === "editor" ? Theme.text : Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                            font.weight: 600
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: window.view = "editor"
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 8
                        color: window.view === "preview" ? Theme.bgTertiary : "transparent"
                        Text {
                            anchors.centerIn: parent
                            text: "Preview"
                            color: window.view === "preview" ? Theme.text : Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                            font.weight: 600
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: window.view = "preview"
                        }
                    }
                }
            }

            AppButton {
                text: "New"
                role: "ghost"
                onClicked: window.askNew()
            }
            AppButton {
                text: "Open"
                onClicked: window.askOpen()
            }
            AppButton {
                text: "Save"
                role: "primary"
                onClicked: window.saveNow()
            }
        }
    }

    // -------------------------------------------------------------------- body
    Loader {
        anchors.fill: parent
        sourceComponent: window.view === "preview" ? previewComponent : editorComponent
    }

    Component {
        id: editorComponent

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // ---------------------------------------------------- left column
            Rectangle {
                Layout.preferredWidth: 300
                Layout.fillHeight: true
                color: Theme.bg

                Rectangle {
                    anchors.right: parent.right
                    width: 1
                    height: parent.height
                    color: Theme.divider
                }

                ScrollView {
                    anchors.fill: parent
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded

                    ColumnLayout {
                        width: parent.width
                        anchors.margins: 16
                        spacing: 14

                        Item { Layout.preferredHeight: 2 }

                        // Template header card
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.leftMargin: 16
                            Layout.rightMargin: 16
                            implicitHeight: templateColumn.implicitHeight + 28
                            radius: Theme.radius
                            color: Theme.bgSecondary
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                id: templateColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 14
                                spacing: 12

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "Template"
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 16
                                        font.weight: 700
                                    }
                                    Item { Layout.fillWidth: true }
                                    Rectangle {
                                        width: formatText.implicitWidth + 16
                                        height: 22
                                        radius: 11
                                        color: Theme.accentSoft
                                        Text {
                                            id: formatText
                                            anchors.centerIn: parent
                                            text: "format " + controller.formatVersion
                                            color: Theme.accent
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 11
                                            font.weight: 600
                                        }
                                    }
                                }

                                LabeledField {
                                    Layout.fillWidth: true
                                    label: "Title"
                                    value: controller.title
                                    placeholder: "My Tweaks"
                                    onCommitted: function(value) { controller.setMeta("title", value) }
                                }

                                LabeledField {
                                    Layout.fillWidth: true
                                    label: "Author"
                                    value: controller.author
                                    placeholder: "Your name"
                                    onCommitted: function(value) { controller.setMeta("author", value) }
                                }

                                LabeledField {
                                    Layout.fillWidth: true
                                    label: "Description"
                                    value: controller.description
                                    placeholder: "What this template changes"
                                    multiline: true
                                    onCommitted: function(value) { controller.setMeta("description", value) }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    AppButton {
                                        Layout.fillWidth: true
                                        text: "Save as..."
                                        onClicked: saveDialog.open()
                                    }
                                    AppButton {
                                        Layout.fillWidth: true
                                        text: "Check"
                                        role: "primary"
                                        onClicked: controller.validateNow()
                                    }
                                }
                            }
                        }

                        // Add tweak
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.leftMargin: 16
                            Layout.rightMargin: 16
                            implicitHeight: addColumn.implicitHeight + 28
                            radius: Theme.radius
                            color: Theme.bgSecondary
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                id: addColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 14
                                spacing: 10

                                Text {
                                    text: "ADD TWEAK"
                                    color: Theme.muted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    font.weight: 600
                                    font.letterSpacing: 0.5
                                }

                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    columnSpacing: 8
                                    rowSpacing: 8

                                    AppButton {
                                        Layout.fillWidth: true
                                        implicitHeight: 38
                                        text: "Switch"
                                        onClicked: controller.addTweak("switch")
                                    }
                                    AppButton {
                                        Layout.fillWidth: true
                                        implicitHeight: 38
                                        text: "Slider"
                                        onClicked: controller.addTweak("slider")
                                    }
                                    AppButton {
                                        Layout.fillWidth: true
                                        implicitHeight: 38
                                        text: "Text box"
                                        onClicked: controller.addTweak("text")
                                    }
                                    AppButton {
                                        Layout.fillWidth: true
                                        implicitHeight: 38
                                        text: "Choice list"
                                        onClicked: controller.addTweak("choice")
                                    }
                                }
                            }
                        }

                        // Rules note
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.leftMargin: 16
                            Layout.rightMargin: 16
                            implicitHeight: noteColumn.implicitHeight + 24
                            radius: Theme.radius
                            color: Theme.bgSecondary
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                id: noteColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 12
                                spacing: 5
                                Text {
                                    Layout.fillWidth: true
                                    text: "GoldenNugget rules"
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: 600
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Writes must sit inside a backup domain. Managed Preferences keys are low risk; whole files and system folders are higher."
                                    color: Theme.muted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    wrapMode: Text.Wrap
                                }
                            }
                        }

                        Item { Layout.preferredHeight: 4 }
                    }
                }
            }

            // -------------------------------------------------- tweak column
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: Theme.bg

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: "Tweaks"
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: 22
                            font.weight: 700
                        }

                        Rectangle {
                            width: countText.implicitWidth + 18
                            height: 24
                            radius: 12
                            color: Theme.bgTertiary
                            Text {
                                id: countText
                                anchors.centerIn: parent
                                text: controller.tweakCount
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                                font.weight: 600
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: "Select a tweak to edit it"
                            color: Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: availableWidth
                        ScrollBar.vertical.policy: ScrollBar.AsNeeded

                        ColumnLayout {
                            width: parent.width
                            spacing: 10

                            Repeater {
                                model: controller.tweakModel
                                delegate: TweakCard {
                                    Layout.fillWidth: true
                                    label: model.label
                                    pathText: model.pathSummary
                                    kind: model.kind
                                    risk: model.risk
                                    defaultOn: model.defaultOn
                                    selected: controller.selectedIndex === index
                                    onClicked: controller.selectTweak(index)
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                visible: controller.tweakCount === 0
                                implicitHeight: emptyColumn.implicitHeight + 48
                                radius: Theme.radius
                                color: Theme.bgSecondary
                                border.width: 1
                                border.color: Theme.border

                                ColumnLayout {
                                    id: emptyColumn
                                    anchors.centerIn: parent
                                    width: parent.width - 60
                                    spacing: 10

                                    Image {
                                        Layout.alignment: Qt.AlignHCenter
                                        width: 48
                                        height: 48
                                        source: "../assets/icon.svg"
                                        sourceSize: Qt.size(96, 96)
                                        fillMode: Image.PreserveAspectFit
                                        smooth: true
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Start with one switch"
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 17
                                        font.weight: 600
                                        horizontalAlignment: Text.AlignHCenter
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Choose a switch, slider, text box or choice list on the left. Then point its write at a plist key on the iPhone."
                                        color: Theme.muted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        wrapMode: Text.Wrap
                                        horizontalAlignment: Text.AlignHCenter
                                    }
                                    AppButton {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "Add a switch"
                                        role: "primary"
                                        onClicked: controller.addTweak("switch")
                                    }
                                }
                            }

                            Item { Layout.preferredHeight: 8 }
                        }
                    }
                }
            }

            // --------------------------------------------------- inspector
            Rectangle {
                Layout.preferredWidth: 420
                Layout.fillHeight: true
                color: Theme.bg

                Rectangle {
                    anchors.left: parent.left
                    width: 1
                    height: parent.height
                    color: Theme.divider
                }

                Loader {
                    anchors.fill: parent
                    anchors.margins: 16
                    sourceComponent: controller.hasSelection ? inspectorComponent : placeholderComponent
                }
            }
        }
    }

    Component {
        id: inspectorComponent
        Inspector { anchors.fill: parent }
    }

    Component {
        id: placeholderComponent

        Item {
            Rectangle {
                width: Math.min(parent.width, 320)
                implicitHeight: placeholderColumn.implicitHeight + 36
                anchors.centerIn: parent
                radius: Theme.radius
                color: Theme.bgSecondary
                border.width: 1
                border.color: Theme.border

                ColumnLayout {
                    id: placeholderColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 18
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: "Nothing selected"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: 16
                        font.weight: 600
                        horizontalAlignment: Text.AlignHCenter
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Pick a tweak on the left, or add one. Its label, control and writes show here."
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignHCenter
                    }
                    AppButton {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Add a switch"
                        role: "primary"
                        onClicked: controller.addTweak("switch")
                    }
                }
            }
        }
    }

    Component {
        id: previewComponent
        PreviewPage { anchors.fill: parent; anchors.margins: 24 }
    }

    // ------------------------------------------------------------------ footer
    footer: Rectangle {
        height: 46
        color: Theme.bg

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: Theme.divider
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            spacing: 10

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: controller.errorCount > 0 ? Theme.danger
                     : controller.warningCount > 0 ? Theme.warning : Theme.success
            }

            Text {
                Layout.fillWidth: true
                text: controller.status
                color: Theme.muted
                font.family: Theme.fontFamily
                font.pixelSize: 12
                elide: Text.ElideRight
            }

            Text {
                text: controller.errorCount + " errors"
                color: controller.errorCount > 0 ? Theme.danger : Theme.disabled
                font.family: Theme.fontFamily
                font.pixelSize: 12
                font.weight: 600
            }

            Text {
                text: controller.warningCount + " warnings"
                color: controller.warningCount > 0 ? Theme.warning : Theme.disabled
                font.family: Theme.fontFamily
                font.pixelSize: 12
                font.weight: 600
            }

            Text {
                visible: controller.goldenStatus.length > 0
                text: controller.goldenOk ? "GoldenNugget check passed" : "GoldenNugget check failed"
                color: controller.goldenOk ? Theme.success : Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: 12
                font.weight: 600
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.New]
        onActivated: window.askNew()
    }
    Shortcut {
        sequences: [StandardKey.Open]
        onActivated: window.askOpen()
    }
    Shortcut {
        sequences: [StandardKey.Save]
        onActivated: window.saveNow()
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        onActivated: saveDialog.open()
    }

    FileDialog {
        id: openDialog
        title: "Open a GoldenNugget template"
        nameFilters: ["Batter templates (*.batter)", "All files (*)"]
        onAccepted: controller.openUrl(selectedFile)
    }

    FileDialog {
        id: saveDialog
        title: "Save the template"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "batter"
        nameFilters: ["Batter templates (*.batter)"]
        onAccepted: controller.saveUrl(selectedFile)
    }

    Dialog {
        id: confirmDialog
        modal: true
        width: 420
        padding: 20
        closePolicy: Popup.CloseOnEscape
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2

        background: Rectangle {
            color: Theme.bgElevated
            radius: Theme.radius
            border.width: 1
            border.color: Theme.border
        }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                Layout.fillWidth: true
                text: "Unsaved changes"
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: 18
                font.weight: 700
            }

            Text {
                Layout.fillWidth: true
                text: window.pendingAction === 3
                      ? "Close TemplateBuild and lose the edits to this template?"
                      : "Discard the edits to this template and continue?"
                color: Theme.muted
                font.family: Theme.fontFamily
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                AppButton {
                    text: "Cancel"
                    onClicked: confirmDialog.close()
                }
                AppButton {
                    text: "Discard"
                    role: "danger"
                    onClicked: {
                        confirmDialog.close()
                        if (window.pendingAction === 1) controller.newTemplate()
                        else if (window.pendingAction === 2) openDialog.open()
                        else if (window.pendingAction === 3) {
                            window.allowClose = true
                            window.close()
                        }
                    }
                }
            }
        }
    }
}
