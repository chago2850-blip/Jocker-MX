// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import JockerMX

// Tarjeta de sonido y latencia (se aplica al momento y se recuerda)
Popup {
    id: root
    width: 380; padding: 14
    modal: false; focus: true
    property string device: mixer.deviceName
    property int period: mixer.audioPeriod
    onOpened: { device = mixer.deviceName; period = mixer.audioPeriod }
    background: Rectangle { color: Theme.panel2; radius: Theme.controlRadius; border.color: Theme.gold }
    ColumnLayout {
        width: parent.width; spacing: 6
        Text { text: qsTr("SALIDA DE AUDIO"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
        ListView {
            Layout.fillWidth: true; Layout.preferredHeight: Math.min(contentHeight, 220); clip: true; spacing: 4
            model: mixer.audioDevices
            delegate: JxButton {
                required property string modelData
                width: ListView.view.width; height: 28; fontSize: 11; bold: false; elideText: true
                text: modelData; accent: Theme.cyan; active: root.device === modelData
                onClicked: root.device = modelData
            }
        }
        Text { visible: mixer.audioDevices.length === 0; text: qsTr("No se encontraron salidas de audio."); color: Theme.red; font.pixelSize: 11 }
        Text { text: qsTr("BLOQUE (LATENCIA)"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1; Layout.topMargin: 4 }
        RowLayout {
            Layout.fillWidth: true; spacing: 4
            Repeater {
                model: [128, 256, 512, 1024]
                JxButton { required property int modelData
                           Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 26; fontSize: 10
                           text: modelData + " · " + (1000 * modelData / Math.max(1, mixer.sampleRate)).toFixed(1) + " ms"
                           active: root.period === modelData; onClicked: root.period = modelData }
            }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 10
            text: qsTr("Menos latencia responde más rápido al scratch; si se oyen cortes o chasquidos, sube el bloque. Elige la tarjeta de tu controlador para usar sus audífonos (4 salidas).")
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            JxButton { Layout.fillWidth: true; Layout.preferredHeight: 30; text: qsTr("APLICAR"); accent: Theme.green
                       onClicked: { mixer.setAudioOutput(root.device, root.period); root.close() } }
            JxButton { Layout.preferredWidth: 90; Layout.preferredHeight: 30; text: qsTr("CERRAR"); bold: false; onClicked: root.close() }
        }
    }
}
