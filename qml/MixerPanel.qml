// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Layouts
import QtQuick.Controls

// Mezclador de 2 canales: gain, EQ de 3 bandas con kill, filtro, fader, PFL, crossfader y master.
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border

    component ChannelFader: Item {
        id: cf
        property real value: 0.85
        property color accent: Theme.gold
        signal moved(real v)
        implicitWidth: 30
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 4; radius: 2; color: Theme.bg; border.color: Theme.border
                    anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.topMargin: 9; anchors.bottomMargin: 9 }
        Rectangle {   // relleno de nivel
            anchors.horizontalCenter: parent.horizontalCenter; width: 4; radius: 2
            color: cf.accent; opacity: 0.6
            anchors.bottom: parent.bottom; anchors.bottomMargin: 9
            height: (cf.height - 18) * cf.value
        }
        Rectangle {
            id: capF
            width: cf.width; height: 16; radius: 3
            y: 9 + (1 - cf.value) * (cf.height - 18) - height / 2
            gradient: Gradient { GradientStop { position: 0; color: "#5a4c80" } GradientStop { position: 1; color: "#2a2142" } }
            border.color: Theme.faint
            Rectangle { anchors.centerIn: parent; width: parent.width - 8; height: 2; color: Theme.text }
        }
        MouseArea {
            anchors.fill: parent
            onPositionChanged: function(m) { cf.moved(Math.max(0, Math.min(1, 1 - (m.y - 9) / (cf.height - 18)))) }
            onPressed: function(m) { cf.moved(Math.max(0, Math.min(1, 1 - (m.y - 9) / (cf.height - 18)))) }
            onWheel: function(w) { cf.moved(Math.max(0, Math.min(1, cf.value + (w.angleDelta.y > 0 ? 0.05 : -0.05)))) }
        }
    }

    component Strip: ColumnLayout {
        id: st
        property var deck
        readonly property color accent: Theme.deckColor(deck.index)
        spacing: 0
        DeckSelector {   // con más de 2 decks: clic para elegir el deck de este lado
            Layout.alignment: Qt.AlignHCenter
            deck: st.deck; pixelSize: 15; implicitHeight: 26
        }
        Knob { Layout.alignment: Qt.AlignHCenter; size: 35; label: qsTr("GAIN"); value: st.deck.gain; accent: Theme.text; onMoved: function(v) { st.deck.gain = v } }
        Knob { Layout.alignment: Qt.AlignHCenter; size: 35; label: qsTr("HIGH"); value: st.deck.eqHigh; accent: st.deck.eqHigh <= -0.97 ? Theme.red : Theme.cyan; onMoved: function(v) { st.deck.eqHigh = v } }
        Knob { Layout.alignment: Qt.AlignHCenter; size: 35; label: qsTr("MID"); value: st.deck.eqMid; accent: st.deck.eqMid <= -0.97 ? Theme.red : Theme.gold; onMoved: function(v) { st.deck.eqMid = v } }
        Knob { Layout.alignment: Qt.AlignHCenter; size: 35; label: qsTr("LOW"); value: st.deck.eqLow; accent: st.deck.eqLow <= -0.97 ? Theme.red : Theme.magenta; onMoved: function(v) { st.deck.eqLow = v } }
        Knob { Layout.alignment: Qt.AlignHCenter; size: 35; label: qsTr("FILTER"); value: st.deck.filter; accent: Theme.green; onMoved: function(v) { st.deck.filter = v } }
        JxButton { Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 46; Layout.preferredHeight: 24; text: "🎧"; fontSize: 12
                   accent: Theme.orange; active: st.deck.pfl; onClicked: st.deck.pfl = !st.deck.pfl }
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillHeight: true
            Layout.minimumHeight: 60
            spacing: 6
            VuMeter { Layout.fillHeight: true; Layout.preferredWidth: 6; level: st.deck.level }
            ChannelFader { Layout.fillHeight: true; Layout.preferredWidth: 30; value: st.deck.volume; accent: st.accent; onMoved: function(v) { st.deck.volume = v } }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 4
            Strip { deck: mixer.decks[mixer.leftDeck]; Layout.fillHeight: true; Layout.fillWidth: true }

            ColumnLayout {      // master
                Layout.fillHeight: true
                Layout.preferredWidth: 70
                spacing: 4
                Text { Layout.alignment: Qt.AlignHCenter; text: qsTr("MASTER"); color: Theme.gold; font.pixelSize: 10; font.weight: Font.Black; font.letterSpacing: 1 }
                Knob { Layout.alignment: Qt.AlignHCenter; size: 36; label: qsTr("VOL"); from: 0; to: 1; defaultValue: 0.85; value: mixer.masterVolume; accent: Theme.gold; onMoved: function(v) { mixer.masterVolume = v } }
                Knob { Layout.alignment: Qt.AlignHCenter; label: qsTr("CUE/MST"); from: 0; to: 1; defaultValue: 0.5; bipolar: false; value: mixer.cueMix; accent: Theme.orange; size: 30; onMoved: function(v) { mixer.cueMix = v } }
                Knob { Layout.alignment: Qt.AlignHCenter; label: qsTr("PHONES"); from: 0; to: 1; defaultValue: 0.8; value: mixer.headphoneVolume; accent: Theme.orange; size: 30; onMoved: function(v) { mixer.headphoneVolume = v } }
                JxButton { Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 58; Layout.preferredHeight: 22; text: qsTr("SPLIT"); fontSize: 10
                           accent: Theme.orange; active: mixer.splitCue; onClicked: mixer.splitCue = !mixer.splitCue }
                JxButton { Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 58; Layout.preferredHeight: 22; text: qsTr("⚙ XFADER"); fontSize: 9
                           accent: Theme.gold; active: settings.opened; onClicked: settings.open() }
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    width: 52; height: 16; radius: 4
                    color: mixer.limiting ? Theme.red : Theme.raised
                    Text { anchors.centerIn: parent; text: qsTr("LIMIT"); color: mixer.limiting ? "white" : Theme.faint; font.pixelSize: 9; font.weight: Font.Bold }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.fillHeight: true
                    spacing: 3
                    VuMeter { Layout.fillHeight: true; Layout.preferredWidth: 8; level: mixer.levelL; segments: 22 }
                    VuMeter { Layout.fillHeight: true; Layout.preferredWidth: 8; level: mixer.levelR; segments: 22 }
                }
            }

            Strip { deck: mixer.decks[mixer.rightDeck]; Layout.fillHeight: true; Layout.fillWidth: true }
        }

        // Crossfader
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            Rectangle { anchors.verticalCenter: parent.verticalCenter; x: 14; width: parent.width - 28; height: 4; radius: 2; color: Theme.bg; border.color: Theme.border }
            Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "A"; color: Theme.magenta; font.weight: Font.Black }
            Text { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; text: "B"; color: Theme.cyan; font.weight: Font.Black }
            Rectangle {
                id: xcap
                width: 26; height: 30; radius: 4
                anchors.verticalCenter: parent.verticalCenter
                x: 14 + (mixer.crossfader + 1) / 2 * (parent.width - 28) - width / 2
                gradient: Gradient { GradientStop { position: 0; color: "#5a4c80" } GradientStop { position: 1; color: "#2a2142" } }
                border.color: Math.abs(mixer.crossfader) < 0.01 ? Theme.gold : Theme.faint
                Rectangle { anchors.centerIn: parent; width: 2; height: parent.height - 8; color: Theme.text }
            }
            MouseArea {
                anchors.fill: parent
                function setX(x) {
                    var v = (x - 14) / (width - 28) * 2 - 1
                    v = Math.max(-1, Math.min(1, v))
                    if (Math.abs(v) < 0.03) v = 0
                    mixer.crossfader = v
                }
                onPressed: function(m) { setX(m.x) }
                onPositionChanged: function(m) { setX(m.x) }
                onDoubleClicked: mixer.crossfader = 0
            }
        }
    }

    // Ajustes del mezclador: curva y asignación del crossfader, 2/4 decks, mezcladora externa
    Popup {
        id: settings
        x: (root.width - width) / 2; y: 40
        width: 300; padding: 12
        modal: false; focus: true
        background: Rectangle { color: Theme.panel2; radius: 10; border.color: Theme.gold }
        ColumnLayout {
            width: parent.width; spacing: 6
            Text { text: qsTr("CURVA DEL CROSSFADER"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
            RowLayout {
                Layout.fillWidth: true; spacing: 4
                Repeater {
                    model: mixer.curveNames
                    JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 26; fontSize: 10; text: modelData
                               active: mixer.crossfaderCurve === index; onClicked: mixer.crossfaderCurve = index }
                }
            }
            Text { text: qsTr("LADO DE CADA DECK"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1; Layout.topMargin: 4 }
            Repeater {
                model: mixer.decks.slice(0, mixer.deckCount)
                RowLayout {
                    id: sideRow
                    Layout.fillWidth: true; spacing: 4
                    Text { text: modelData.name; color: Theme.deckColor(modelData.index); font.pixelSize: 14; font.weight: Font.Black; Layout.preferredWidth: 22 }
                    Repeater {
                        model: [qsTr("◀ IZQ."), qsTr("FUERA"), qsTr("DER. ▶")]
                        JxButton { required property int index; required property string modelData
                                   Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 24; fontSize: 10; text: modelData
                                   active: sideRow.modelDeck.xfAssign === index; onClicked: sideRow.modelDeck.xfAssign = index }
                    }
                    readonly property var modelDeck: modelData
                }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.topMargin: 4; spacing: 4
                Text { text: qsTr("DECKS"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Repeater {
                    model: [2, 4, 6, 8]
                    JxButton { Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 26; fontSize: 11; accent: Theme.orange
                               text: modelData; active: mixer.savedDeckCount === modelData; onClicked: mixer.setDeckCount(modelData) }
                }
                JxButton { objectName: "decksLess"; Layout.preferredWidth: 26; Layout.preferredHeight: 26; text: "−"; fontSize: 12
                           onClicked: mixer.setDeckCount(mixer.savedDeckCount - 1) }
                Text { text: mixer.savedDeckCount; color: Theme.orange; font.pixelSize: 13; font.weight: Font.Black; Layout.preferredWidth: 20; horizontalAlignment: Text.AlignHCenter }
                JxButton { objectName: "decksMore"; Layout.preferredWidth: 26; Layout.preferredHeight: 26; text: "+"; fontSize: 12
                           onClicked: mixer.setDeckCount(mixer.savedDeckCount + 1) }
            }
            Text {
                visible: mixer.savedDeckCount > mixer.createdDecks
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.orange; font.pixelSize: 11
                text: qsTr("Reinicia Jocker-MX para usar %1 decks (ahora hay %2).").arg(mixer.savedDeckCount).arg(mixer.createdDecks)
            }
            JxButton { Layout.fillWidth: true; Layout.preferredHeight: 28; fontSize: 11; accent: Theme.cyan
                       visible: mixer.externalMixerAvailable
                       text: mixer.externalMixer ? qsTr("MEZCLADORA EXTERNA: SÍ") : qsTr("MEZCLADORA EXTERNA: NO"); active: mixer.externalMixer
                       onClicked: mixer.externalMixer = !mixer.externalMixer }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 10
                text: mixer.externalMixerAvailable
                      ? qsTr("Mezcladora externa: el deck A sale por las salidas 1-2 y el B por 3-4 de tu tarjeta; el fader y el crossfader los pone tu mezcladora.")
                      : qsTr("La mezcladora externa necesita una tarjeta de audio con 4 salidas o más.")
            }
        }
    }
}
