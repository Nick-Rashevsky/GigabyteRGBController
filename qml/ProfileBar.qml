import QtQuick
import QtQuick.Layouts
import GigabyteRGBController

// Named snapshots of all eight zones. Chips rather than a dropdown: there are
// rarely more than a handful, and this way switching is one click and the whole
// set stays visible - which also matches how the zones above are picked.
RowLayout {
    id: root

    signal saveAsRequested()
    signal deleteRequested(string name)

    spacing: 10

    // Baseline, not centre: the hint below mixes CJK with punctuation that
    // comes from a fallback font, which makes its line box taller than the
    // label's. Centring two boxes of different heights puts their text on two
    // different lines - by two pixels, which is exactly enough to look wrong.
    Text {
        Layout.alignment: Qt.AlignBaseline
        text: qsTr("Profiles")
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
    }

    Text {
        Layout.alignment: Qt.AlignBaseline
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        visible: Ctl.profiles.length === 0
        text: qsTr("No saved profiles. Use Save As to keep your current lighting settings.")
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
    }

    Repeater {
        model: Ctl.profiles

        Item {
            id: chip
            required property string modelData

            readonly property bool isActive: Ctl.activeProfile === modelData

            Layout.alignment: Qt.AlignVCenter
            implicitWidth: chipLabel.implicitWidth + 26
            implicitHeight: 30

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusSmall
                color: chip.isActive ? Theme.accentSoft
                                     : (chipHover.hovered ? Theme.cardAlt : "transparent")
                border.width: chip.isActive ? 1.6 : 1
                border.color: chip.isActive ? Theme.accent : Theme.border

                Behavior on color        { ColorAnimation { duration: Theme.anim } }
                Behavior on border.color { ColorAnimation { duration: Theme.anim } }

                Text {
                    id: chipLabel
                    anchors.centerIn: parent
                    text: chip.modelData
                    font.pixelSize: Theme.fontSmall
                    color: chip.isActive ? Theme.accentText : Theme.text
                }
            }

            HoverHandler {
                id: chipHover
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: Ctl.selectProfile(chip.modelData)
            }

            // Right-click deletes, the same gesture the custom swatches use.
            // Confirmation is the caller's job: a profile is more work to
            // rebuild than a saved colour.
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: root.deleteRequested(chip.modelData)
            }

            ToolTipBubble {
                show: chipHover.hovered
                text: (chip.isActive ? qsTr("Active profile") : qsTr("Click to load this profile"))
                      + qsTr("  ·  Right-click to delete")
            }
        }
    }

    // Loading a profile is a click on its chip. That is the whole gesture, and
    // it is not guessable from a row of chips alone - the tooltip only helps
    // once you are already hovering the thing you did not know was a control.
    Text {
        Layout.alignment: Qt.AlignBaseline
        Layout.leftMargin: 2
        visible: Ctl.profiles.length > 0
        text: qsTr("Click to load · Right-click to delete")
        color: Theme.textFaint
        font.pixelSize: 11
    }

    Item { Layout.fillWidth: true }

    PillButton {
        Layout.alignment: Qt.AlignVCenter
        text: qsTr("Save")
        enabled: Ctl.activeProfile !== ""
        onClicked: Ctl.updateActiveProfile()
    }

    PillButton {
        Layout.alignment: Qt.AlignVCenter
        text: qsTr("Save As")
        onClicked: root.saveAsRequested()
    }
}
