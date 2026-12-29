// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Layouts
import QtQuick.Dialogs

// Sampler de 8 pads: clic = disparar; modo ONE / LOOP / HOLD; carga de sonidos propios (clic derecho o arrastrar).
JxPanel {
    id: root

    property int loadSlot: -1
    readonly property var modeNames: ["ONE", "LOOP", "HOLD"]
    readonly property var padColors: ["#ff4d5e", "#ff9a3c", "#f5b942", "#55e08a", "#3fe0ff", "#5a6eff", "#be5aff", "#ff2d8c"]

    FileDialog {
        id: fileDialog
        title: qsTr("Elige un sonido para el pad")
        nameFilters: ["Audio (*.wav *.mp3 *.flac *.ogg)", "Todos (*)"]
        onAccepted: sampler.loadFile(root.loadSlot, selectedFile.toString())
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 14

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 4000
            columns: 4
            rowSpacing: 10; columnSpacing: 10
            Repeater {
                model: 8
                Rectangle {
                    id: pad
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 100
                    Layout.preferredHeight: 60
                    radius: Theme.panelRadius
                    readonly property color c: root.padColors[index]
                    readonly property bool on: sampler.playing[index] === true
                    readonly property bool lit: padArea.pressed || on
                    border.color: lit ? Qt.lighter(c, 1.2) : Theme.edge
                    gradient: Gradient {   // goma con el color por debajo
                        GradientStop { position: 0; color: Qt.tint("#424548", Qt.rgba(pad.c.r, pad.c.g, pad.c.b, pad.lit ? 0.62 : 0.10)) }
                        GradientStop { position: 1; color: Qt.tint("#2c2e30", Qt.rgba(pad.c.r, pad.c.g, pad.c.b, pad.lit ? 0.45 : 0.14)) }
                    }
                    Rectangle { x: pad.radius; y: 1; width: pad.width - 2 * pad.radius; height: 1; color: Theme.glint }
                    Rectangle {   // piloto del color del pad
                        visible: !pad.on
                        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 6
                        height: 3; radius: 2; color: pad.c; opacity: 0.55
                    }

                    Rectangle {    // progreso
                        visible: pad.on
                        anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 6
                        height: 3; radius: 2
                        width: (parent.width - 12) * (sampler.progress[index] || 0)
                        color: Qt.lighter(pad.c, 1.3)
                    }
                    Column {
                        anchors.centerIn: parent
                        spacing: 2
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: index + 1; color: Qt.lighter(pad.c, 1.2); font.pixelSize: 11; font.weight: Font.Black }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: sampler.names[index] || "—"; color: Theme.text; font.pixelSize: 14; font.weight: Font.Bold }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; visible: sampler.custom[index] === true; text: qsTr("propio"); color: Theme.faint; font.pixelSize: 9 }
                    }
                    DropArea {
                        anchors.fill: parent
                        onDropped: function(drop) {
                            if (drop.hasUrls && drop.urls.length) sampler.loadFile(index, drop.urls[0].toString())
                            else if (drop.hasText) sampler.loadFile(index, drop.text)
                        }
                    }
                    MouseArea {
                        id: padArea
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onPressed: function(m) { if (m.button === Qt.LeftButton) sampler.press(index) }
                        onReleased: function(m) { if (m.button === Qt.LeftButton) sampler.release(index) }
                        onClicked: function(m) { if (m.button === Qt.RightButton) { root.loadSlot = index; fileDialog.open() } }
                    }
                    Row {   // modo y restaurar
                        anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 6
                        spacing: 4
                        JxButton { width: 46; height: 20; fontSize: 9; text: root.modeNames[sampler.modes[index] || 0]
                                   accent: pad.c; active: (sampler.modes[index] || 0) !== 0; onClicked: sampler.cycleMode(index) }
                        JxButton { visible: sampler.custom[index] === true; width: 20; height: 20; fontSize: 9; text: "↺"; onClicked: sampler.resetSlot(index) }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.preferredWidth: 170
            Layout.maximumWidth: 170
            Layout.fillHeight: true
            spacing: 5
            Text { text: qsTr("SAMPLER"); color: Theme.gold; font.pixelSize: 11; font.weight: Font.Black; font.letterSpacing: 1.5 }
            Knob { Layout.alignment: Qt.AlignHCenter; label: qsTr("VOLUMEN"); from: 0; to: 1; defaultValue: 0.8; bipolar: false
                   accent: Theme.gold; size: 38; value: sampler.volume; onMoved: function(v) { sampler.volume = v } }
            JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; text: qsTr("🎧  Audífonos"); accent: Theme.orange; active: sampler.pfl; onClicked: sampler.pfl = !sampler.pfl }
            JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; text: qsTr("■  Detener todo"); accent: Theme.red; onClicked: sampler.stopAll() }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: sampler.error.length ? sampler.error : qsTr("Clic derecho en un pad o arrastra un archivo para usar tu propio sonido. Teclas Z X C V B N M ,")
                color: sampler.error.length ? Theme.red : Theme.faint
                font.pixelSize: 10
            }
            Item { Layout.fillHeight: true }
        }
    }
}
