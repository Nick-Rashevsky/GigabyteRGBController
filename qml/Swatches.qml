import QtQuick
import GigabyteRGBController
import QtQuick.Layouts

// Fixed palettes and user slots. An empty user slot stores the current color;
// a filled slot recalls it, and right-click empties it.
ColumnLayout {
    id: root

    property color selected: "red"
    property var   presets: []
    property var   custom:  []

    signal picked(color c)
    signal saveRequested(int slot)
    signal clearRequested(int slot)

    spacing: 6

    component Chip: Item {
        id: chip
        property color fill: "transparent"
        property bool  filled: true
        property bool  active: false
        property string presetName

        z: chipHover.hovered || activeFocus ? 1 : 0
        activeFocusOnTab: presetName.length > 0
        Accessible.role: Accessible.Button
        Accessible.name: presetName
        Accessible.onPressAction: chip.tapped()
        Keys.onSpacePressed: chip.tapped()
        Keys.onReturnPressed: chip.tapped()

        signal tapped()
        signal secondaryTapped()

        // The item is sized to hold the selection ring, not just the swatch:
        // a ring drawn larger than its own item overflows the row and gets
        // clipped on the edges. Both sizes are even so the centred swatch
        // lands on whole pixels and the two circles stay concentric.
        implicitWidth: 34
        implicitHeight: 34

        // Ring outside the swatch, so selection reads clearly even on a colour
        // close to white. A sibling rather than a child, so the hover scale
        // below does not drag it around.
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: chip.activeFocus ? Theme.focus : Theme.accent
            visible: chip.active || chip.activeFocus
            antialiasing: true
        }

        Rectangle {
            anchors.centerIn: parent
            width: 26
            height: 26
            radius: width / 2
            color: chip.filled ? chip.fill : "transparent"
            border.width: 1
            border.color: chip.filled ? Theme.swatchBorder : Theme.border
            antialiasing: true
            scale: chipHover.hovered ? 1.1 : 1

            Behavior on scale        { NumberAnimation { duration: Theme.anim } }
            Behavior on border.color { ColorAnimation { duration: Theme.anim } }
        }

        HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: chip.tapped() }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: chip.secondaryTapped()
        }

        ToolTipBubble {
            show: chip.presetName.length > 0 && (chipHover.hovered || chip.activeFocus)
            text: chip.presetName + " · " + chip.fill.toString().toUpperCase()
        }
    }

    RowLayout {
        spacing: 4
        Repeater {
            model: root.presets
            Chip {
                fill: modelData
                active: Qt.colorEqual(modelData, root.selected)
                onTapped: root.picked(modelData)
            }
        }
        Item { Layout.fillWidth: true }
    }

    Text {
        text: qsTr("Catppuccin presets")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }

    Flow {
        Layout.fillWidth: true
        spacing: 4

        Repeater {
            model: [
                { name: qsTr("Arch Blue"), value: Theme.arch.archBlue },
                { name: qsTr("Sky"), value: Theme.arch.sky },
                { name: qsTr("Sapphire"), value: Theme.arch.sapphire },
                { name: qsTr("Blue"), value: Theme.arch.blue },
                { name: qsTr("Lavender"), value: Theme.arch.lavender },
                { name: qsTr("Mauve"), value: Theme.arch.mauve },
                { name: qsTr("Teal"), value: Theme.arch.teal },
                { name: qsTr("Green"), value: Theme.arch.green },
                { name: qsTr("Peach"), value: Theme.arch.peach },
                { name: qsTr("Red"), value: Theme.arch.red },
                { name: qsTr("Rosewater"), value: Theme.arch.rosewater },
                { name: qsTr("White"), value: Theme.white }
            ]

            Chip {
                required property var modelData

                presetName: modelData.name
                fill: modelData.value
                active: Qt.colorEqual(fill, root.selected)
                onTapped: root.picked(fill)
            }
        }
    }

    RowLayout {
        spacing: 4
        Repeater {
            model: root.custom
            Chip {
                required property int index
                required property var modelData

                filled: modelData !== undefined && modelData !== null
                fill: filled ? modelData : "transparent"
                active: filled && Qt.colorEqual(modelData, root.selected)

                onTapped: filled ? root.picked(modelData)
                                 : root.saveRequested(index)
                onSecondaryTapped: if (filled) root.clearRequested(index)
            }
        }
        Item { Layout.fillWidth: true }
    }

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("Custom swatches: click an empty slot to save, or right-click to clear.")
        color: Theme.textFaint
        font.pixelSize: 11
    }
}
