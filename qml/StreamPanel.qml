// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Controls
import QtQuick.Layouts

// Video en vivo: YouTube, Facebook, Twitch o cualquier servidor RTMP.
// Sale lo mismo que ve el público (karaoke, video con su efecto, visuales o espera) con la mezcla.
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border
    readonly property bool narrow: width < 700
    readonly property bool live: stream.state === 2
    readonly property bool locked: stream.onAir
    readonly property int bh: uiPrefs.touch ? 40 : 26
    readonly property int fs: uiPrefs.touch ? 14 : 11

    function hms(s) {
        s = Math.floor(s)
        const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), x = s % 60
        return (h > 0 ? h + ":" : "") + (m < 10 && h > 0 ? "0" : "") + m + ":" + (x < 10 ? "0" : "") + x
    }

    GridLayout {
        anchors.fill: parent
        anchors.margins: 10
        columns: root.narrow ? 1 : 4
        rowSpacing: 10
        columnSpacing: 12

        // ---------- Configuración
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: root.narrow ? root.height * 0.5 : -1
            clip: true
            contentHeight: form.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 6 }
            ColumnLayout {
                id: form
                width: parent.width - 10
                spacing: 8
                Text { text: qsTr("PLATAFORMA"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.5 }
                Row {
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: stream.serviceNames
                        JxButton { width: (form.width - 12) / 4; height: root.bh; fontSize: root.fs; text: modelData; accent: Theme.red
                                   active: stream.service === index; enabledLook: !root.locked
                                   onClicked: if (!root.locked) stream.service = index }
                    }
                }
                JxField { Layout.fillWidth: true; label: qsTr("SERVIDOR (URL RTMP O SRT)"); text: stream.server; placeholder: "rtmp://servidor/app"
                          enabledField: !root.locked; onEdited: function(v) { stream.server = v } }
                JxField { Layout.fillWidth: true; label: qsTr("CLAVE DE TRANSMISIÓN"); text: stream.streamKey; password: true
                          placeholder: "xxxx-xxxx-xxxx-xxxx"; enabledField: !root.locked; onEdited: function(v) { stream.streamKey = v } }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 11; text: stream.keyHelp }
                Text { text: qsTr("CALIDAD"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.5 }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: stream.qualityNames
                        JxButton { width: uiPrefs.touch ? 70 : 62; height: root.bh; fontSize: root.fs; text: modelData; accent: Theme.gold
                                   active: stream.quality === index; enabledLook: !root.locked
                                   onClicked: if (!root.locked) stream.quality = index }
                    }
                    Item { width: 10; height: 1 }
                    Repeater {
                        model: [24, 30, 60]
                        JxButton { width: uiPrefs.touch ? 72 : 54; height: root.bh; fontSize: root.fs; text: modelData + qsTr(" cps"); accent: Theme.gold
                                   active: stream.fps === modelData; enabledLook: !root.locked
                                   onClicked: if (!root.locked) stream.fps = modelData }
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    JxField { width: 130; label: qsTr("VIDEO (KBPS)"); text: stream.videoKbps; numeric: true
                              enabledField: !root.locked; onEdited: function(v) { stream.videoKbps = parseInt(v) || 3000 } }
                    Column {
                        spacing: 3
                        Text { text: qsTr("AUDIO AAC (KBPS)"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                        Row {
                            spacing: 4
                            Repeater {
                                model: [128, 160, 192, 256]
                                JxButton { width: uiPrefs.touch ? 54 : 46; height: root.bh; fontSize: root.fs; text: modelData; accent: Theme.magenta
                                           active: stream.audioKbps === modelData; enabledLook: !root.locked
                                           onClicked: if (!root.locked) stream.audioKbps = modelData }
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle {
                        width: 30; height: 16; radius: 8
                        color: stream.saveCopy ? Qt.rgba(0.96, 0.73, 0.26, 0.35) : Theme.bg2; border.color: stream.saveCopy ? Theme.gold : Theme.border
                        Rectangle { width: 12; height: 12; radius: 6; y: 2; x: stream.saveCopy ? 16 : 2; color: stream.saveCopy ? Theme.gold : Theme.faint }
                        MouseArea { anchors.fill: parent; anchors.margins: -6; cursorShape: Qt.PointingHandCursor
                                    onClicked: if (!root.locked) stream.saveCopy = !stream.saveCopy }
                    }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Guardar también una copia en el equipo (.mp4, en la carpeta de grabaciones)")
                           color: Theme.text; font.pixelSize: 12 }
                }
                Rectangle { Layout.fillWidth: true; Layout.topMargin: 4; height: 1; color: Theme.border }
                CameraControls { Layout.fillWidth: true; bh: root.bh; fs: root.fs }
                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.faint; font.pixelSize: 10
                    text: qsTr("Sale lo mismo que la pantalla del público: karaoke, mezcla de video (con su efecto), visuales o la pantalla de espera, ")
                        + qsTr("con la canción y tu nombre de DJ (pestaña Video). Video H.264 y audio AAC; cuadro clave cada 2 s, como piden las plataformas. ")
                        + qsTr("Si la red no da abasto, se saltan cuadros de video para que el audio nunca se corte.")
                }
            }
        }

        Rectangle { visible: !root.narrow; Layout.fillHeight: true; width: 1; color: Theme.border }

        // ---------- Vista previa
        Rectangle {
            readonly property real availH: root.narrow ? (root.width - 20) * 9 / 16 : root.height - 20
            Layout.preferredWidth: root.narrow ? -1 : Math.min(availH * 16 / 9, root.width * 0.34)
            Layout.fillWidth: root.narrow
            Layout.preferredHeight: (root.narrow ? root.width - 20 : Layout.preferredWidth) * 9 / 16
            Layout.alignment: Qt.AlignTop
            radius: 8
            color: "black"
            border.color: root.live ? Theme.red : Theme.border
            border.width: root.live ? 2 : 1
            clip: true
            StreamPreviewItem { anchors.fill: parent; anchors.margins: 2; source: stream }
            Rectangle {
                x: 8; y: 8; width: badge.implicitWidth + 14; height: 20; radius: 4
                color: root.live ? Theme.red : Qt.rgba(0, 0, 0, 0.6)
                Text { id: badge; anchors.centerIn: parent; text: stream.recordingOnly ? qsTr("● GRABANDO") : (root.live ? qsTr("● EN VIVO") : qsTr("VISTA PREVIA"))
                       color: "white"; font.pixelSize: 10; font.weight: Font.Black; font.letterSpacing: 1 }
            }
        }

        // ---------- Estado
        ColumnLayout {
            Layout.preferredWidth: root.narrow ? -1 : 250
            Layout.maximumWidth: root.narrow ? 100000 : 250
            Layout.fillWidth: root.narrow
            Layout.fillHeight: true
            spacing: 6
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: uiPrefs.touch ? 60 : 50
                radius: 10
                color: stream.onAir ? Qt.rgba(1, 0.25, 0.35, root.live ? 0.22 : 0.10) : Theme.panel2
                border.color: stream.onAir ? Theme.red : Theme.border
                border.width: root.live ? 2 : 1
                Row {
                    anchors.centerIn: parent
                    spacing: 10
                    Rectangle {
                        width: 14; height: 14; radius: 7; anchors.verticalCenter: parent.verticalCenter
                        color: root.live ? Theme.red : (stream.onAir ? Theme.gold : Theme.faint)
                        SequentialAnimation on opacity { running: root.live; loops: Animation.Infinite
                            NumberAnimation { to: 0.35; duration: 600 } NumberAnimation { to: 1; duration: 600 } }
                    }
                    Text { text: stream.onAir ? (stream.recordingOnly ? qsTr("DETENER GRABACIÓN") : qsTr("DETENER")) : qsTr("📹  TRANSMITIR VIDEO"); color: stream.onAir ? Theme.red : Theme.text
                           font.pixelSize: 17; font.weight: Font.Black; font.letterSpacing: 1.5 }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: stream.toggle() }
            }
            JxButton {
                Layout.fillWidth: true; Layout.preferredHeight: uiPrefs.touch ? 44 : 30
                visible: !stream.onAir
                text: stream.recordingOnly ? qsTr("■  DETENER GRABACIÓN DE VIDEO") : qsTr("⏺  SÓLO GRABAR VIDEO (MP4, sin internet)")
                accent: Theme.red; active: stream.recordingOnly; fontSize: 11
                onClicked: stream.toggleRecording()
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: stream.stateText; color: root.live ? Theme.red : (stream.onAir ? Theme.gold : Theme.dim); font.pixelSize: 15; font.weight: Font.Black }
            }
            Text { text: stream.resolutionText; color: Theme.faint; font.pixelSize: 11 }
            Text { Layout.fillWidth: true; visible: stream.errorText.length > 0; text: stream.errorText; wrapMode: Text.WordWrap
                   color: Theme.gold; font.pixelSize: 12 }
            GridLayout {
                columns: root.narrow ? 4 : 2
                columnSpacing: 12
                rowSpacing: 4
                visible: stream.onAir
                Text { text: qsTr("Tiempo"); color: Theme.faint; font.pixelSize: 11 }
                Text { text: root.hms(stream.seconds); color: Theme.text; font.pixelSize: 13; font.family: "monospace" }
                Text { visible: !stream.recordingOnly; text: qsTr("Enviando"); color: Theme.faint; font.pixelSize: 11 }
                Text { visible: !stream.recordingOnly; text: stream.kbps.toFixed(0) + qsTr(" kbps"); color: Theme.text; font.pixelSize: 13; font.family: "monospace" }
                Text { text: qsTr("Cuadros/s"); color: Theme.faint; font.pixelSize: 11 }
                Text { text: stream.outFps.toFixed(1); color: stream.outFps < stream.fps * 0.8 && root.live ? Theme.gold : Theme.text
                       font.pixelSize: 13; font.family: "monospace" }
                Text { text: qsTr("Saltados"); color: Theme.faint; font.pixelSize: 11 }
                Text { text: stream.dropped; color: stream.dropped ? Theme.gold : Theme.text; font.pixelSize: 13; font.family: "monospace" }
                Text { text: qsTr("Codificar"); color: Theme.faint; font.pixelSize: 11 }
                Text { text: stream.encodeMs.toFixed(1) + " ms"; color: Theme.text; font.pixelSize: 13; font.family: "monospace" }
                Text { visible: !stream.recordingOnly; text: qsTr("Reconexiones"); color: Theme.faint; font.pixelSize: 11 }
                Text { visible: !stream.recordingOnly; text: stream.reconnects; color: stream.reconnects ? Theme.gold : Theme.text; font.pixelSize: 13; font.family: "monospace" }
            }
            Text { Layout.fillWidth: true; visible: stream.onAir && stream.recordPath.length > 0; elide: Text.ElideMiddle
                   text: "💾  " + stream.recordPath; color: Theme.cyan; font.pixelSize: 11 }
            Item { Layout.fillHeight: true }
        }
    }
}
