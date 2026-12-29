// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Efecto CLAP de terceros en un deck: elegir el plugin, sus perillas y el bypass.
Popup {
    id: pop
    property var deck
    property var found: []
    modal: true; focus: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 60 : 640, 640)
    height: Math.min(parent ? parent.height - 60 : 560, 560)
    padding: 16
    onOpened: found = mixer.scanPlugins()
    background: Rectangle { color: Theme.panel; radius: Theme.panelRadius; border.color: Theme.orange; border.width: 1 }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.6) }
    FolderDialog { id: folderDialog; title: qsTr("Carpeta con plugins CLAP"); onAccepted: pop.found = mixer.scanPlugins(selectedFolder.toString()) }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Text { text: qsTr("🔌  Plugins CLAP · deck ") + (pop.deck ? pop.deck.name : ""); color: Theme.text; font.pixelSize: 18; font.weight: Font.Bold }
            Item { Layout.fillWidth: true }
            JxButton { text: qsTr("Cerrar"); Layout.preferredWidth: 80; onClicked: pop.close() }
        }
        // El efecto cargado
        Rectangle {
            Layout.fillWidth: true
            visible: pop.deck && pop.deck.pluginName.length > 0
            Layout.preferredHeight: loadedCol.implicitHeight + 16
            radius: Theme.controlRadius; color: Theme.bg2; border.color: Theme.orange
            ColumnLayout {
                id: loadedCol
                anchors.fill: parent; anchors.margins: 8; spacing: 6
                RowLayout {
                    Text { Layout.fillWidth: true; text: pop.deck ? pop.deck.pluginName : ""; color: Theme.orange; font.pixelSize: 15; font.weight: Font.Bold; elide: Text.ElideRight }
                    JxButton { Layout.preferredWidth: 90; Layout.preferredHeight: 24; fontSize: 10; accent: Theme.gold
                               text: qsTr("BYPASS"); active: pop.deck && pop.deck.pluginBypass; onClicked: pop.deck.pluginBypass = !pop.deck.pluginBypass }
                    JxButton { Layout.preferredWidth: 80; Layout.preferredHeight: 24; fontSize: 10; accent: Theme.red
                               text: qsTr("QUITAR"); onClicked: pop.deck.unloadPlugin() }
                }
                Flow {
                    Layout.fillWidth: true; spacing: 10
                    Repeater {
                        model: pop.deck ? pop.deck.pluginParams : []
                        Knob { size: 38; label: modelData.name.length > 10 ? modelData.name.substring(0, 10) : modelData.name
                               from: modelData.min; to: modelData.max; defaultValue: modelData.def; bipolar: false; accent: Theme.orange
                               value: modelData.value; onMoved: function(v) { pop.deck.setPluginParam(modelData.id, v) } }
                    }
                }
            }
        }
        Text { visible: pop.deck && pop.deck.pluginError.length > 0; text: pop.deck ? pop.deck.pluginError : ""; color: Theme.orange; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        RowLayout {
            Text { text: qsTr("EFECTOS INSTALADOS"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
            Item { Layout.fillWidth: true }
            JxButton { text: qsTr("Buscar en otra carpeta…"); Layout.preferredWidth: 170; Layout.preferredHeight: 24; fontSize: 10; onClicked: folderDialog.open() }
        }
        ListView {
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; spacing: 4
            model: pop.found
            delegate: Rectangle {
                width: ListView.view.width; height: 34; radius: Theme.controlRadius; color: index % 2 ? "transparent" : Qt.rgba(1, 1, 1, 0.03)
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 4
                    Text { Layout.fillWidth: true; text: modelData.name + (modelData.vendor.length ? "  ·  " + modelData.vendor : ""); color: Theme.text; font.pixelSize: 13; elide: Text.ElideRight }
                    JxButton { Layout.preferredWidth: 90; Layout.preferredHeight: 24; fontSize: 10; accent: Theme.orange; text: qsTr("CARGAR")
                               onClicked: pop.deck.loadPlugin(modelData.path, modelData.id) }
                }
            }
            Text {
                anchors.centerIn: parent; width: parent.width - 20; visible: pop.found.length === 0
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 12
                text: qsTr("No encontré efectos CLAP. Se buscan en: ") + mixer.pluginFolders().join("  ·  ")
            }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
               text: qsTr("El efecto suena después de los efectos del deck. Los plugins VST3 y LV2 todavía no se pueden cargar.") }
    }
}
