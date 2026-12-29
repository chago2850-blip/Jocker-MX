// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import JockerMX

// Micrófono del DJ: abrir, voz y talkover (la música baja mientras hablas). Atajo: Ctrl+T.
JxPanel {
    id: root
    readonly property bool narrow: width < 700
    readonly property int bh: uiPrefs.touch ? 40 : 26
    readonly property int fs: uiPrefs.touch ? 14 : 11
    Component.onCompleted: mic.refreshDevices()

    component Label: Text { color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
    component Choice: JxButton { height: root.bh; fontSize: root.fs }
    component Meter: Column {
        property string name: ""
        property real value: 0
        property color tint: Theme.green
        spacing: 3
        Rectangle {
            width: parent.width; height: 10; radius: Theme.controlRadius; color: Theme.bg2; border.color: Theme.border
            Rectangle { width: parent.width * Math.max(0, Math.min(1, parent.parent.value)); height: parent.height; radius: Theme.controlRadius; color: parent.parent.tint }
        }
        Text { text: parent.name; color: Theme.faint; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 1 }
    }
    function db(v) { return v > 0.0001 ? 20 * Math.log(v) / Math.LN10 : -80 }
    function meter(v) { return Math.max(0, (db(v) + 60) / 60) }   // -60..0 dB → 0..1

    GridLayout {
        anchors.fill: parent
        anchors.margins: 10
        columns: root.narrow ? 1 : 3
        rowSpacing: 10
        columnSpacing: 14

        // ---------- Botón grande y medidores
        ColumnLayout {
            Layout.preferredWidth: root.narrow ? -1 : 230
            Layout.fillWidth: root.narrow
            Layout.alignment: Qt.AlignTop
            spacing: 8
            Rectangle {
                id: big
                Layout.alignment: Qt.AlignHCenter
                width: uiPrefs.touch ? 130 : 84; height: width; radius: width / 2
                color: mic.on ? Qt.rgba(1, 0.25, 0.35, 0.25 + 0.5 * root.meter(mic.level)) : Theme.panel2
                border.color: mic.on ? Theme.red : Theme.border
                border.width: mic.talking ? 4 : 2
                Behavior on color { ColorAnimation { duration: 80 } }
                Column {
                    anchors.centerIn: parent
                    spacing: 2
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: "🎤"; color: mic.on ? Theme.red : Theme.text; font.pixelSize: big.width * 0.32 }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: mic.on ? (mic.talking ? qsTr("HABLANDO") : qsTr("ABIERTO")) : qsTr("MIC")
                           color: mic.on ? Theme.red : Theme.text; font.pixelSize: 13; font.weight: Font.Black; font.letterSpacing: 1.5 }
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: mic.toggle() }
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                font.pixelSize: 11
                color: mic.errorText.length ? Theme.gold : Theme.dim
                text: mic.errorText.length ? mic.errorText : (mic.on ? mic.deviceName : qsTr("Toca para abrir el micrófono · Ctrl+T"))
            }
            Meter { Layout.fillWidth: true; name: "ENTRADA"; value: root.meter(mic.inputLevel); tint: Theme.cyan }
            Meter { Layout.fillWidth: true; name: "VOZ (PROCESADA)"; value: root.meter(mic.level); tint: mic.level > 0.9 ? Theme.red : Theme.green }
            Meter { Layout.fillWidth: true; name: "MÚSICA (TALKOVER)"; value: mic.duck; tint: Theme.gold }
        }

        Rectangle { visible: !root.narrow; Layout.fillHeight: true; width: 1; color: Theme.border }

        // ---------- Ajustes
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: form.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 6 }
            ColumnLayout {
                id: form
                width: parent.width - 10
                spacing: 6
                Label { text: qsTr("ENTRADA DE AUDIO"); visible: mic.devices.length > 0 }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    visible: mic.devices.length > 0
                    Choice { width: 120; text: qsTr("La del sistema"); accent: Theme.cyan; active: mic.device < 0; onClicked: mic.device = -1 }
                    Repeater {
                        model: mic.devices
                        Choice { width: Math.min(260, Math.max(120, modelData.length * 7 + 20)); text: modelData; elideText: true; accent: Theme.cyan
                                 active: mic.device === index; onClicked: mic.device = index }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 14
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("GANANCIA  ") + (mic.gainDb >= 0 ? "+" : "") + mic.gainDb.toFixed(0) + qsTr(" dB") }
                        TouchFader { Layout.fillWidth: true; Layout.preferredHeight: root.bh + 6; vertical: false; from: -12; to: 24; defaultValue: 0
                                     value: mic.gainDb; accent: Theme.cyan; onMoved: function(v) { mic.gainDb = Math.round(v) } }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("VOLUMEN EN LA MEZCLA  ") + Math.round(mic.volume * 100) + " %" }
                        TouchFader { Layout.fillWidth: true; Layout.preferredHeight: root.bh + 6; vertical: false; from: 0; to: 1.5; defaultValue: 1
                                     value: mic.volume; accent: Theme.green; onMoved: function(v) { mic.volume = v } }
                    }
                }
                Label { text: qsTr("VOZ") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    Choice { width: uiPrefs.touch ? 150 : 120; text: qsTr("Quitar graves"); accent: Theme.magenta; active: mic.lowCut; onClicked: mic.lowCut = !mic.lowCut }
                    Choice { width: uiPrefs.touch ? 150 : 120; text: qsTr("Quitar ruido"); accent: Theme.magenta; active: mic.gate; onClicked: mic.gate = !mic.gate }
                    Choice { width: uiPrefs.touch ? 150 : 120; text: qsTr("Compresor"); accent: Theme.magenta; active: mic.compressor; onClicked: mic.compressor = !mic.compressor }
                    Choice { width: uiPrefs.touch ? 150 : 120; text: qsTr("Eco de MC"); accent: Theme.magenta; active: mic.echo; onClicked: mic.echo = !mic.echo }
                }
                Label { text: qsTr("TALKOVER: LA MÚSICA BAJA") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: ["No", qsTr("Cuando hablo"), qsTr("Siempre (mic abierto)")]
                        Choice { width: index === 2 ? (uiPrefs.touch ? 200 : 150) : (uiPrefs.touch ? 140 : 104); text: modelData; accent: Theme.gold
                                 active: mic.talkover === index; onClicked: mic.talkover = index }
                    }
                    Item { width: 10; height: 1 }
                    Repeater {
                        model: [-6, -12, -18, -24]
                        Choice { width: uiPrefs.touch ? 70 : 54; text: modelData + qsTr(" dB"); accent: Theme.gold; enabledLook: mic.talkover !== 0
                                 active: Math.round(mic.duckDb) === modelData; onClicked: mic.duckDb = modelData }
                    }
                }
                Label { text: qsTr("SE OYE EN") }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    Choice { width: uiPrefs.touch ? 170 : 130; text: qsTr("🔊  Bocinas del lugar"); accent: Theme.green; active: mic.toSpeakers; onClicked: mic.toSpeakers = !mic.toSpeakers }
                    Choice { width: uiPrefs.touch ? 230 : 180; text: qsTr("📡  Transmisión y grabación"); accent: Theme.green; active: mic.toStream; onClicked: mic.toStream = !mic.toStream }
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.faint; font.pixelSize: 10
                    text: qsTr("Con «Cuando hablo», la música baja en cuanto empiezas a hablar y vuelve suave medio segundo después de callar. ")
                        + qsTr("Si el micrófono está en el mismo lugar que las bocinas y se acopla (pitido), quita «Bocinas del lugar»: ")
                        + qsTr("tu voz seguirá en la transmisión, la radio y la grabación. Usa audífonos para escucharte.")
                }
            }
        }
    }
}
