// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Controles de la cámara web: encender, cuál cámara, esquina, tamaño, forma, espejo y dónde se ve.
ColumnLayout {
    id: cc
    property int bh: uiPrefs.touch ? 40 : 26
    property int fs: uiPrefs.touch ? 14 : 11
    spacing: 6
    Component.onCompleted: camera.refreshDevices()

    component Label: Text { color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
    component Choice: JxButton { height: cc.bh; fontSize: cc.fs }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        JxButton {
            Layout.preferredWidth: uiPrefs.touch ? 190 : 150; Layout.preferredHeight: cc.bh + 4; fontSize: cc.fs + 1
            text: camera.enabled ? "📷  Apagar cámara" : "📷  Encender cámara"
            accent: Theme.red; active: camera.enabled; enabledLook: camera.supported
            onClicked: if (camera.supported) camera.enabled = !camera.enabled
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 11
            color: camera.errorText.length ? Theme.gold : (camera.active ? Theme.green : Theme.dim)
            text: !camera.supported ? "Esta versión no tiene cámara (sin Qt Multimedia)."
                : camera.errorText.length ? camera.errorText
                : camera.active ? "● " + camera.formatText
                : camera.enabled ? "Esperando imagen…"
                : camera.devices.length ? camera.devices.length + (camera.devices.length === 1 ? " cámara disponible" : " cámaras disponibles")
                : "No se encontró ninguna cámara"
        }
    }
    Label { text: "CÁMARA"; visible: camera.devices.length > 1 }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        visible: camera.devices.length > 1
        Repeater {
            model: camera.devices
            Choice { width: Math.min(220, Math.max(90, implicitWidth)); text: modelData; accent: Theme.cyan
                     active: camera.device === index; onClicked: camera.device = index }
        }
    }
    Label { text: "DÓNDE VA" }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: [{t: "↘  Abajo der.", p: 0}, {t: "↙  Abajo izq.", p: 1}, {t: "↗  Arriba der.", p: 2}, {t: "↖  Arriba izq.", p: 3}]
            Choice { width: uiPrefs.touch ? 120 : 96; text: modelData.t; accent: Theme.gold
                     active: !camera.fullscreen && camera.position === modelData.p
                     onClicked: { camera.fullscreen = false; camera.position = modelData.p } }
        }
        Choice { width: uiPrefs.touch ? 150 : 120; text: "⛶  Pantalla completa"; accent: Theme.gold
                 active: camera.fullscreen; onClicked: camera.fullscreen = !camera.fullscreen }
    }
    Label { text: "TAMAÑO Y FORMA" }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: [{t: "Chica", s: 20}, {t: "Mediana", s: 28}, {t: "Grande", s: 38}]
            Choice { width: uiPrefs.touch ? 84 : 68; text: modelData.t; accent: Theme.magenta
                     active: camera.sizePercent === modelData.s; onClicked: camera.sizePercent = modelData.s }
        }
        Item { width: 8; height: 1 }
        Choice { width: uiPrefs.touch ? 104 : 84; text: "Rectángulo"; accent: Theme.magenta; active: camera.shape === 0; onClicked: camera.shape = 0 }
        Choice { width: uiPrefs.touch ? 84 : 68; text: "Círculo"; accent: Theme.magenta; active: camera.shape === 1; onClicked: camera.shape = 1 }
        Choice { width: uiPrefs.touch ? 84 : 68; text: "Espejo"; accent: Theme.magenta; active: camera.mirror; onClicked: camera.mirror = !camera.mirror }
    }
    Label { text: "SE VE EN" }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        Choice { width: uiPrefs.touch ? 160 : 130; text: "📹  Video en vivo"; accent: Theme.green; active: camera.onStream; onClicked: camera.onStream = !camera.onStream }
        Choice { width: uiPrefs.touch ? 190 : 150; text: "📺  Pantalla del público"; accent: Theme.green; active: camera.onAudience; onClicked: camera.onAudience = !camera.onAudience }
    }
}
