// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Control remoto: maneja los decks, el mezclador, el Automix y el sampler desde el celular o una tableta,
// por la Wi-Fi del lugar y sin instalar nada. Se entra escaneando el QR (lleva el PIN).
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border
    readonly property bool wide: width > 640

    GridLayout {
        anchors.fill: parent
        anchors.margins: 10
        columns: root.wide ? 2 : 1
        columnSpacing: 14; rowSpacing: 10

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: root.wide
            spacing: 6
            TouchButton {
                Layout.fillWidth: true; Layout.preferredHeight: 50
                text: remote.running ? qsTr("📱  CONTROL REMOTO ENCENDIDO") : qsTr("📱  ENCENDER CONTROL REMOTO")
                sub: remote.running ? (remote.clients === 1 ? qsTr("1 celular conectado") : remote.clients + qsTr(" celulares conectados"))
                                    : qsTr("maneja Jocker-MX desde tu celular o tableta")
                fontSize: 15; accent: Theme.cyan; active: remote.running
                onClicked: remote.toggle()
            }
            Text { Layout.fillWidth: true; visible: remote.errorText.length > 0; text: remote.errorText; wrapMode: Text.WordWrap
                   color: Theme.gold; font.pixelSize: 12 }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                ColumnLayout {
                    spacing: 0
                    Text { text: qsTr("PIN"); color: Theme.faint; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 1 }
                    Text { text: remote.pin; color: Theme.gold; font.pixelSize: 26; font.weight: Font.Black; font.letterSpacing: 6 }
                }
                JxButton { Layout.preferredHeight: 26; Layout.preferredWidth: 110; fontSize: 10; text: qsTr("🔄 PIN NUEVO"); onClicked: remote.newPin() }
                Item { Layout.fillWidth: true }
                JxField { Layout.preferredWidth: 70; label: qsTr("PUERTO"); text: remote.port; numeric: true; enabledField: !remote.running
                          onEdited: function(v) { remote.port = parseInt(v) || 8092 } }
            }
            JxButton { Layout.fillWidth: true; Layout.preferredHeight: 26; fontSize: 10
                       text: qsTr("⏻ ENCENDER AL ABRIR JOCKER-MX: ") + (remote.autoStart ? qsTr("SÍ") : qsTr("NO"))
                       active: remote.autoStart; accent: Theme.cyan; onClicked: remote.autoStart = !remote.autoStart }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
                text: qsTr("En la misma Wi-Fi, escanea el código con la cámara del celular: abre una página con play, cue, sync, hot cues, loops, volumen, tempo, crossfader, Automix, grabación y sampler. ")
                      + qsTr("Quien no tenga el PIN no puede controlar nada; cámbialo si lo compartiste. Si no abre, permite el puerto ") + remote.port + qsTr(" en el cortafuegos.")
            }
            Text { Layout.fillWidth: true; visible: remote.running && remote.lastCommand.length > 0; color: Theme.dim; font.pixelSize: 11
                   text: qsTr("Última orden: ") + remote.lastCommand }
            Item { Layout.fillHeight: true; visible: root.wide }
        }

        ColumnLayout {
            Layout.preferredWidth: root.wide ? Math.min(root.height - 44, 240) : -1
            Layout.fillWidth: !root.wide
            spacing: 4
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: root.wide ? parent.width : 200
                Layout.preferredHeight: Layout.preferredWidth
                radius: 12
                color: remote.running ? "white" : Theme.bg2
                border.color: remote.running ? Theme.cyan : Theme.border
                QrItem { anchors.fill: parent; anchors.margins: 6; visible: remote.running; text: remote.url }
                Text { anchors.centerIn: parent; visible: !remote.running; horizontalAlignment: Text.AlignHCenter
                       text: qsTr("📱\nEnciende el control\npara ver el código"); color: Theme.faint; font.pixelSize: 12 }
            }
            Repeater {
                model: remote.urls
                TextEdit { Layout.alignment: Qt.AlignHCenter; readOnly: true; selectByMouse: true; text: modelData
                           color: index === 0 ? Theme.gold : Theme.dim; font.pixelSize: index === 0 ? 14 : 11; font.weight: Font.Bold }
            }
            Item { Layout.fillHeight: true; visible: root.wide }
        }
    }
}
