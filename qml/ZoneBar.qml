import QtQuick
import GigabyteRGBController
import QtQuick.Layouts

// Zone picker. The protocol always exposes eight zones, but most boards
// populate only a few, so each chip carries three distinct states: never
// checked, checked and empty, checked and lit. Conflating the first two would
// hide the fact that detection has not been run.
ColumnLayout {
    id: root

    signal renameRequested(int zone)
    signal detectRequested()

    spacing: 10

    RowLayout {
        Layout.fillWidth: true
        spacing: 10

        Text {
            Layout.alignment: Qt.AlignBaseline
            text: qsTr("Zones")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }

        // Multi-select is not a gesture anyone tries unprompted on a row of
        // chips, so it says so.
        Text {
            Layout.alignment: Qt.AlignBaseline
            Layout.leftMargin: 2
            text: qsTr("Ctrl+click to select multiple zones")
            color: Theme.textFaint
            font.pixelSize: 11
        }

        Item { Layout.fillWidth: true }

        PillButton {
            text: qsTr("Detect lit zones")
            enabled: Ctl.connected && !Ctl.detecting
            onClicked: root.detectRequested()
        }

        PillButton {
            text: qsTr("Rename")
            enabled: Ctl.selectedZone >= 0
            onClicked: root.renameRequested(Ctl.selectedZone)
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        // "All zones" is the default, and the quickest way back to setting every
        // zone at once - including the ones with nothing plugged in.
        Rectangle {
            readonly property bool isAll: Ctl.selectionMask === 0xFF

            Layout.preferredWidth: 56
            Layout.preferredHeight: 46
            radius: Theme.radiusSmall
            color: isAll ? Theme.accentSoft : Theme.cardAlt
            border.width: isAll ? 1.6 : 1
            border.color: isAll ? Theme.accent : Theme.border

            Behavior on color        { ColorAnimation { duration: Theme.anim } }
            Behavior on border.color { ColorAnimation { duration: Theme.anim } }

            Text {
                anchors.centerIn: parent
                text: qsTr("All")
                color: parent.isAll ? Theme.accentText : Theme.textDim
                font.pixelSize: Theme.fontSmall
            }

            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: Ctl.selectAllZones() }
        }

        Repeater {
            model: Ctl.zones

            Item {
                id: chip
                required property var modelData

                readonly property bool isSelected:
                    (Ctl.selectionMask & (1 << modelData.index)) !== 0
                readonly property bool isEmpty: modelData.probed && !modelData.connected

                Layout.preferredWidth: 46
                Layout.preferredHeight: 46

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.radiusSmall
                    color: chip.isEmpty ? Theme.sunken
                                        : (modelData.lit ? modelData.colour
                                                         : Theme.cardAlt)
                    border.width: 1
                    // A zone that has never been probed gets a dimmer outline,
                    // so "unknown" does not look like "confirmed empty".
                    border.color: modelData.probed ? Theme.border : Theme.borderSoft
                    opacity: modelData.probed ? 1 : 0.75

                    Behavior on color { ColorAnimation { duration: Theme.anim } }

                    // Diagonal strike = checked, nothing there. Kept faint so it
                    // reads as an annotation rather than as content.
                    Rectangle {
                        visible: chip.isEmpty
                        anchors.centerIn: parent
                        width: parent.width * 0.72
                        height: 1.5
                        color: Theme.textFaint
                        opacity: 0.55
                        rotation: -45
                    }

                    Text {
                        anchors.centerIn: parent
                        text: modelData.index + 1
                        font.pixelSize: Theme.fontBody
                        font.bold: true
                        // Pick whichever of black/white stays legible on the
                        // swatch underneath.
                        color: {
                            if (chip.isEmpty || !modelData.lit)
                                return Theme.textDim;
                            const c = modelData.colour;
                            return (c.r * 299 + c.g * 587 + c.b * 114) / 1000 > 0.55
                                   ? Theme.black : Theme.white;
                        }
                    }
                }

                // Ringing all eight when "all" is selected turns the row into a
                // wall of orange and says nothing: that state is already what
                // the "全部" chip on the left is for. The ring is reserved for a
                // partial selection, where it is the only way to see one.
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -2.5
                    radius: Theme.radiusSmall + 2
                    color: "transparent"
                    border.width: 2
                    border.color: Theme.accent
                    visible: chip.isSelected && Ctl.selectionMask !== 0xFF
                }

                HoverHandler {
                    id: chipHover
                    cursorShape: Qt.PointingHandCursor
                }

                // Two handlers rather than one plus a modifier test: a pointer
                // handler carries no keyboard state, but it can be told which
                // modifiers it answers to.
                TapHandler {
                    acceptedModifiers: Qt.NoModifier
                    onTapped: Ctl.selectOnlyZone(chip.modelData.index)
                }
                TapHandler {
                    acceptedModifiers: Qt.ControlModifier
                    onTapped: Ctl.toggleZone(chip.modelData.index)
                }

                ToolTipBubble {
                    show: chipHover.hovered
                    text: qsTr("%2  ·  Command %1").arg(modelData.command).arg(modelData.label) + "\n"
                          + (modelData.probed
                             ? (modelData.connected ? qsTr("Detected: lit") : qsTr("Detected: unlit"))
                             : qsTr("Not checked"))
                          + "  ·  " + modelData.modeName
                }
            }
        }

        Item { Layout.fillWidth: true }
    }
}
