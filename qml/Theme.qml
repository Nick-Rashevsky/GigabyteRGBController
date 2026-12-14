pragma Singleton

import QtQuick

// Semantic color and layout tokens for the application chrome.
QtObject {
    property bool macchiato: false

    readonly property QtObject arch: QtObject {
        readonly property color archBlue: "#1793D1"
        readonly property color base: "#24273A"
        readonly property color mantle: "#1E2030"
        readonly property color crust: "#181926"
        readonly property color surface0: "#363A4F"
        readonly property color surface1: "#494D64"
        readonly property color surface2: "#5B6078"
        readonly property color text: "#CAD3F5"
        readonly property color subtext: "#A5ADCB"
        readonly property color blue: "#8AADF4"
        readonly property color lavender: "#B7BDF8"
        readonly property color mauve: "#C6A0F6"
        readonly property color teal: "#8BD5CA"
        readonly property color green: "#A6DA95"
        readonly property color yellow: "#EED49F"
        readonly property color red: "#ED8796"
        readonly property color sky: "#91D7E3"
        readonly property color sapphire: "#7DC4E4"
        readonly property color peach: "#F5A97F"
        readonly property color rosewater: "#F4DBD6"
    }

    readonly property color background: macchiato ? arch.base : "#141619"
    readonly property color card: macchiato ? arch.surface0 : "#1e2126"
    readonly property color cardAlt: macchiato ? arch.surface1 : "#24272d"
    readonly property color sunken: macchiato ? arch.mantle : "#17191d"
    readonly property color border: macchiato ? arch.surface2 : "#31353c"
    readonly property color borderSoft: macchiato ? arch.surface1 : "#282c32"

    readonly property color text: macchiato ? arch.text : "#e8eaed"
    readonly property color textDim: macchiato ? arch.subtext : "#8d939b"
    readonly property color textFaint: macchiato ? arch.subtext : "#5f656d"

    readonly property color accent: macchiato ? arch.archBlue : "#f36d21"
    readonly property color accentText: macchiato ? arch.blue : accent
    readonly property color accentSoft: macchiato
                                        ? Qt.rgba(accent.r, accent.g, accent.b, 0.20)
                                        : "#f36d2133"
    readonly property color focus: macchiato ? arch.lavender : accent
    readonly property color link: macchiato ? arch.mauve : accent
    readonly property color danger: macchiato ? arch.red : "#e5534b"
    readonly property color ok: macchiato ? arch.green : "#3fb950"
    readonly property color warning: macchiato ? arch.yellow : accent
    readonly property color info: macchiato ? arch.teal : accent
    readonly property color infoSoft: Qt.rgba(info.r, info.g, info.b, 0.12)
    readonly property color infoBorder: Qt.rgba(info.r, info.g, info.b, 0.45)

    readonly property color backdrop: Qt.rgba(0, 0, 0, 0.55)
    readonly property color tooltip: macchiato ? arch.crust : "#0d0f12"
    readonly property color accentForeground: macchiato ? arch.crust : white
    readonly property color dangerForeground: macchiato ? arch.crust : white
    readonly property color white: "#ffffff"
    readonly property color black: "#000000"
    readonly property color swatchBorder: Qt.rgba(0, 0, 0, 0.35)
    readonly property color inputBorder: Qt.rgba(0, 0, 0, 0.4)
    readonly property color markerShadow: Qt.rgba(0, 0, 0, 0.5)

    // ---- metrics -----------------------------------------------------------
    readonly property int radius:      macchiato ? 12 : 10
    readonly property int radiusSmall: macchiato ? 8 : 6
    readonly property int pad:         16
    readonly property int gap:         12

    readonly property int fontSmall:  12
    readonly property int fontBody:   13
    readonly property int fontTitle:  15

    readonly property int anim: 140
}
