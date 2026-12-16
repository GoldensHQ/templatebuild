import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "theme.js" as Theme

// The template drawn the way GoldenNugget's Tweaks page shows it: the same
// card list, section header, search and All/Enabled/Disabled filters.
Item {
    id: root
    implicitWidth: 660
    implicitHeight: 720

    property var allRows: controller.tweakModel.snapshot()
    property var visibleRows: []
    property string filterMode: "all"
    property string query: ""

    function refresh() {
        const term = query.trim().toLowerCase()
        const words = term.length ? term.split(/\s+/) : []
        const rows = []
        for (let i = 0; i < allRows.length; ++i) {
            const row = allRows[i]
            if (filterMode === "enabled" && !row.defaultOn)
                continue
            if (filterMode === "disabled" && row.defaultOn)
                continue
            if (words.length) {
                const haystack = (row.label + " " + (row.description || "") + " " + row.id)
                                 .toLowerCase()
                let match = true
                for (let word = 0; word < words.length; ++word) {
                    if (haystack.indexOf(words[word]) < 0) {
                        match = false
                        break
                    }
                }
                if (!match)
                    continue
            }
            rows.push(row)
        }
        visibleRows = rows
    }

    onAllRowsChanged: refresh()
    onFilterModeChanged: refresh()
    onQueryChanged: refresh()
    Component.onCompleted: refresh()

    Connections {
        target: controller.tweakModel
        function onModelReset() {
            root.allRows = controller.tweakModel.snapshot()
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius
        color: Theme.bg
        border.width: 1
        border.color: Theme.divider
        clip: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // ------------------------------------------------------ app header
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.topMargin: 16
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 42
                    Layout.alignment: Qt.AlignTop
                    radius: 21
                    color: Theme.bgSecondary
                    border.width: 1
                    border.color: Theme.border

                    Text {
                        anchors.centerIn: parent
                        text: "\u2039"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: 28
                        font.weight: 500
                        anchors.verticalCenterOffset: 2
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    Layout.alignment: Qt.AlignTop
                    radius: 9
                    color: "#0B0B0C"
                    border.width: 1
                    border.color: Theme.border

                    Column {
                        anchors.centerIn: parent
                        spacing: 4

                        Rectangle {
                            width: 18
                            height: 9
                            radius: 4.5
                            color: Theme.accent
                            Rectangle {
                                width: 7
                                height: 7
                                radius: 3.5
                                y: 1
                                x: 10
                                color: "#FFFFFF"
                            }
                        }
                        Rectangle {
                            width: 18
                            height: 9
                            radius: 4.5
                            color: Theme.bgTertiary
                            Rectangle {
                                width: 7
                                height: 7
                                radius: 3.5
                                y: 1
                                x: 1
                                color: "#FFFFFF"
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: "Tweaks"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: 22
                        font.weight: 700
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: (controller.author ? "by " + controller.author : "No author yet")
                              + "  ·  " + controller.tweakCount
                              + (controller.tweakCount === 1 ? " tweak" : " tweaks")
                              + "  ·  format " + controller.formatVersion
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 2
                        visible: controller.description.length > 0
                        text: controller.description
                        color: Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
            }

            // ---------------------------------------------- search and filter
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.topMargin: 14
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 38
                    radius: 10
                    color: Theme.bgSecondary
                    border.width: 1
                    border.color: searchField.activeFocus ? Theme.accent : Theme.border

                    Item {
                        x: 13
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16

                        Rectangle {
                            width: 11
                            height: 11
                            radius: 5.5
                            color: "transparent"
                            border.width: 1.5
                            border.color: Theme.muted
                        }
                        Rectangle {
                            width: 7
                            height: 1.5
                            radius: 0.75
                            x: 9
                            y: 10
                            rotation: 45
                            color: Theme.muted
                        }
                    }

                    TextField {
                        id: searchField
                        anchors.fill: parent
                        leftPadding: 38
                        rightPadding: 12
                        verticalAlignment: TextInput.AlignVCenter
                        placeholderText: "Search tweaks…"
                        placeholderTextColor: Theme.muted
                        color: Theme.text
                        selectionColor: Theme.accent
                        selectedTextColor: "#FFFFFF"
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        selectByMouse: true
                        background: Rectangle { color: "transparent" }
                        onTextChanged: root.query = text
                    }
                }

                Rectangle {
                    Layout.preferredWidth: filterTabs.implicitWidth + 8
                    Layout.preferredHeight: 38
                    radius: 10
                    color: Theme.bgSecondary
                    border.width: 1
                    border.color: Theme.border

                    Row {
                        id: filterTabs
                        anchors.centerIn: parent
                        spacing: 2

                        Repeater {
                            model: [
                                { mode: "all", label: "All" },
                                { mode: "enabled", label: "Enabled" },
                                { mode: "disabled", label: "Disabled" }
                            ]

                            delegate: Rectangle {
                                width: tabText.implicitWidth + 22
                                height: 30
                                radius: 7
                                color: root.filterMode === modelData.mode
                                       ? Theme.bgTertiary : "transparent"

                                Text {
                                    id: tabText
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: root.filterMode === modelData.mode
                                           ? Theme.text : Theme.muted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: 600
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.filterMode = modelData.mode
                                }
                            }
                        }
                    }
                }
            }

            // --------------------------------------------------- tweak list
            Flickable {
                id: flick
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: 10
                clip: true
                contentWidth: width
                contentHeight: listColumn.height
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: listColumn
                    width: flick.width
                    spacing: 8

                    Item {
                        width: listColumn.width
                        height: 46

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 22
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 180
                            text: (controller.title || "Untitled Template").toUpperCase()
                            color: Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                            font.letterSpacing: 0.7
                            font.weight: 600
                            elide: Text.ElideRight
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 22
                            anchors.verticalCenter: parent.verticalCenter
                            text: controller.defaultOnCount + "/" + controller.tweakCount + " enabled"
                            color: Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: 20
                            anchors.rightMargin: 20
                            anchors.bottom: parent.bottom
                            height: 1
                            color: Theme.divider
                        }
                    }

                    Repeater {
                        model: root.visibleRows

                        delegate: Rectangle {
                            x: 20
                            width: listColumn.width - 40
                            height: Math.max(66, cardRow.implicitHeight + 20)
                            radius: Theme.radius
                            color: Theme.bgSecondary
                            border.width: modelData.defaultOn ? 1 : 0
                            border.color: Theme.accent

                            RowLayout {
                                id: cardRow
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 14
                                anchors.rightMargin: 10
                                spacing: 8

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.label
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 14
                                        font.weight: 500
                                        wrapMode: Text.WordWrap
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        visible: (modelData.description || "").length > 0
                                        text: modelData.description || ""
                                        color: Theme.muted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        wrapMode: Text.Wrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                    }
                                }

                                Rectangle {
                                    Layout.preferredWidth: Math.min(120, valueText.implicitWidth + 18)
                                    Layout.preferredHeight: 30
                                    Layout.alignment: Qt.AlignVCenter
                                    visible: (modelData.controlSummary || "").length > 0
                                    radius: 8
                                    color: Theme.bgTertiary
                                    opacity: modelData.defaultOn ? 1.0 : 0.55

                                    Text {
                                        id: valueText
                                        anchors.centerIn: parent
                                        width: parent.width - 12
                                        text: modelData.controlSummary || ""
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        horizontalAlignment: Text.AlignHCenter
                                        elide: Text.ElideRight
                                    }
                                }

                                Item {
                                    Layout.preferredWidth: 30
                                    Layout.preferredHeight: 32
                                    Layout.alignment: Qt.AlignVCenter

                                    Text {
                                        anchors.centerIn: parent
                                        text: "\u2606"
                                        color: Theme.muted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 19
                                    }
                                }

                                Item {
                                    Layout.preferredWidth: 30
                                    Layout.preferredHeight: 32
                                    Layout.alignment: Qt.AlignVCenter

                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 18
                                        height: 18
                                        radius: 9
                                        color: "transparent"
                                        border.width: 1
                                        border.color: Theme.muted

                                        Text {
                                            anchors.centerIn: parent
                                            text: "?"
                                            color: Theme.muted
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 11
                                            font.weight: 600
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.preferredWidth: 44
                                    Layout.preferredHeight: 26
                                    Layout.alignment: Qt.AlignVCenter
                                    radius: 13
                                    color: modelData.defaultOn ? Theme.accent : "#39393D"

                                    Rectangle {
                                        width: 22
                                        height: 22
                                        radius: 11
                                        y: 2
                                        x: modelData.defaultOn ? 20 : 2
                                        color: "#FFFFFF"
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        x: 20
                        width: listColumn.width - 40
                        height: 116
                        radius: Theme.radius
                        color: Theme.bgSecondary
                        border.width: 1
                        border.color: Theme.border
                        visible: root.visibleRows.length === 0

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - 40
                            text: controller.tweakCount === 0
                                  ? "No tweaks yet.\nAdd a switch in the editor."
                                  : "No tweaks match this search."
                            color: Theme.muted
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                        }
                    }

                    Item {
                        width: 1
                        height: 12
                    }
                }
            }
        }

        // GoldenNugget's slim scroll indicator.
        Rectangle {
            visible: flick.contentHeight > flick.height + 2
            x: flick.x + flick.width - 7
            y: flick.y + (flick.height - height)
               * (flick.contentY / Math.max(1, flick.contentHeight - flick.height))
            width: 4
            height: Math.max(40, flick.height * flick.height
                             / Math.max(1, flick.contentHeight))
            radius: 2
            color: Theme.bgTertiary
        }
    }
}
