// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// «Más»: video, transmisión en vivo, grabación, MIDI, pantalla del público y modo de interfaz.
Item {
    id: root
    property int sub: 0          // 0 menú, 1 video, 2 en vivo, 3 radio local, 4 video en vivo, 5 micrófono, 6 Pide-MX, 7 asistente, 8 control remoto, 9 Link y luces
    signal openMidi()

    function back() { if (sub !== 0) { sub = 0; return true } return false }

    StackLayout {
        anchors.fill: parent
        currentIndex: root.sub
        Rectangle {
            color: Theme.panel; radius: 12; border.color: Theme.border
            GridLayout {
                id: grid
                anchors.fill: parent
                anchors.margins: 12
                columns: width > 700 ? 4 : (width > 420 ? 3 : 2)
                rowSpacing: 10; columnSpacing: 10
                component Tile: TouchButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 64
                    fontSize: 17
                }
                Tile { text: qsTr("🎤  Micrófono"); sub: mic.on ? (mic.talking ? qsTr("hablando") : qsTr("abierto")) : qsTr("talkover")
                       accent: Theme.red; active: mic.on; onClicked: root.sub = 5 }
                Tile { text: qsTr("🎬  Video"); sub: deckA.hasVideo || deckB.hasVideo ? qsTr("hay video cargado") : qsTr("visuales y efectos"); onClicked: root.sub = 1 }
                Tile { text: qsTr("📡  En vivo"); sub: broadcast.onAir ? broadcast.stateText : qsTr("Icecast / SHOUTcast")
                       accent: Theme.red; active: broadcast.onAir; onClicked: root.sub = 2 }
                Tile { text: qsTr("📹  Video en vivo"); sub: stream.onAir ? stream.stateText : qsTr("YouTube · Facebook · Twitch")
                       accent: Theme.red; active: stream.onAir; onClicked: root.sub = 4 }
                Tile { text: qsTr("📻  Radio local"); sub: radio.running ? radio.listeners + qsTr(" escuchando") : qsTr("por la Wi-Fi, con QR")
                       accent: Theme.green; active: radio.running; onClicked: root.sub = 3 }
                Tile { text: qsTr("🙋  Pide-MX"); sub: requests.running ? requests.pendingCount + qsTr(" esperando") : qsTr("el público pide con QR")
                       accent: Theme.magenta; active: requests.running; onClicked: root.sub = 6 }
                Tile { text: qsTr("📱  Control remoto"); sub: remote.running ? qsTr("PIN ") + remote.pin : qsTr("desde otro celular, con QR")
                       accent: Theme.cyan; active: remote.running; onClicked: root.sub = 8 }
                Tile { text: qsTr("💡  Link y luces"); sub: abletonLink.enabled || lights.os2lEnabled || lights.dmxEnabled ? qsTr("encendido") : qsTr("Ableton Link · OS2L · DMX")
                       accent: Theme.magenta; active: abletonLink.enabled || lights.os2lEnabled || lights.dmxEnabled; onClicked: root.sub = 9 }
                Tile { text: qsTr("🤖  Asistente"); sub: assistant.autoFill ? qsTr("Automix sin fin") : qsTr("qué tocar después · letras")
                       accent: Theme.gold; active: assistant.autoFill; onClicked: root.sub = 7 }
                Tile { text: recorder.recording ? qsTr("⏹  Detener") : qsTr("⏺  Grabar")
                       sub: recorder.recording ? Theme.formatTime(recorder.seconds).slice(0, 5) : qsTr("la mezcla en WAV")
                       accent: Theme.red; active: recorder.recording; onClicked: recorder.toggle() }
                Tile { text: qsTr("📺  Pantalla"); sub: Stage.audienceVisible ? qsTr("para el público: abierta") : qsTr("para el público")
                       accent: Theme.cyan; active: Stage.audienceVisible; onClicked: Stage.audienceVisible = !Stage.audienceVisible }
                Tile { text: qsTr("🎹  MIDI"); sub: qsTr("controladores"); onClicked: root.openMidi() }
                Tile { text: i18n.current === "en" ? "🌐  Español" : "🌐  English"; sub: i18n.current === "en" ? "cambiar idioma" : "change language"
                       onClicked: i18n.cycle() }
                Tile { text: qsTr("🖥  Escritorio"); sub: qsTr("interfaz completa"); onClicked: uiPrefs.touch = false }
                Tile { text: updates.available ? qsTr("⬆  Jocker-MX ") + updates.latestVersion : qsTr("Jocker-MX")
                       sub: updates.available ? qsTr("versión nueva: toca para descargar") : (updates.checking ? qsTr("buscando…") : appVersion + qsTr(" · buscar actualizaciones"))
                       accent: Theme.green; active: updates.available
                       onClicked: updates.available ? updates.openDownload() : updates.check() }
            }
        }
        VideoPanel {}
        BroadcastPanel {}
        RadioPanel {}
        StreamPanel {}
        MicPanel {}
        RequestsPanel {}
        AssistantPanel {}
        RemotePanel {}
        LightsPanel {}
    }
}
