// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import JockerMX

ApplicationWindow {
    id: win
    // Tamaño inicial: el de diseño, pero nunca más grande que el área útil de la pantalla (sin barra de menús ni Dock);
    // la interfaz de escritorio se ajusta sola al tamaño de la ventana (ver DesktopUi.uiScale).
    width: Math.min(1560, Screen.desktopAvailableWidth > 0 ? Screen.desktopAvailableWidth : 1560)
    height: Math.min(1000, Screen.desktopAvailableHeight > 0 ? Screen.desktopAvailableHeight - 30 : 1000)
    minimumWidth: uiPrefs.touch ? 320 : 800
    minimumHeight: uiPrefs.touch ? 320 : 520
    visibility: uiPrefs.android ? Window.FullScreen : Window.AutomaticVisibility
    visible: true
    title: qsTr("Jocker-MX")
    color: Theme.bg

    // Atajos de teclado (estilo de los programas DJ más usados). Con más de 2 decks actúan sobre los visibles.
    readonly property var leftDeck: mixer.decks[mixer.leftDeck]
    readonly property var rightDeck: mixer.decks[mixer.rightDeck]
    Shortcut { sequence: "Q"; onActivated: win.leftDeck.playPause() }
    Shortcut { sequence: "P"; onActivated: win.rightDeck.playPause() }
    Shortcut { sequence: "W"; onActivated: win.leftDeck.sync() }
    Shortcut { sequence: "O"; onActivated: win.rightDeck.sync() }
    Shortcut { sequence: "1"; onActivated: win.leftDeck.hotCue(0) }
    Shortcut { sequence: "2"; onActivated: win.leftDeck.hotCue(1) }
    Shortcut { sequence: "3"; onActivated: win.leftDeck.hotCue(2) }
    Shortcut { sequence: "4"; onActivated: win.leftDeck.hotCue(3) }
    Shortcut { sequence: "7"; onActivated: win.rightDeck.hotCue(0) }
    Shortcut { sequence: "8"; onActivated: win.rightDeck.hotCue(1) }
    Shortcut { sequence: "9"; onActivated: win.rightDeck.hotCue(2) }
    Shortcut { sequence: "0"; onActivated: win.rightDeck.hotCue(3) }
    Shortcut { sequence: "A"; onActivated: win.leftDeck.autoLoop(4) }
    Shortcut { sequence: "L"; onActivated: win.rightDeck.autoLoop(4) }
    Shortcut { sequence: "Z"; onActivated: sampler.press(0) }
    Shortcut { sequence: "X"; onActivated: sampler.press(1) }
    Shortcut { sequence: "C"; onActivated: sampler.press(2) }
    Shortcut { sequence: "V"; onActivated: sampler.press(3) }
    Shortcut { sequence: "B"; onActivated: sampler.press(4) }
    Shortcut { sequence: "N"; onActivated: sampler.press(5) }
    Shortcut { sequence: "M"; onActivated: sampler.press(6) }
    Shortcut { sequence: ","; onActivated: sampler.press(7) }
    Shortcut { sequence: "Ctrl+R"; onActivated: recorder.toggle() }
    Shortcut { sequence: "Ctrl+M"; onActivated: automix.toggle() }
    Shortcut { sequence: "Ctrl+K"; onActivated: karaoke.startNext() }
    Shortcut { sequence: "Ctrl+T"; onActivated: mic.toggle() }
    Shortcut { sequence: "Ctrl+B"; onActivated: sandbox.toggle() }
    Shortcut { sequences: ["Ctrl+Return", "Ctrl+Enter"]; onActivated: automix.mixNow() }
    Shortcut { sequence: "Shift+Q"; onActivated: win.leftDeck.acapella() }
    Shortcut { sequence: "Shift+W"; onActivated: win.leftDeck.instrumental() }
    Shortcut { sequence: "Shift+O"; onActivated: win.rightDeck.acapella() }
    Shortcut { sequence: "Shift+P"; onActivated: win.rightDeck.instrumental() }
    Shortcut { sequence: "Left"; onActivated: mixer.crossfader = Math.max(-1, mixer.crossfader - 0.1) }
    Shortcut { sequence: "Right"; onActivated: mixer.crossfader = Math.min(1, mixer.crossfader + 0.1) }
    Shortcut { sequence: "Shift+Left"; onActivated: mixer.stepDeck(0, 1) }
    Shortcut { sequence: "Shift+Right"; onActivated: mixer.stepDeck(1, 1) }
    Shortcut { sequence: "E"; onActivated: win.leftDeck.reverse = !win.leftDeck.reverse }
    Shortcut { sequence: "I"; onActivated: win.rightDeck.reverse = !win.rightDeck.reverse }
    Shortcut { sequence: "S"; onActivated: win.leftDeck.slip = !win.leftDeck.slip }
    Shortcut { sequence: "K"; onActivated: win.rightDeck.slip = !win.rightDeck.slip }
    Shortcut { sequence: "R"; onActivated: win.leftDeck.brake() }
    Shortcut { sequence: "U"; onActivated: win.rightDeck.brake() }
    Shortcut { sequence: "Shift+R"; onActivated: win.leftDeck.backspin() }
    Shortcut { sequence: "Shift+U"; onActivated: win.rightDeck.backspin() }
    Shortcut { sequence: "Shift+S"; onActivated: win.leftDeck.padMode = win.leftDeck.padMode === 1 ? 0 : 1 }
    Shortcut { sequence: "Shift+K"; onActivated: win.rightDeck.padMode = win.rightDeck.padMode === 1 ? 0 : 1 }
    Shortcut { sequence: "Ctrl+L"; onActivated: i18n.cycle() }
    // Tamaño de la interfaz (además del ajuste automático a la pantalla)
    Shortcut { sequences: [StandardKey.ZoomIn, "Ctrl+="]; onActivated: uiPrefs.zoomIn() }
    Shortcut { sequence: StandardKey.ZoomOut; onActivated: uiPrefs.zoomOut() }
    Shortcut { sequence: "Ctrl+0"; onActivated: uiPrefs.zoomReset() }
    Shortcut { sequences: ["F1", "?"]; onActivated: shortcutHelp.visible ? shortcutHelp.close() : shortcutHelp.open() }

    // Ayuda de atajos (F1)
    Popup {
        id: shortcutHelp
        anchors.centerIn: Overlay.overlay
        width: Math.min(win.width - 40, 760); padding: 18
        modal: true; focus: true
        background: Rectangle { color: Theme.panel2; radius: Theme.panelRadius; border.color: Theme.gold }
        readonly property var rows: [
            ["Q / P", qsTr("Play / pausa del deck izquierdo / derecho")], ["W / O", qsTr("Sync")],
            ["1 2 3 4 / 7 8 9 0", qsTr("Hot cues 1-4 (o slicer)")], ["A / L", qsTr("Loop de 4 beats")],
            ["E / I", qsTr("Reversa")], ["S / K", qsTr("Slip")], ["R / U", qsTr("Freno")],
            ["Shift+R / Shift+U", qsTr("Backspin")], ["Shift+S / Shift+K", qsTr("Pads: hot cues ↔ slicer")],
            ["Shift+Q / Shift+O", qsTr("Acapella")], ["Shift+W / Shift+P", qsTr("Instrumental")],
            ["← / →", qsTr("Mover el crossfader")], ["Shift+← / Shift+→", qsTr("4 decks: cambiar A ↔ C / B ↔ D")],
            ["Z X C V B N M ,", qsTr("Pads 1-8 del sampler")], ["Ctrl+R", qsTr("Grabar la mezcla")],
            ["Ctrl+M", qsTr("Automix")], ["Ctrl+Intro", qsTr("Automix: mezclar ya")], ["Ctrl+K", qsTr("Karaoke: siguiente cantante")],
            ["Ctrl+T", qsTr("Micrófono")], ["Ctrl+B", qsTr("Sandbox: ensayar en audífonos")], ["Ctrl+L", qsTr("Cambiar idioma (español / inglés)")], ["Ctrl+ / Ctrl- / Ctrl+0", qsTr("Agrandar / achicar / restablecer la interfaz")], ["F1", qsTr("Esta ayuda")]
        ]
        ColumnLayout {
            width: parent.width; spacing: 10
            Text { text: qsTr("ATAJOS DE TECLADO"); color: Theme.gold; font.pixelSize: 14; font.weight: Font.Black; font.letterSpacing: 1 }
            GridLayout {
                Layout.fillWidth: true; columns: 4; columnSpacing: 14; rowSpacing: 6
                Repeater {
                    model: shortcutHelp.rows.length * 2
                    Text {
                        readonly property var row: shortcutHelp.rows[Math.floor(index / 2)]
                        Layout.fillWidth: index % 2 === 1
                        text: index % 2 === 0 ? row[0] : row[1]
                        color: index % 2 === 0 ? Theme.cyan : Theme.text
                        font.pixelSize: 12; font.weight: index % 2 === 0 ? Font.Bold : Font.Normal
                        wrapMode: index % 2 === 1 ? Text.WordWrap : Text.NoWrap
                    }
                }
            }
            Text { text: qsTr("Con 4 decks, los atajos actúan sobre los decks que se ven."); color: Theme.faint; font.pixelSize: 11 }
        }
    }

    MidiDialog { id: midiDialog }
    Binding { target: stream; property: "transition"; value: Stage.videoTransition }
    Binding { target: stream; property: "fill"; value: Stage.videoFill }
    Component.onCompleted: { if (startupPanel === "midi") midiDialog.open(); if (startupPanel === "atajos") shortcutHelp.open(); if (startupPanel === "dvs") { midiDialog.tab = 1; midiDialog.open() } if (startupAudience) Stage.audienceVisible = true }

    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0; color: "#222325" }
            GradientStop { position: 1; color: Theme.bg }
        }
    }

    // Interfaz: táctil (Android, pantallas pequeñas, TV) o de escritorio. Se puede cambiar en caliente.
    Loader {
        id: uiLoader
        anchors.fill: parent
        focus: true
        sourceComponent: uiPrefs.touch ? touchUi : desktopUi
    }
    Component { id: desktopUi; DesktopUi { onOpenMidi: midiDialog.open() } }
    Component { id: touchUi; TouchUi { onOpenMidi: midiDialog.open() } }

    KaraokeScreen {}   // pantalla del público (karaoke / video)
    AppNotices {}      // versión nueva y reporte de fallos
}
