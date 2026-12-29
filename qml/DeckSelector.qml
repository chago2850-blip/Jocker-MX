// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Controls

// Elige qué deck muestra/controla un lado (izquierda: A, C, E…; derecha: B, D, F…).
// Con 2 decks sólo muestra el nombre; con más, clic = lista de los decks de ese lado y rueda = siguiente/anterior.
Rectangle {
    id: sel
    property var deck
    property int side: deck ? deck.index % 2 : 0
    property int pixelSize: 20
    readonly property var others: mixer.deckCount > 2 ? mixer.sideDecks(side) : []
    readonly property bool choosable: others.length > 1
    readonly property color accent: deck ? Theme.deckColor(deck.index) : Theme.text
    implicitWidth: Math.max(38, nameTxt.implicitWidth + 16); implicitHeight: 38
    radius: Theme.controlRadius
    border.color: Theme.edge
    gradient: Gradient {
        GradientStop { position: 0; color: Qt.lighter(sel.accent, 1.08) }
        GradientStop { position: 1; color: Qt.darker(sel.accent, 1.35) }
    }
    Rectangle { x: sel.radius; y: 1; width: sel.width - 2 * sel.radius; height: 1; color: "#66ffffff" }
    Text { id: nameTxt; anchors.centerIn: parent; text: sel.deck ? sel.deck.name : ""; color: "#141516"; font.pixelSize: sel.pixelSize; font.weight: Font.Black }
    Rectangle {     // cuántos decks hay en este lado y si alguno suena escondido
        visible: sel.choosable
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: -5
        width: 16; height: 16; radius: 8
        readonly property bool hiddenPlaying: { for (const d of sel.others) if (d !== sel.deck && d.playing) return true; return false }
        color: Theme.bg2; border.color: hiddenPlaying ? Theme.green : Theme.border
        Text { anchors.centerIn: parent; text: sel.others.length; color: parent.hiddenPlaying ? Theme.green : Theme.dim; font.pixelSize: 9; font.weight: Font.Black }
    }
    MouseArea {
        anchors.fill: parent; enabled: sel.choosable; cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: sel.others.length === 2 ? mixer.stepDeck(sel.side, 1) : menu.popup(sel, 0, sel.height)
        onWheel: function(w) { mixer.stepDeck(sel.side, w.angleDelta.y > 0 ? -1 : 1) }
    }
    JxMenu {
        id: menu
        Repeater {
            model: sel.others
            JxMenuItem {
                text: modelData.name + (modelData.playing ? "  ▶" : "") + (modelData.loaded ? "  ·  " + modelData.title : qsTr("  ·  vacío"))
                highlighted: modelData === sel.deck
                onTriggered: mixer.selectDeck(modelData.index)
            }
        }
    }
}
