import QtQuick
import GigabyteRGBController
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The standard HID LampArray interface (Usage Page 0x59) - the same one
// Windows 11 dynamic lighting drives. Host-driven rather than onboard, so this
// page is about inspecting what the controller exposes and painting it live.
ColumnLayout {
    id: root
    spacing: Theme.gap

    Card {
        Layout.fillWidth: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                // implicit rather than plain width/height: a layout-managed item
                // that sets its size directly is left out of the vertical
                // alignment, which is what had the dot riding above the line.
                Rectangle {
                    Layout.alignment: Qt.AlignVCenter
                    implicitWidth: 10
                    implicitHeight: 10
                    radius: 5
                    color: Ctl.lampConnected ? Theme.ok : Theme.danger
                }

                Text {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    text: Ctl.lampInfo
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }

                PillButton {
                    text: qsTr("Read Attributes")
                    onClicked: Ctl.lampRescan()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Theme.borderSoft
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                ColumnLayout {
                    spacing: 2
                    Text {
                        id: autonomousLabel
                        text: qsTr("Autonomous mode")
                        color: Theme.text
                        font.pixelSize: Theme.fontBody
                    }
                    Text {
                        text: qsTr("On: the board runs its own effects. Off: the computer controls the lighting.")
                        color: Theme.textDim
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                ToggleSwitch {
                    Accessible.name: autonomousLabel.text
                    enabled: Ctl.lampConnected
                    checked: Ctl.autonomousMode
                    onToggled: (v) => Ctl.autonomousMode = v
                }
            }
        }
    }

    Card {
        Layout.fillWidth: true

        RowLayout {
            anchors.fill: parent
            spacing: 12

            Text {
                text: qsTr("Color")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }

            // ColorFields already leads with a preview swatch, so there is no
            // separate one here.
            ColorFields {
                Layout.fillWidth: true
                selected: Ctl.lampColour
                onPicked: (c) => Ctl.lampColour = c
            }

            PillButton {
                text: qsTr("Set all to this color")
                primary: true
                enabled: Ctl.lampConnected
                onClicked: Ctl.lampApplyAll()
            }
        }
    }

    Card {
        Layout.fillWidth: true
        Layout.fillHeight: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            Text {
                text: Ctl.lamps.length > 0
                      ? qsTr("%n lamp(s) found", "", Ctl.lamps.length)
                      : qsTr("Select Read Attributes to list the lamps.")
                color: Theme.textDim
                font.pixelSize: Theme.fontSmall
            }

            // Header row, matching the delegate's column weights below.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    id: lampIdHeader
                    Layout.minimumWidth: implicitWidth
                    Layout.preferredWidth: Math.max(60, implicitWidth)
                    text: qsTr("Lamp ID")
                    color: Theme.textFaint
                    font.pixelSize: 11
                }
                Text { Layout.fillWidth: true;    text: "X (µm)"; color: Theme.textFaint; font.pixelSize: 11 }
                Text { Layout.fillWidth: true;    text: "Y (µm)"; color: Theme.textFaint; font.pixelSize: 11 }
                Text { Layout.fillWidth: true;    text: "Z (µm)"; color: Theme.textFaint; font.pixelSize: 11 }
                Text { Layout.preferredWidth: 140; text: qsTr("Purpose");   color: Theme.textFaint; font.pixelSize: 11 }
                Text {
                    id: programmableHeader
                    Layout.minimumWidth: implicitWidth
                    Layout.preferredWidth: Math.max(100, implicitWidth)
                    text: qsTr("Programmable")
                    color: Theme.textFaint
                    font.pixelSize: 11
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusSmall
                color: Theme.sunken
                border.width: 1
                border.color: Theme.border
                clip: true

                ListView {
                    anchors.fill: parent
                    anchors.margins: 6
                    model: Ctl.lamps
                    clip: true
                    spacing: 1

                    delegate: RowLayout {
                        required property var modelData
                        width: ListView.view.width
                        spacing: 8

                        Text {
                            Layout.preferredWidth: lampIdHeader.width
                            text: modelData.id
                            color: Theme.text
                            font.pixelSize: 11
                            font.family: "monospace"
                        }
                        Text { Layout.fillWidth: true;     text: modelData.x;        color: Theme.textDim; font.pixelSize: 11; font.family: "monospace" }
                        Text { Layout.fillWidth: true;     text: modelData.y;        color: Theme.textDim; font.pixelSize: 11; font.family: "monospace" }
                        Text { Layout.fillWidth: true;     text: modelData.z;        color: Theme.textDim; font.pixelSize: 11; font.family: "monospace" }
                        Text { Layout.preferredWidth: 140; text: modelData.purposes; color: Theme.textDim; font.pixelSize: 11; elide: Text.ElideRight }
                        Text {
                            Layout.preferredWidth: programmableHeader.width
                            text: modelData.programmable ? qsTr("Yes") : qsTr("No")
                            color: modelData.programmable ? Theme.ok : Theme.textFaint
                            font.pixelSize: 11
                        }
                    }
                }
            }
        }
    }
}
