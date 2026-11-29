// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Pide-MX: el público escanea el QR, busca en tu música desde el celular y pide canciones; tú decides qué suena.
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border
    readonly property bool wide: width > 720

    GridLayout {
        anchors.fill: parent
        anchors.margins: 10
        columns: root.wide ? 3 : 1
        columnSpacing: 14; rowSpacing: 10

        // ---- Controles
        ColumnLayout {
            Layout.preferredWidth: root.wide ? Math.min(400, root.width * 0.3) : -1
            Layout.fillWidth: !root.wide
            Layout.fillHeight: root.wide
            spacing: 6
            TouchButton {
                Layout.fillWidth: true; Layout.preferredHeight: 50
                text: requests.running ? qsTr("🙋  PIDE-MX ENCENDIDO") : qsTr("🙋  ENCENDER PIDE-MX")
                sub: requests.running ? (requests.pendingCount + (requests.pendingCount === 1 ? qsTr(" petición esperando") : qsTr(" peticiones esperando")))
                                      : qsTr("el público pide canciones desde su celular")
                fontSize: 15; accent: Theme.magenta; active: requests.running
                onClicked: requests.toggle()
            }
            Text { Layout.fillWidth: true; visible: requests.errorText.length > 0; text: requests.errorText; wrapMode: Text.WordWrap
                   color: Theme.gold; font.pixelSize: 12 }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                JxField { Layout.fillWidth: true; label: qsTr("TÍTULO EN EL CELULAR"); text: requests.name
                          onEdited: function(v) { requests.name = v } }
                JxField { Layout.preferredWidth: 70; label: qsTr("PUERTO"); text: requests.port; numeric: true; enabledField: !requests.running
                          onEdited: function(v) { requests.port = parseInt(v) || 8090 } }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 5
                JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 26; fontSize: 10
                           text: requests.open ? qsTr("✋ PAUSAR PETICIONES") : qsTr("▶ REANUDAR")
                           accent: requests.open ? Theme.gold : Theme.green; active: !requests.open; onClicked: requests.open = !requests.open }
                JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 26; fontSize: 10
                           text: qsTr("✍ TEXTO LIBRE: ") + (requests.allowText ? qsTr("SÍ") : qsTr("NO"))
                           active: requests.allowText; accent: Theme.cyan; onClicked: requests.allowText = !requests.allowText }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 5
                JxButton { Layout.fillWidth: true; Layout.preferredWidth: 4; Layout.preferredHeight: 26; fontSize: 10
                           text: qsTr("🔁 DIRECTO AL AUTOMIX: ") + (requests.autoQueue ? qsTr("SÍ") : qsTr("NO"))
                           active: requests.autoQueue; accent: Theme.cyan; onClicked: requests.autoQueue = !requests.autoQueue }
                Text { text: qsTr("MÁX."); color: Theme.faint; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 1 }
                Repeater {
                    model: [1, 2, 3, 5]
                    JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 26; fontSize: 10; text: modelData
                               active: requests.maxPending === modelData; onClicked: requests.maxPending = modelData }
                }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
                text: qsTr("MÁX. = peticiones esperando por persona. En la misma Wi-Fi, el público escanea el código, busca en tu música y pide; las más votadas suben. ")
                      + qsTr("Si no abre, permite el puerto ") + requests.port + qsTr(" en el cortafuegos.")
            }
            Item { Layout.fillHeight: true; visible: root.wide }
        }

        // ---- Lista de peticiones
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 160
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Text { text: qsTr("PETICIONES"); color: Theme.dim; font.pixelSize: 11; font.weight: Font.Black; font.letterSpacing: 1.4 }
                Text { text: requests.requests.length > 0 ? "· " + requests.pendingCount + qsTr(" esperando") : ""; color: Theme.magenta; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                JxButton { Layout.preferredWidth: 130; Layout.preferredHeight: 24; text: qsTr("LIMPIAR TOCADAS"); fontSize: 10
                           onClicked: requests.clearFinished() }
                JxButton { Layout.preferredWidth: 90; Layout.preferredHeight: 24; text: qsTr("BORRAR TODO"); fontSize: 10; accent: Theme.red
                           onClicked: requests.clearAll() }
            }
            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: requests.requests
                Text {
                    anchors.centerIn: parent; visible: list.count === 0; horizontalAlignment: Text.AlignHCenter
                    text: requests.running ? qsTr("Aún no hay peticiones.\nCuando alguien pida una canción aparecerá aquí.")
                                           : qsTr("Enciende Pide-MX y muestra el código QR al público.")
                    color: Theme.faint; font.pixelSize: 13
                }
                delegate: Rectangle {
                    required property var modelData
                    readonly property var r: modelData
                    readonly property bool live: r.status === 0 || r.status === 1
                    width: list.width
                    height: 54
                    radius: 8
                    color: r.status === 0 ? Theme.panel2 : Theme.bg2
                    border.color: r.status === 0 ? Theme.magenta : r.status === 1 ? Theme.green : Theme.border
                    opacity: live ? 1 : 0.55
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 8; spacing: 8
                        Rectangle {
                            Layout.preferredWidth: 38; Layout.preferredHeight: 38; radius: 19
                            color: "transparent"; border.color: Theme.magenta
                            Text { anchors.centerIn: parent; text: "♥ " + r.votes; color: Theme.magenta; font.pixelSize: 11; font.weight: Font.Black }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 1
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 13; font.weight: Font.Bold
                                   text: (r.artist ? r.artist + " – " : "") + r.title + (r.inLibrary ? "" : "  ✍") }
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.dim; font.pixelSize: 11
                                   text: [r.by ? qsTr("pidió ") + r.by : qsTr("anónimo"), r.message ? "«" + r.message + "»" : "",
                                          r.inLibrary ? "" : qsTr("no está en tu biblioteca"), r.statusName].filter(function(x) { return x }).join("  ·  ") }
                        }
                        JxButton { visible: live && r.inLibrary; Layout.preferredWidth: 86; Layout.preferredHeight: 26; fontSize: 10
                                   text: qsTr("SIGUIENTE"); accent: Theme.green; onClicked: requests.accept(r.id, 0) }
                        JxButton { visible: live && r.inLibrary; Layout.preferredWidth: 62; Layout.preferredHeight: 26; fontSize: 10
                                   text: qsTr("+ COLA"); accent: Theme.cyan; onClicked: requests.accept(r.id, 1) }
                        JxButton { visible: live && r.inLibrary && root.wide; Layout.preferredWidth: 28; Layout.preferredHeight: 26; fontSize: 10
                                   text: "A"; accent: Theme.magenta; onClicked: requests.accept(r.id, 2) }
                        JxButton { visible: live && r.inLibrary && root.wide; Layout.preferredWidth: 28; Layout.preferredHeight: 26; fontSize: 10
                                   text: "B"; accent: Theme.cyan; onClicked: requests.accept(r.id, 3) }
                        JxButton { visible: r.status === 0 && !r.inLibrary; Layout.preferredWidth: 72; Layout.preferredHeight: 26; fontSize: 10
                                   text: qsTr("ACEPTAR"); accent: Theme.green; onClicked: requests.accept(r.id, 4) }
                        JxButton { visible: r.status === 1 && !r.inLibrary; Layout.preferredWidth: 72; Layout.preferredHeight: 26; fontSize: 10
                                   text: qsTr("TOCADA"); accent: Theme.cyan; onClicked: requests.markPlayed(r.id) }
                        JxButton { visible: live; Layout.preferredWidth: 28; Layout.preferredHeight: 26; fontSize: 11
                                   text: "✕"; accent: Theme.red; onClicked: requests.reject(r.id) }
                    }
                }
            }
        }

        // ---- Código QR
        ColumnLayout {
            Layout.preferredWidth: root.wide ? Math.min(root.height - 44, 220) : -1
            Layout.fillWidth: !root.wide
            Layout.fillHeight: root.wide
            spacing: 4
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: root.wide ? parent.width : 200
                Layout.preferredHeight: Layout.preferredWidth
                radius: 12
                color: requests.running ? "white" : Theme.bg2
                border.color: requests.running ? Theme.magenta : Theme.border
                QrItem { anchors.fill: parent; anchors.margins: 6; visible: requests.running; text: requests.url }
                Text { anchors.centerIn: parent; visible: !requests.running; horizontalAlignment: Text.AlignHCenter
                       text: qsTr("📱\nEnciende Pide-MX\npara ver el código"); color: Theme.faint; font.pixelSize: 12 }
            }
            TextEdit { Layout.alignment: Qt.AlignHCenter; readOnly: true; selectByMouse: true; text: requests.url; visible: requests.running
                       color: Theme.gold; font.pixelSize: 14; font.weight: Font.Bold }
            Item { Layout.fillHeight: true; visible: root.wide }
        }
    }
}
