// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import JockerMX

ApplicationWindow {
    id: win
    width: 1480
    height: 1000
    minimumWidth: uiPrefs.touch ? 320 : 1180
    minimumHeight: uiPrefs.touch ? 320 : 860
    visibility: uiPrefs.android ? Window.FullScreen : Window.AutomaticVisibility
    visible: true
    title: qsTr("Jocker-MX")
    color: Theme.bg

    // Atajos de teclado (estilo de los programas DJ más usados). Con 4 decks actúan sobre la capa visible.
    readonly property var leftDeck: mixer.layerC ? deckC : deckA
    readonly property var rightDeck: mixer.layerD ? deckD : deckB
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
    Shortcut { sequences: ["Ctrl+Return", "Ctrl+Enter"]; onActivated: automix.mixNow() }
    Shortcut { sequence: "Shift+Q"; onActivated: win.leftDeck.acapella() }
    Shortcut { sequence: "Shift+W"; onActivated: win.leftDeck.instrumental() }
    Shortcut { sequence: "Shift+O"; onActivated: win.rightDeck.acapella() }
    Shortcut { sequence: "Shift+P"; onActivated: win.rightDeck.instrumental() }
    Shortcut { sequence: "Left"; onActivated: mixer.crossfader = Math.max(-1, mixer.crossfader - 0.1) }
    Shortcut { sequence: "Right"; onActivated: mixer.crossfader = Math.min(1, mixer.crossfader + 0.1) }
    Shortcut { sequence: "Shift+Left"; onActivated: mixer.layerC = !mixer.layerC }
    Shortcut { sequence: "Shift+Right"; onActivated: mixer.layerD = !mixer.layerD }

    MidiDialog { id: midiDialog }
    Binding { target: stream; property: "transition"; value: Stage.videoTransition }
    Binding { target: stream; property: "fill"; value: Stage.videoFill }
    Component.onCompleted: { if (startupPanel === "midi") midiDialog.open(); if (startupPanel === "dvs") { midiDialog.tab = 1; midiDialog.open() } if (startupAudience) Stage.audienceVisible = true }

    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0; color: "#120b20" }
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
}
