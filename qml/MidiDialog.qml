// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Ajustes de controladores MIDI: dispositivos, MIDI learn por acción y sensibilidad del plato.
Popup {
    id: root
    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 80 : 900, 900)
    height: Math.min(parent ? parent.height - 80 : 700, 720)
    padding: 0
    onClosed: midi.cancelLearn()
    property int tab: 0     // 0 MIDI, 1 DVS

    FileDialog { id: importDialog; title: qsTr("Importar mapeo MIDI"); nameFilters: ["Mapeo de Jocker-MX (*.json)"]
                 onAccepted: midi.importMapping(selectedFile.toString()) }
    FileDialog { id: exportDialog; title: qsTr("Exportar mapeo MIDI"); fileMode: FileDialog.SaveFile; nameFilters: ["Mapeo de Jocker-MX (*.json)"]
                 onAccepted: midi.exportMapping(selectedFile.toString()) }

    background: Rectangle { color: Theme.panel; radius: Theme.panelRadius; border.color: Theme.gold; border.width: 1 }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTr("🎛  Controladores"); color: Theme.text; font.pixelSize: 20; font.weight: Font.Bold }
            Item { width: 16 }
            JxButton { text: qsTr("MIDI"); Layout.preferredWidth: 90; active: root.tab === 0; accent: Theme.gold; onClicked: root.tab = 0 }
            JxButton { text: qsTr("💿 VINILOS DE CONTROL (DVS)"); Layout.preferredWidth: 220; active: root.tab === 1; accent: Theme.cyan; onClicked: root.tab = 1 }
            Item { Layout.fillWidth: true }
            JxButton { text: qsTr("Cerrar"); Layout.preferredWidth: 90; onClicked: root.close() }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1; Layout.minimumWidth: 0     // manda el ancho del cuadro, no el del contenido
            Layout.fillHeight: true
            currentIndex: root.tab
            ColumnLayout {
            spacing: 12
        // Dispositivos y actividad
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: devCol.implicitHeight + 20
            radius: Theme.controlRadius; color: Theme.bg2; border.color: Theme.border
            ColumnLayout {
                id: devCol
                anchors.fill: parent; anchors.margins: 10
                spacing: 4
                Text { text: qsTr("DISPOSITIVOS CONECTADOS"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Text {
                    Layout.fillWidth: true
                    text: midi.devices.length ? midi.devices.join("   ·   ") : qsTr("Ningún dispositivo MIDI detectado. Conecta tu controlador por USB; aparecerá aquí en unos segundos.")
                    color: midi.devices.length ? Theme.green : Theme.dim; font.pixelSize: 13; wrapMode: Text.WordWrap
                }
                RowLayout {
                    spacing: 8
                    Text { text: qsTr("Último mensaje:"); color: Theme.faint; font.pixelSize: 12 }
                    Text { id: last; text: midi.lastMessage.length ? midi.lastMessage : "—"; color: Theme.gold; font.pixelSize: 12; font.family: "monospace" }
                    Item { width: 20 }
                    Text { text: qsTr("Pasos por vuelta del plato:"); color: Theme.faint; font.pixelSize: 12 }
                    JxButton { text: "−"; Layout.preferredWidth: 28; Layout.preferredHeight: 22; onClicked: midi.ticksPerTurn = Math.round(midi.ticksPerTurn / 1.25) }
                    Text { text: midi.ticksPerTurn; color: Theme.text; font.pixelSize: 12 }
                    JxButton { text: "+"; Layout.preferredWidth: 28; Layout.preferredHeight: 22; onClicked: midi.ticksPerTurn = Math.round(midi.ticksPerTurn * 1.25) }
                }
            }
        }

        // Controladores HID: sus controles se aprenden igual que los MIDI («HID 1 · botón 5»)
        Rectangle {
            Layout.fillWidth: true
            visible: hid.available
            Layout.preferredHeight: hidCol.implicitHeight + 16
            radius: Theme.controlRadius; color: Theme.bg2; border.color: Theme.border
            ColumnLayout {
                id: hidCol
                anchors.fill: parent; anchors.margins: 8
                spacing: 4
                RowLayout {
                    Text { text: qsTr("EQUIPOS HID"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                    Text { Layout.fillWidth: true; text: qsTr("Controladores que no usan MIDI. Mueve un control mientras «Aprender» espera, como con MIDI. Teclados y ratones no aparecen."); color: Theme.dim; font.pixelSize: 11; elide: Text.ElideRight }
                }
                Text { visible: hid.devices.length === 0; text: qsTr("Ningún equipo HID conectado."); color: Theme.dim; font.pixelSize: 12 }
                Repeater {
                    model: hid.devices
                    RowLayout {
                        spacing: 8
                        Text { text: "HID " + modelData.slot; color: Theme.gold; font.pixelSize: 12; font.family: "monospace"; Layout.preferredWidth: 50 }
                        Text { text: modelData.name; color: modelData.open ? Theme.green : Theme.text; font.pixelSize: 12; Layout.preferredWidth: 260; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; font.pixelSize: 11; elide: Text.ElideRight
                               color: modelData.error.length ? Theme.orange : Theme.faint
                               text: modelData.error.length ? modelData.error : (modelData.open ? modelData.controls + qsTr(" controles") : qsTr("apagado")) }
                        JxButton { Layout.preferredWidth: 70; Layout.preferredHeight: 22; fontSize: 10; accent: Theme.green
                                   text: modelData.enabled ? qsTr("USAR: SÍ") : qsTr("USAR: NO"); active: modelData.enabled
                                   onClicked: hid.setEnabled(modelData.id, !modelData.enabled) }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            visible: midi.suggestedPreset.length > 0 && midi.mappingName.length === 0
            Layout.preferredHeight: 40; radius: Theme.controlRadius; color: Qt.rgba(0.25, 0.88, 1, 0.08); border.color: Theme.cyan
            RowLayout {
                anchors.fill: parent; anchors.margins: 8
                Text { Layout.fillWidth: true; text: qsTr("Detecté tu controlador. ¿Cargar su plantilla lista para usar?"); color: Theme.text; font.pixelSize: 13 }
                JxButton { text: qsTr("Cargar plantilla"); Layout.preferredWidth: 140; Layout.preferredHeight: 26; accent: Theme.cyan; active: true
                           onClicked: midi.loadPreset(midi.suggestedPreset) }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            Text { text: qsTr("PLANTILLA"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
            JxButton {   // son muchas para una fila: se eligen en un menú
                id: presetBtn
                Layout.preferredHeight: 26; Layout.preferredWidth: 320; fontSize: 11; elideText: true; accent: Theme.cyan
                active: midi.mappingName.length > 0
                text: (midi.mappingName.length ? midi.mappingName : qsTr("Elegir plantilla…")) + "  ▾"
                onClicked: presetMenu.popup(presetBtn, 0, presetBtn.height)
                JxMenu {
                    id: presetMenu
                    width: 320
                    Repeater {
                        model: midi.presets
                        JxMenuItem { text: (midi.mappingName === modelData.name ? "●  " : "○  ") + modelData.name; onTriggered: midi.loadPreset(modelData.id) }
                    }
                }
            }
            Item { Layout.fillWidth: true }
            JxButton { text: qsTr("Importar…"); Layout.preferredWidth: 90; Layout.preferredHeight: 26; fontSize: 11; onClicked: importDialog.open() }
            JxButton { text: qsTr("Exportar…"); Layout.preferredWidth: 90; Layout.preferredHeight: 26; fontSize: 11; onClicked: exportDialog.open() }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            Text { text: qsTr("PLATO"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
            Repeater {
                model: [qsTr("Automático"), qsTr("Complemento a dos"), qsTr("Centrado en 64")]
                JxButton { Layout.preferredHeight: 24; Layout.preferredWidth: 140; fontSize: 10; text: modelData
                           active: midi.jogEncoding === index; onClicked: midi.jogEncoding = index }
            }
            Item { width: 12 }
            JxButton { Layout.preferredHeight: 24; Layout.preferredWidth: 190; fontSize: 10; accent: Theme.green
                       text: qsTr("💡 LUCES DEL CONTROLADOR: ") + (midi.ledFeedback ? qsTr("SÍ") : qsTr("NO")); active: midi.ledFeedback
                       onClicked: midi.ledFeedback = !midi.ledFeedback }
            Text { text: midi.outputs > 0 ? "(" + midi.outputs + qsTr(" salida") + (midi.outputs === 1 ? ")" : qsTr("s)")) : ""; color: Theme.faint; font.pixelSize: 11 }
            Item { Layout.fillWidth: true }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.dim; font.pixelSize: 12
                text: midi.learning.length
                      ? qsTr("🎯  Mueve o pulsa ahora el control de tu controlador para «") + midi.learning + qsTr("»…  (Esc para cancelar)")
                        + (midi.learnShift || midi.shift ? qsTr("  · capa SHIFT") : "")
                      : qsTr("Pulsa «Aprender» junto a una acción y luego mueve el botón, perilla o fader de tu controlador. Para el plato asigna «Plato (jog)» girándolo y «Toque del plato» tocándolo. Para una segunda función, asigna primero «SHIFT» y aprende la acción con SHIFT pulsado (o con la capa SHIFT encendida).")
            }
            JxButton { objectName: "midiLearnShift"; Layout.preferredWidth: 150; Layout.preferredHeight: 26; fontSize: 11; accent: Theme.magenta
                       text: qsTr("CAPA SHIFT: ") + (midi.learnShift ? qsTr("SÍ") : qsTr("NO")); active: midi.learnShift || midi.shift
                       tip: qsTr("Lo que aprendas se asigna a la segunda función del control (con SHIFT pulsado)")
                       onClicked: midi.learnShift = !midi.learnShift }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: midi.actions
            section.property: "group"
            section.delegate: Text {
                width: list.width; height: 30
                verticalAlignment: Text.AlignBottom
                text: qsTr(section).toUpperCase()
                color: section === "Deck A" ? Theme.magenta : (section === "Deck B" ? Theme.cyan : Theme.gold)
                font.pixelSize: 11; font.weight: Font.Black; font.letterSpacing: 1.5
            }
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                width: list.width - 12
                height: 32
                radius: Theme.controlRadius
                readonly property bool isLearning: midi.learning === modelData.id
                readonly property string bound: midi.bindings[modelData.id] || ""
                color: isLearning ? Qt.rgba(0.96, 0.73, 0.26, 0.18) : (index % 2 ? "transparent" : Qt.rgba(1, 1, 1, 0.03))
                border.color: isLearning ? Theme.gold : "transparent"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 6
                    spacing: 10
                    Text { Layout.preferredWidth: 260; text: qsTr(modelData.label); color: Theme.text; font.pixelSize: 13 }
                    Text { Layout.fillWidth: true; text: bound.length ? bound : qsTr("sin asignar"); color: bound.length ? Theme.green : Theme.faint; font.pixelSize: 12; elide: Text.ElideRight }
                    JxButton { text: isLearning ? qsTr("Esperando…") : qsTr("Aprender"); Layout.preferredWidth: 100; Layout.preferredHeight: 24; fontSize: 11
                               accent: Theme.gold; active: isLearning
                               onClicked: isLearning ? midi.cancelLearn() : midi.learn(modelData.id) }
                    JxButton { text: qsTr("Quitar"); Layout.preferredWidth: 64; Layout.preferredHeight: 24; fontSize: 11; enabledLook: bound.length > 0
                               onClicked: midi.clearBinding(modelData.id) }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: qsTr("Mapeo guardado en: ") + midi.mappingFile; color: Theme.faint; font.pixelSize: 10; elide: Text.ElideMiddle }
            JxButton { text: qsTr("Borrar todo"); Layout.preferredWidth: 110; accent: Theme.red; onClicked: midi.clearAll() }
        }
            }
            DvsPanel {}
        }
    }
    Shortcut { sequence: "Escape"; enabled: root.opened && midi.learning.length > 0; onActivated: midi.cancelLearn() }
}
