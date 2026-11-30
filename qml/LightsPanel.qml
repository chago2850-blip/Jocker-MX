// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Sincronía y luces: Ableton Link (tempo compartido con otras apps), OS2L (programas de iluminación)
// y DMX por Art-Net (focos RGB directamente), todo al ritmo del deck que más suena.
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border
    readonly property bool wide: width > 700

    Flickable {
        anchors.fill: parent
        anchors.margins: 10
        contentHeight: grid.implicitHeight
        clip: true
        GridLayout {
            id: grid
            width: parent.width
            columns: root.wide ? 3 : 1
            columnSpacing: 14; rowSpacing: 12

            // ---------- Ableton Link
            ColumnLayout {
                Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: root.wide ? (grid.width - 28) / 3 : -1
                spacing: 6
                TouchButton {
                    Layout.fillWidth: true; Layout.preferredHeight: 50
                    text: abletonLink.enabled ? qsTr("🔗  LINK ENCENDIDO") : qsTr("🔗  ABLETON LINK")
                    sub: !abletonLink.available ? qsTr("no incluido en esta versión")
                         : abletonLink.enabled ? abletonLink.tempo.toFixed(1) + qsTr(" BPM · apps conectadas: ") + abletonLink.peers
                                               : qsTr("tempo compartido con Live, otras apps y cajas de ritmos")
                    fontSize: 15; accent: Theme.cyan; active: abletonLink.enabled; enabledLook: abletonLink.available
                    onClicked: abletonLink.enabled = !abletonLink.enabled
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 10; text: qsTr("JOCKER-MX MANDA")
                               active: abletonLink.mode === 0; accent: Theme.cyan; onClicked: abletonLink.mode = 0 }
                    JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 10; text: qsTr("SEGUIR A LINK")
                               active: abletonLink.mode === 1; accent: Theme.cyan; onClicked: abletonLink.mode = 1 }
                }
                // Compás de la sesión
                Row {
                    spacing: 4
                    visible: abletonLink.enabled
                    Repeater {
                        model: 4
                        Rectangle { width: 26; height: 10; radius: 3
                                    color: Math.floor(abletonLink.phase) === index ? Theme.cyan : Theme.bg2; border.color: Theme.border }
                    }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
                    text: abletonLink.mode === 0
                          ? qsTr("El deck que más suena marca el tempo y el compás de la sesión: Live, Traktor, apps del celular y cajas de ritmos en la misma red lo siguen.")
                          : qsTr("Los decks con LOCK siguen el tempo y la fase de la sesión. Otra app marca el tempo; también puedes ponerlo aquí:")
                }
                RowLayout {
                    visible: abletonLink.mode === 1 && abletonLink.enabled
                    spacing: 6
                    JxField { Layout.preferredWidth: 90; label: qsTr("TEMPO"); text: abletonLink.tempo.toFixed(1); numeric: true
                              onEdited: function(v) { abletonLink.setSessionTempo(parseFloat(v)) } }
                }
            }

            // ---------- OS2L
            ColumnLayout {
                Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: root.wide ? (grid.width - 28) / 3 : -1
                spacing: 6
                TouchButton {
                    Layout.fillWidth: true; Layout.preferredHeight: 50
                    text: lights.os2lEnabled ? qsTr("💡  OS2L ENCENDIDO") : qsTr("💡  OS2L")
                    sub: lights.os2lEnabled ? (lights.os2lConnected ? qsTr("conectado · beats enviados: ") + lights.beatsSent : qsTr("buscando el programa de luces…"))
                                            : qsTr("beats y BPM para tu programa de iluminación")
                    fontSize: 15; accent: Theme.gold; active: lights.os2lEnabled && lights.os2lConnected
                    onClicked: lights.os2lEnabled = !lights.os2lEnabled
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    JxField { Layout.fillWidth: true; label: qsTr("EQUIPO (IP)"); text: lights.os2lHost; onEdited: function(v) { lights.os2lHost = v } }
                    JxField { Layout.preferredWidth: 70; label: qsTr("PUERTO"); text: lights.os2lPort; numeric: true
                              onEdited: function(v) { lights.os2lPort = parseInt(v) || 8000 } }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
                    text: qsTr("En el programa de luces (Daslight, Sunlite, ONYX, Lightjockey…) activa OS2L y copia aquí su IP y puerto. Recibe cada beat con el BPM y la fuerza del golpe.")
                }
            }

            // ---------- DMX por Art-Net
            ColumnLayout {
                Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: root.wide ? (grid.width - 28) / 3 : -1
                spacing: 6
                TouchButton {
                    Layout.fillWidth: true; Layout.preferredHeight: 50
                    text: lights.dmxEnabled ? qsTr("🎆  DMX ENCENDIDO") : qsTr("🎆  DMX (ART-NET)")
                    sub: lights.dmxEnabled ? qsTr("universo ") + lights.dmxUniverse + " · " + lights.dmxTarget : qsTr("focos RGB al ritmo, con un nodo Art-Net")
                    fontSize: 15; accent: Theme.magenta; active: lights.dmxEnabled
                    onClicked: lights.dmxEnabled = !lights.dmxEnabled
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    JxField { Layout.fillWidth: true; label: qsTr("NODO (IP)"); text: lights.dmxTarget; onEdited: function(v) { lights.dmxTarget = v } }
                    JxField { Layout.preferredWidth: 60; label: qsTr("UNIVERSO"); text: lights.dmxUniverse; numeric: true
                              onEdited: function(v) { lights.dmxUniverse = parseInt(v) || 0 } }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    JxField { Layout.preferredWidth: 70; label: qsTr("DIRECCIÓN"); text: lights.dmxStart; numeric: true
                              onEdited: function(v) { lights.dmxStart = parseInt(v) || 1 } }
                    JxField { Layout.preferredWidth: 60; label: qsTr("FOCOS"); text: lights.dmxFixtures; numeric: true
                              onEdited: function(v) { lights.dmxFixtures = parseInt(v) || 1 } }
                    JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 10
                               text: lights.dmxChannels === 4 ? qsTr("4 CANALES (D R G B)") : qsTr("3 CANALES (R G B)")
                               onClicked: lights.dmxChannels = lights.dmxChannels === 4 ? 3 : 4 }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 4
                    Repeater {
                        model: [qsTr("PULSO"), qsTr("PERSECUCIÓN"), qsTr("COLORES"), qsTr("FIJO")]
                        JxButton { Layout.fillWidth: true; Layout.preferredHeight: 26; fontSize: 9; text: modelData
                                   active: lights.dmxMode === index; accent: Theme.magenta; onClicked: lights.dmxMode = index }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Text { text: qsTr("BRILLO"); color: Theme.faint; font.pixelSize: 9; font.weight: Font.Bold }
                    TouchFader { Layout.fillWidth: true; Layout.preferredHeight: 28; vertical: false; from: 0; to: 1; defaultValue: 1
                                 accent: Theme.magenta; value: lights.brightness; onMoved: function(v) { lights.brightness = v } }
                    JxButton { Layout.preferredWidth: 90; Layout.preferredHeight: 26; fontSize: 10; text: qsTr("⬛ APAGÓN")
                               active: lights.blackout; accent: Theme.red; onClicked: lights.blackout = !lights.blackout }
                }
            }
        }
    }
}
