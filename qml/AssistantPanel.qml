// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Asistente Jocker: qué tocar después (armonía, tempo, género y energía, sin internet) y letras sincronizadas para karaoke.
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border
    readonly property bool wide: width > 720
    Component.onCompleted: assistant.refresh()

    GridLayout {
        anchors.fill: parent
        anchors.margins: 10
        columns: root.wide ? 2 : 1
        columnSpacing: 14; rowSpacing: 10

        // ---- Controles
        ColumnLayout {
            Layout.preferredWidth: root.wide ? Math.min(360, root.width * 0.3) : -1
            Layout.fillWidth: !root.wide
            Layout.fillHeight: root.wide
            spacing: 6
            Text { text: qsTr("RUMBO DE LA PISTA"); color: Theme.dim; font.pixelSize: 11; font.weight: Font.Black; font.letterSpacing: 1.4 }
            RowLayout {
                Layout.fillWidth: true; spacing: 5
                Repeater {
                    model: [qsTr("➡ MANTENER"), qsTr("⬆ SUBIR"), qsTr("⬇ BAJAR")]
                    JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 30; fontSize: 11; text: modelData
                               accent: index === 1 ? Theme.magenta : index === 2 ? Theme.cyan : Theme.gold
                               active: assistant.mode === index; onClicked: assistant.mode = index }
                }
            }
            TouchButton {
                Layout.fillWidth: true; Layout.preferredHeight: 50
                text: assistant.autoFill ? qsTr("♾  AUTOMIX SIN FIN: SÍ") : qsTr("♾  AUTOMIX SIN FIN: NO")
                sub: assistant.autoFill ? (automix.enabled ? qsTr("el asistente llena la cola del Automix") : qsTr("se activa cuando enciendas el Automix"))
                                        : qsTr("que el asistente elija la siguiente cuando la cola se acabe")
                fontSize: 14; accent: Theme.green; active: assistant.autoFill
                onClicked: assistant.autoFill = !assistant.autoFill
            }
            Item { Layout.preferredHeight: 6 }
            Text { text: qsTr("LETRA PARA KARAOKE"); color: Theme.dim; font.pixelSize: 11; font.weight: Font.Black; font.letterSpacing: 1.4 }
            RowLayout {
                Layout.fillWidth: true; spacing: 5
                JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 30; fontSize: 10; accent: Theme.magenta
                           text: qsTr("🔎 LETRA DECK A"); enabled: deckA.loaded && !assistant.lyricsBusy; onClicked: assistant.findLyrics(0) }
                JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 30; fontSize: 10; accent: Theme.cyan
                           text: qsTr("🔎 LETRA DECK B"); enabled: deckB.loaded && !assistant.lyricsBusy; onClicked: assistant.findLyrics(1) }
            }
            Text { Layout.fillWidth: true; visible: assistant.lyricsStatus.length > 0; text: assistant.lyricsStatus; wrapMode: Text.WordWrap
                   color: assistant.lyricsBusy ? Theme.gold : Theme.text; font.pixelSize: 12 }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
                text: qsTr("Sin internet: tonalidad compatible (Camelot), tempo cercano, género y tus favoritas; evita lo que ya sonó. ")
                      + qsTr("La letra viene de LRCLIB sólo cuando la pides y se guarda como .lrc.")
            }
            Item { Layout.fillHeight: true; visible: root.wide }
        }

        // ---- Sugerencias
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 160
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Text { text: qsTr("QUÉ TOCAR DESPUÉS"); color: Theme.dim; font.pixelSize: 11; font.weight: Font.Black; font.letterSpacing: 1.4 }
                Text { Layout.fillWidth: true; elide: Text.ElideRight; text: assistant.basedOn ? "· " + assistant.basedOn : ""
                       color: Theme.gold; font.pixelSize: 11 }
                JxButton { Layout.preferredWidth: 100; Layout.preferredHeight: 24; text: qsTr("↻ RECALCULAR"); fontSize: 10
                           onClicked: assistant.refresh() }
            }
            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: assistant.suggestions
                Text {
                    anchors.centerIn: parent; visible: list.count === 0; horizontalAlignment: Text.AlignHCenter; width: parent.width - 40
                    wrapMode: Text.WordWrap
                    text: assistant.basedOn ? qsTr("No encontré pistas analizadas que combinen.\nAnaliza tu biblioteca (BPM y tonalidad) para mejores sugerencias.")
                                            : qsTr("Carga o pon a sonar una canción y aquí verás qué combina después.")
                    color: Theme.faint; font.pixelSize: 13
                }
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    readonly property var s: modelData
                    width: list.width
                    height: 54
                    radius: 8
                    color: index === 0 ? Theme.panel2 : Theme.bg2
                    border.color: index === 0 ? Theme.gold : Theme.border
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 8; spacing: 8
                        Rectangle {
                            Layout.preferredWidth: 38; Layout.preferredHeight: 38; radius: 19
                            color: "transparent"
                            border.color: s.score >= 75 ? Theme.green : s.score >= 55 ? Theme.gold : Theme.faint
                            border.width: 2
                            Text { anchors.centerIn: parent; text: s.score; font.pixelSize: 13; font.weight: Font.Black
                                   color: s.score >= 75 ? Theme.green : s.score >= 55 ? Theme.gold : Theme.faint }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 1
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 13; font.weight: Font.Bold
                                   text: (s.artist ? s.artist + " – " : "") + s.title }
                            Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.dim; font.pixelSize: 11; text: s.reasons }
                        }
                        JxButton { Layout.preferredWidth: 86; Layout.preferredHeight: 26; fontSize: 10
                                   text: qsTr("SIGUIENTE"); accent: Theme.green; onClicked: assistant.addNext(index) }
                        JxButton { Layout.preferredWidth: 62; Layout.preferredHeight: 26; fontSize: 10
                                   text: qsTr("+ COLA"); accent: Theme.cyan; onClicked: assistant.add(index) }
                        JxButton { visible: root.wide; Layout.preferredWidth: 28; Layout.preferredHeight: 26; fontSize: 10
                                   text: "A"; accent: Theme.magenta; onClicked: assistant.loadTo(index, 0) }
                        JxButton { visible: root.wide; Layout.preferredWidth: 28; Layout.preferredHeight: 26; fontSize: 10
                                   text: "B"; accent: Theme.cyan; onClicked: assistant.loadTo(index, 1) }
                    }
                }
            }
        }
    }
}
