// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Layouts
import QtQuick.Controls

Rectangle {
    id: root
    signal openMidi()
    implicitHeight: 48
    color: Theme.bg2
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
    AudioSettings { id: audioPopup; x: root.width - width - 10; y: root.height + 4 }
    Component.onCompleted: if (startupPanel === "audio") { mixer.refreshAudioDevices(); audioPopup.open() }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12; anchors.rightMargin: 14
        spacing: 12
        Image { source: "qrc:/JockerMX/resources/logo-3d-256.png"; Layout.preferredWidth: 40; Layout.preferredHeight: 40; smooth: true; mipmap: true }
        Row {
            spacing: 0
            Text { text: qsTr("JOCKER"); color: Theme.gold; font.pixelSize: 20; font.weight: Font.Black; font.letterSpacing: 1 }
            Text { text: qsTr("-MX"); color: Theme.magenta; font.pixelSize: 20; font.weight: Font.Black; font.letterSpacing: 1 }
        }
        Text {   // versión: clic = buscar actualizaciones y opciones
            text: appVersion + (updates.available ? "  ⬆" : ""); color: updates.available ? Theme.green : (verMa.containsMouse ? Theme.dim : Theme.faint)
            font.pixelSize: 11; Layout.alignment: Qt.AlignBottom; Layout.bottomMargin: 12
            MouseArea { id: verMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: versionMenu.popup() }
            JxMenu {
                id: versionMenu
                JxMenuItem { text: updates.checking ? qsTr("Buscando…") : qsTr("⬆  Buscar actualizaciones"); enabled: !updates.checking; onTriggered: updates.check() }
                JxMenuItem { text: updates.status.length ? updates.status : qsTr("Versión ") + appVersion; enabled: false }
                JxMenuItem { text: qsTr("🔔  Avisar de versiones nuevas: ") + (updates.enabled ? qsTr("sí") : qsTr("no")); onTriggered: updates.enabled = !updates.enabled }
                JxMenuItem { text: qsTr("⬇  Descargar ") + updates.latestVersion; visible: updates.available; height: visible ? implicitHeight : 0; onTriggered: updates.openDownload() }
                JxMenuItem { text: qsTr("🐞  Ver el último reporte de fallo"); visible: crashes.hasReport; height: visible ? implicitHeight : 0; onTriggered: crashes.openFolder() }
            }
        }
        Item { Layout.fillWidth: true }

        Rectangle {     // Ableton Link
            visible: abletonLink.enabled
            Layout.preferredHeight: 28; Layout.preferredWidth: lkTxt.implicitWidth + 20
            radius: 6
            color: abletonLink.peers > 0 ? Qt.rgba(0.36, 0.78, 1, 0.16) : "transparent"
            border.color: Theme.cyan
            Text {
                id: lkTxt; anchors.centerIn: parent
                text: qsTr("🔗 LINK · ") + abletonLink.tempo.toFixed(1) + " · " + (abletonLink.mode === 0 ? qsTr("MANDO") : qsTr("SIGO"))
                      + (abletonLink.peers > 0 ? " · " + abletonLink.peers : "")
                color: Theme.cyan; font.pixelSize: 11; font.weight: Font.Black
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: linkMenu.popup() }
            JxMenu {
                id: linkMenu
                JxMenuItem { text: qsTr("Apps conectadas: ") + abletonLink.peers; enabled: false }
                JxMenuItem { text: (abletonLink.mode === 0 ? "● " : "○ ") + qsTr("Jocker-MX marca el tempo"); onTriggered: abletonLink.mode = 0 }
                JxMenuItem { text: (abletonLink.mode === 1 ? "● " : "○ ") + qsTr("Seguir a Link (decks con LOCK)"); onTriggered: abletonLink.mode = 1 }
                JxMenuItem { text: qsTr("Apagar Link"); onTriggered: abletonLink.enabled = false }
            }
        }
        Rectangle {     // Radio local
            visible: radio.running
            Layout.preferredHeight: 28; Layout.preferredWidth: rTxt.implicitWidth + 20
            radius: 6
            color: Qt.rgba(0.33, 0.88, 0.54, 0.15); border.color: Theme.green
            Text { id: rTxt; anchors.centerIn: parent; text: qsTr("📻 RADIO · ") + radio.listeners; color: Theme.green; font.pixelSize: 11; font.weight: Font.Black }
        }
        Rectangle {     // Pide-MX: peticiones del público esperando
            visible: requests.running
            Layout.preferredHeight: 28; Layout.preferredWidth: pTxt.implicitWidth + 20
            radius: 6
            color: requests.pendingCount > 0 ? Qt.rgba(1, 0.18, 0.55, 0.18) : "transparent"
            border.color: Theme.magenta
            Text { id: pTxt; anchors.centerIn: parent; text: qsTr("🙋 PIDE · ") + requests.pendingCount; color: Theme.magenta; font.pixelSize: 11; font.weight: Font.Black }
            ToolTip.visible: pMa.containsMouse && requests.lastText.length > 0
            ToolTip.text: "Última: " + requests.lastText
            MouseArea { id: pMa; anchors.fill: parent; hoverEnabled: true }
        }
        Rectangle {     // Micrófono (clic: abrir/cerrar)
            Layout.preferredHeight: 28; Layout.preferredWidth: micTxt.implicitWidth + 20
            radius: 6
            color: mic.on ? Qt.rgba(1, 0.25, 0.35, 0.15 + (mic.talking ? 0.25 : 0)) : (micMa.containsMouse ? Theme.panel2 : "transparent")
            border.color: mic.on ? Theme.red : Theme.border
            Text { id: micTxt; anchors.centerIn: parent; text: mic.on ? (mic.talking ? qsTr("🎤 HABLANDO") : qsTr("🎤 MIC ABIERTO")) : qsTr("🎤 MIC")
                   color: mic.on ? Theme.red : Theme.dim; font.pixelSize: 11; font.weight: Font.Black }
            MouseArea { id: micMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: mic.toggle() }
        }
        Rectangle {     // Video en vivo (YouTube, Facebook…)
            visible: stream.onAir
            Layout.preferredHeight: 28; Layout.preferredWidth: vTxt.implicitWidth + 20
            radius: 6
            readonly property bool live: stream.state === 2
            color: live ? Qt.rgba(1, 0.25, 0.35, 0.18) : "transparent"
            border.color: live ? Theme.red : Theme.gold
            Text { id: vTxt; anchors.centerIn: parent; text: stream.recordingOnly ? qsTr("⏺ GRABANDO VIDEO") : (parent.live ? qsTr("📹 VIDEO EN VIVO") : "📹 " + stream.stateText.toUpperCase())
                   color: parent.live ? Theme.red : Theme.gold; font.pixelSize: 11; font.weight: Font.Black }
        }
        Rectangle {     // Transmisión en vivo
            visible: broadcast.onAir
            Layout.preferredHeight: 28; Layout.preferredWidth: liveTxt.implicitWidth + 34
            radius: 6
            readonly property bool live: broadcast.state === 2
            color: live ? Qt.rgba(1, 0.25, 0.35, 0.18) : "transparent"
            border.color: live ? Theme.red : Theme.gold
            Rectangle {
                id: liveDot
                width: 10; height: 10; radius: 5
                anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                color: parent.live ? Theme.red : Theme.gold
                SequentialAnimation on opacity { running: broadcast.state === 2; loops: Animation.Infinite
                    NumberAnimation { to: 0.3; duration: 600 } NumberAnimation { to: 1; duration: 600 } }
            }
            Text {
                id: liveTxt
                anchors.left: liveDot.right; anchors.leftMargin: 7; anchors.verticalCenter: parent.verticalCenter
                text: parent.live ? qsTr("EN VIVO") : qsTr("RECONECTANDO")
                color: parent.live ? Theme.red : Theme.gold
                font.pixelSize: 11; font.weight: Font.Black
            }
        }
        Rectangle {     // Automix
            Layout.preferredHeight: 28; Layout.preferredWidth: amTxt.implicitWidth + 34
            radius: 6
            color: automix.enabled ? Qt.rgba(0.33, 0.88, 0.54, 0.15) : (amMa.containsMouse ? Theme.panel2 : "transparent")
            border.color: automix.enabled ? Theme.green : Theme.border
            Rectangle {
                id: amDot
                width: 10; height: 10; radius: 5
                anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                color: Theme.green; opacity: automix.enabled ? 1 : 0.35
            }
            Text {
                id: amTxt
                anchors.left: amDot.right; anchors.leftMargin: 7; anchors.verticalCenter: parent.verticalCenter
                text: !automix.enabled ? qsTr("AUTO") : (automix.mixing ? qsTr("AUTO · mezclando")
                      : (automix.secondsToMix > 0 && automix.nextTitle.length ? qsTr("AUTO · ") + Theme.formatTime(automix.secondsToMix).slice(0, 5) : qsTr("AUTO")))
                color: automix.enabled ? Theme.green : Theme.dim
                font.pixelSize: 11; font.weight: Font.Bold
            }
            MouseArea { id: amMa; anchors.fill: parent; hoverEnabled: true; onClicked: automix.toggle() }
        }
        Rectangle {     // Sandbox: ensayar en audífonos sin que lo oiga el público
            Layout.preferredHeight: 28; Layout.preferredWidth: sbTxt.implicitWidth + 34
            radius: 6
            color: sandbox.active ? Qt.rgba(0.36, 0.78, 1, 0.16) : (sbMa.containsMouse ? Theme.panel2 : "transparent")
            border.color: sandbox.active ? Theme.cyan : Theme.border
            Rectangle {
                id: sbDot
                width: 10; height: 10; radius: 3
                anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                color: Theme.cyan; opacity: sandbox.active ? 1 : 0.35
            }
            Text {
                id: sbTxt
                anchors.left: sbDot.right; anchors.leftMargin: 7; anchors.verticalCenter: parent.verticalCenter
                text: sandbox.active ? qsTr("SANDBOX · sólo audífonos ") + Theme.formatTime(sandbox.seconds).slice(0, 5) : qsTr("SANDBOX")
                color: sandbox.active ? Theme.cyan : Theme.dim
                font.pixelSize: 11; font.weight: Font.Bold
            }
            MouseArea { id: sbMa; anchors.fill: parent; hoverEnabled: true; onClicked: sandbox.toggle() }
            ToolTip.visible: sbMa.containsMouse
            ToolTip.delay: 600
            ToolTip.text: qsTr("Ensaya la próxima mezcla en audífonos: el público sigue oyendo la de ahora. Al salir, todo vuelve a como suena.")
        }
        Rectangle {     // Grabación
            Layout.preferredHeight: 28; Layout.preferredWidth: recTxt.implicitWidth + 34
            radius: 6
            color: recorder.recording ? Qt.rgba(1, 0.3, 0.37, 0.18) : (recMa.containsMouse ? Theme.panel2 : "transparent")
            border.color: recorder.recording ? Theme.red : Theme.border
            Rectangle {
                id: recDot
                width: 10; height: 10; radius: 5
                anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                color: Theme.red
                opacity: recorder.recording ? 1 : 0.45
                SequentialAnimation on opacity {
                    running: recorder.recording; loops: Animation.Infinite
                    NumberAnimation { to: 0.25; duration: 500 } NumberAnimation { to: 1; duration: 500 }
                }
            }
            Text {
                id: recTxt
                anchors.left: recDot.right; anchors.leftMargin: 7; anchors.verticalCenter: parent.verticalCenter
                text: recorder.recording ? (qsTr("REC  ") + Theme.formatTime(recorder.seconds).slice(0, 5) + (recorder.trackCount ? "  ·  " + recorder.trackCount + qsTr(" pistas") : "")) : qsTr("REC")
                color: recorder.recording ? Theme.red : Theme.dim
                font.pixelSize: 11; font.weight: Font.Bold
            }
            MouseArea { id: recMa; anchors.fill: parent; hoverEnabled: true; onClicked: recorder.toggle() }
        }
        Rectangle {     // Idioma: español / inglés
            Layout.preferredHeight: 28; Layout.preferredWidth: 40
            radius: 6
            color: lMa.containsMouse ? Theme.panel2 : "transparent"
            border.color: Theme.border
            Text { anchors.centerIn: parent; text: i18n.current === "en" ? "EN" : "ES"; color: Theme.dim; font.pixelSize: 11; font.weight: Font.Bold }
            MouseArea { id: lMa; anchors.fill: parent; hoverEnabled: true; onClicked: i18n.cycle() }
        }
        Rectangle {     // Cambiar a la interfaz táctil
            Layout.preferredHeight: 28; Layout.preferredWidth: tTxt.implicitWidth + 20
            radius: 6
            color: tMa.containsMouse ? Theme.panel2 : "transparent"
            border.color: Theme.border
            Text { id: tTxt; anchors.centerIn: parent; text: qsTr("📱 TÁCTIL"); color: Theme.dim; font.pixelSize: 11; font.weight: Font.Bold }
            MouseArea { id: tMa; anchors.fill: parent; hoverEnabled: true; onClicked: uiPrefs.touch = true }
        }
        Rectangle {     // MIDI: dispositivos y actividad
            id: midiBtn
            Layout.preferredHeight: 28; Layout.preferredWidth: midiTxt.implicitWidth + 30
            radius: 6
            color: midiMa.containsMouse ? Theme.panel2 : "transparent"
            border.color: midi.devices.length ? Theme.green : Theme.border
            Rectangle {
                id: led
                width: 8; height: 8; radius: 4
                anchors.left: parent.left; anchors.leftMargin: 9; anchors.verticalCenter: parent.verticalCenter
                color: Theme.green; opacity: 0.25
                Connections { target: midi; function onActivity() { flash.restart() } }
                SequentialAnimation { id: flash
                    PropertyAction { target: led; property: "opacity"; value: 1 }
                    NumberAnimation { target: led; property: "opacity"; to: 0.25; duration: 250 } }
            }
            Text { id: midiTxt; anchors.left: led.right; anchors.leftMargin: 7; anchors.verticalCenter: parent.verticalCenter
                   text: qsTr("MIDI") + (midi.devices.length ? " · " + midi.devices.length : ""); color: midi.devices.length ? Theme.green : Theme.dim
                   font.pixelSize: 11; font.weight: Font.Bold }
            MouseArea { id: midiMa; anchors.fill: parent; hoverEnabled: true; onClicked: root.openMidi() }
        }
        Rectangle {
            visible: mixer.noAudioDevice
            radius: 6; color: Qt.rgba(1, 0.3, 0.37, 0.15); border.color: Theme.red
            Layout.preferredHeight: 26; Layout.preferredWidth: noDev.implicitWidth + 20
            Text { id: noDev; anchors.centerIn: parent; text: qsTr("Sin dispositivo de audio"); color: Theme.red; font.pixelSize: 11; font.weight: Font.DemiBold }
        }
        Text {     // clic = elegir la tarjeta de sonido y la latencia
            id: audioInfo
            text: "🔊 " + (mixer.noAudioDevice ? "" : mixer.backend + " · ") + (mixer.sampleRate / 1000).toFixed(1) + qsTr(" kHz · ") + mixer.latencyMs.toFixed(1) + qsTr(" ms · ") + mixer.outputChannels + qsTr(" canales") + (mixer.headphonesAvailable ? " · 🎧" : "")
            color: audioMa.containsMouse ? Theme.text : Theme.dim; font.pixelSize: 11
            MouseArea { id: audioMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: { mixer.refreshAudioDevices(); audioPopup.open() } }
        }
        Rectangle { width: 1; Layout.preferredHeight: 24; color: Theme.border }
        Column {     // VU maestro horizontal compacto
            spacing: 3
            Repeater {
                model: 2
                Item {
                    width: 120; height: 6
                    readonly property real lvl: index === 0 ? mixer.levelL : mixer.levelR
                    readonly property real db: lvl > 0.00001 ? 20 * Math.log(lvl) / Math.LN10 : -90
                    Rectangle { anchors.fill: parent; radius: 3; color: Theme.raised }
                    Rectangle {
                        height: parent.height; radius: 3
                        width: parent.width * Math.max(0, Math.min(1, (parent.db + 48) / 48))
                        gradient: Gradient { orientation: Gradient.Horizontal
                            GradientStop { position: 0; color: Theme.green } GradientStop { position: 0.8; color: Theme.gold } GradientStop { position: 1; color: Theme.red } }
                    }
                }
            }
        }
        Text {
            id: clock
            color: Theme.text; font.pixelSize: 15; font.weight: Font.DemiBold
            Timer { interval: 1000; running: true; repeat: true; triggeredOnStart: true
                    onTriggered: clock.text = Qt.formatTime(new Date(), "hh:mm") }
        }
    }
}
