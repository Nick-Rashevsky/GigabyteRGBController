import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import GigabyteRGBController

ScrollView {
    id: root

    contentWidth: availableWidth
    clip: true

    component PreferenceCombo: ComboBox {
        id: combo

        Layout.fillWidth: true
        Layout.maximumWidth: 420
        implicitHeight: 38
        textRole: "label"
        valueRole: "key"
        font.pixelSize: Theme.fontBody
        leftPadding: 12
        rightPadding: indicator.width + 2 * leftPadding

        indicator: Text {
            x: combo.width - width - combo.leftPadding
            y: (combo.height - height) / 2
            text: "▾"
            color: Theme.textDim
            font.pixelSize: Theme.fontTitle
        }

        function indexFor(key) {
            return model.findIndex(option => option.key === key);
        }

        background: Rectangle {
            radius: Theme.radiusSmall
            color: parent.hovered || parent.down ? Theme.cardAlt : Theme.sunken
            border.width: parent.visualFocus ? 2 : 1
            border.color: parent.visualFocus ? Theme.focus : Theme.border

            Behavior on color { ColorAnimation { duration: Theme.anim } }
            Behavior on border.color { ColorAnimation { duration: Theme.anim } }
        }
    }

    ColumnLayout {
        width: Math.min(root.availableWidth, 560)
        spacing: Theme.gap

        Card {
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: Theme.gap

                Label {
                    id: languageLabel
                    text: qsTr("Language")
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.bold: true
                }

                PreferenceCombo {
                    id: language
                    objectName: "languageSelector"
                    Accessible.name: languageLabel.text
                    model: [
                        { key: "system", label: qsTr("System default") },
                        { key: "en_US", label: "English" },
                        { key: "ru_RU", label: "Русский" },
                        { key: "zh_CN", label: "简体中文" }
                    ]
                    currentIndex: indexFor(Preferences.language)
                    onActivated: (index) => {
                        if (!Preferences.selectLanguage(model[index].key))
                            currentIndex = Qt.binding(() => indexFor(Preferences.language));
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: Preferences.languageRestartRequired
                    text: qsTr("Restart the application to use the selected language.")
                    color: Theme.textDim
                    wrapMode: Text.WordWrap
                }
            }
        }

        Card {
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: Theme.gap

                Label {
                    id: themeLabel
                    text: qsTr("Theme")
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.bold: true
                }

                PreferenceCombo {
                    id: theme
                    objectName: "themeSelector"
                    Accessible.name: themeLabel.text
                    model: [
                        { key: "original", label: qsTr("Original") },
                        { key: "macchiato", label: qsTr("Catppuccin Macchiato — Arch Edition") }
                    ]
                    currentIndex: indexFor(Preferences.theme)
                    onActivated: (index) => {
                        if (!Preferences.selectTheme(model[index].key))
                            currentIndex = Qt.binding(() => indexFor(Preferences.theme));
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: Preferences.saveError
            color: Theme.danger
            wrapMode: Text.WordWrap
        }
    }
}
