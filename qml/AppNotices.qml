// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import JockerMX

// Avisos de la aplicación: versión nueva disponible y reporte de un cierre inesperado.
Item {
    id: root
    anchors.fill: parent
    z: 50

    // ---- Versión nueva (franja abajo a la derecha; no interrumpe la mezcla)
    Rectangle {
        id: updateBanner
        visible: updates.available && !hideTimer.dismissed
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 14
        width: Math.min(parent.width - 28, 420)
        height: col.implicitHeight + 20
        radius: Theme.panelRadius; color: Theme.panel2; border.color: Theme.green
        QtObject { id: hideTimer; property bool dismissed: false }
        ColumnLayout {
            id: col
            anchors.fill: parent; anchors.margins: 10; spacing: 6
            Text { Layout.fillWidth: true; text: qsTr("⬆  Jocker-MX ") + updates.latestVersion + qsTr(" está disponible")
                   color: Theme.green; font.pixelSize: 14; font.weight: Font.Bold; elide: Text.ElideRight }
            Text { Layout.fillWidth: true; text: qsTr("Tienes la ") + updates.currentVersion + (updates.notes.length ? "\n" + updates.notes : "")
                   color: Theme.dim; font.pixelSize: 11; wrapMode: Text.WordWrap; maximumLineCount: 5; elide: Text.ElideRight }
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 11; accent: Theme.green; active: true
                           text: updates.downloadUrl.length ? qsTr("Descargar") : qsTr("Ver la versión"); onClicked: updates.openDownload() }
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 11; text: qsTr("Más tarde"); onClicked: hideTimer.dismissed = true }
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 11; text: qsTr("Omitir esta"); onClicked: updates.dismiss() }
            }
        }
    }

    // ---- Cierre inesperado la vez anterior
    Popup {
        id: crashPopup
        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 40, 620); padding: 18
        modal: true; focus: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { color: Theme.panel; radius: Theme.panelRadius; border.color: Theme.red }
        onClosed: crashes.dismiss()
        ColumnLayout {
            width: parent.width; spacing: 10
            Text { text: qsTr("Jocker-MX se cerró inesperadamente la última vez"); color: Theme.red; font.pixelSize: 15; font.weight: Font.Bold
                   Layout.fillWidth: true; wrapMode: Text.WordWrap }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.dim; font.pixelSize: 12
                   text: qsTr("Se guardó un reporte en tu equipo (no se envió nada). Si nos lo mandas, podremos corregir el error: cópialo o ábrelo como «issue» en GitHub y cuenta qué estabas haciendo.") }
            Rectangle {
                Layout.fillWidth: true; Layout.preferredHeight: 160
                color: Theme.bg2; radius: Theme.controlRadius; border.color: Theme.border
                Flickable {
                    anchors.fill: parent; anchors.margins: 8; clip: true
                    contentHeight: reportText.implicitHeight
                    TextEdit { id: reportText; width: parent.width; readOnly: true; selectByMouse: true; wrapMode: TextEdit.WrapAnywhere
                               text: crashes.reportText; color: Theme.text; font.family: "monospace"; font.pixelSize: 10 }
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 30; fontSize: 11; text: qsTr("📋 Copiar"); onClicked: crashes.copyReport() }
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 30; fontSize: 11; text: qsTr("🐞 Reportar en GitHub")
                           accent: Theme.gold; active: true; onClicked: { crashes.copyReport(); crashes.reportOnGitHub() } }
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 30; fontSize: 11; text: qsTr("📁 Abrir carpeta"); visible: !uiPrefs.android
                           onClicked: crashes.openFolder() }
                JxButton { Layout.fillWidth: true; Layout.preferredHeight: 30; fontSize: 11; text: qsTr("Cerrar"); onClicked: crashPopup.close() }
            }
        }
    }
    Timer { interval: 1200; running: crashes.hasReport && startupPanel === ""; onTriggered: crashPopup.open() }
}
