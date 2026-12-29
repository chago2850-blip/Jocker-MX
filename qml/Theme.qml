// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

QtObject {
    readonly property color bg: "#161718"
    readonly property color bg2: "#111213"
    readonly property color panel: "#28292b"
    readonly property color panel2: "#333537"
    readonly property color raised: "#47494c"
    readonly property color border: "#46484b"
    readonly property color text: "#f1f1f0"
    readonly property color dim: "#c0c2c5"
    readonly property color faint: "#979a9f"
    readonly property color gold: "#f0b04a"
    readonly property color goldDeep: "#c0842f"
    readonly property color magenta: "#f23d8d"
    readonly property color cyan: "#4cc9e8"
    readonly property color green: "#5fd08a"
    readonly property color red: "#f0523f"
    readonly property color orange: "#f2893b"
    // Acabado: radios y luces comunes a todos los controles
    readonly property int panelRadius: 6
    readonly property int controlRadius: 4
    readonly property color edge: "#0c0d0e"        // canto oscuro que separa cada pieza del fondo
    readonly property color glint: "#26ffffff"     // filo de luz en el borde superior
    readonly property var hotColors: ["#ff4646", "#ffa028", "#fae63c", "#50e678", "#3cc8ff", "#5a6eff", "#be5aff", "#ff5ac8"]

    function deckColor(i) { return [magenta, cyan, orange, green][((Math.floor(i) || 0) % 4 + 4) % 4] }
    // Colores de las secciones: intro, cuerpo, break, drop, outro
    function sectionColor(k) { return ["#3fe0ff", "#6b7bff", "#55e08a", "#ff2d8c", "#f5b942"][k] || faint }

    function formatTime(sec) {
        if (sec < 0 || isNaN(sec)) sec = 0
        var m = Math.floor(sec / 60)
        var s = Math.floor(sec % 60)
        var d = Math.floor((sec * 10) % 10)
        return (m < 10 ? "0" : "") + m + ":" + (s < 10 ? "0" : "") + s + "." + d
    }
}
