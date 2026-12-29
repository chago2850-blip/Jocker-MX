// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX
import "nav.js" as Nav

// Interfaz táctil (teléfonos, tabletas y TV Box): barra superior fina, una página a la vez y
// pestañas grandes abajo. Se acomoda en horizontal y en vertical. Botón «Atrás» de Android/TV:
// vuelve a los decks. Con el control remoto, las flechas mueven el foco y OK pulsa.
Item {
    id: t
    signal openMidi()
    property int page: startupPanel === "biblioteca" ? 1 : startupPanel === "automix" ? 2 : startupPanel === "sampler" ? 3
                     : startupPanel === "karaoke" ? 4 : (startupPanel === "video" || startupPanel === "camara" || startupPanel === "envivo" || startupPanel === "radio" || startupPanel === "videovivo" || startupPanel === "mic" || startupPanel === "remoto" || startupPanel === "luces" || startupPanel === "mas") ? 5 : 0
    readonly property bool landscape: width >= height
    focus: true

    Component.onCompleted: {
        if (startupPanel === "video" || startupPanel === "camara") more.sub = 1
        else if (startupPanel === "envivo") more.sub = 2
        else if (startupPanel === "radio") more.sub = 3
        else if (startupPanel === "videovivo") more.sub = 4
        else if (startupPanel === "mic") more.sub = 5
        else if (startupPanel === "remoto") more.sub = 8
        else if (startupPanel === "luces") more.sub = 9
        navRep.itemAt(t.page).forceActiveFocus()
    }

    // «Atrás»: cierra la subpágina o vuelve a los decks; en los decks hay que pulsarlo dos veces para salir
    // (que no se cierre la app por accidente en plena fiesta).
    Keys.onReleased: function(e) {
        if (e.key !== Qt.Key_Back && e.key !== Qt.Key_Escape) return
        e.accepted = true
        if (t.page === 5 && more.back()) return
        if (t.page !== 0) { t.page = 0; return }
        if (e.key === Qt.Key_Back) {
            if (exitTimer.running) Qt.quit()
            else exitTimer.start()
        }
    }
    Timer { id: exitTimer; interval: 2200 }
    Rectangle {
        z: 10
        visible: exitTimer.running
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: 72
        width: exitTxt.implicitWidth + 32; height: 40; radius: 20
        color: "#e6303234"; border.color: Theme.gold
        Text { id: exitTxt; anchors.centerIn: parent; text: qsTr("Pulsa «Atrás» otra vez para salir"); color: Theme.text; font.pixelSize: 14 }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---- Barra superior
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            color: "#1c1d1f"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10; anchors.rightMargin: 10
                spacing: 8
                Image { source: "qrc:/JockerMX/resources/icon-256.png"; Layout.preferredWidth: 28; Layout.preferredHeight: 28; fillMode: Image.PreserveAspectFit; smooth: true }
                Text {
                    text: qsTr("JOCKER<font color='") + Theme.magenta + qsTr("'>-MX</font>"); textFormat: Text.StyledText
                    color: Theme.gold; font.pixelSize: 16; font.weight: Font.Black; font.letterSpacing: 1
                    visible: t.width > 420
                }
                Item { Layout.fillWidth: true }
                component Pill: Rectangle {
                    property string label: ""
                    property color tint: Theme.green
                    property bool on: false
                    signal tapped()
                    visible: on
                    Layout.preferredHeight: 26; Layout.preferredWidth: pl.implicitWidth + 18
                    radius: Theme.panelRadius
                    color: Qt.rgba(tint.r, tint.g, tint.b, 0.18); border.color: tint
                    Text { id: pl; anchors.centerIn: parent; text: parent.label; color: parent.tint; font.pixelSize: 11; font.weight: Font.Black }
                    MouseArea { anchors.fill: parent; anchors.margins: -6; onClicked: parent.tapped() }
                }
                Rectangle {   // micrófono: siempre a mano
                    Layout.preferredHeight: 30; Layout.preferredWidth: 44; radius: 15
                    color: mic.on ? Qt.rgba(1, 0.25, 0.35, mic.talking ? 0.45 : 0.22) : Theme.panel2
                    border.color: mic.on ? Theme.red : Theme.border
                    Text { anchors.centerIn: parent; text: "🎤"; color: mic.on ? Theme.red : Theme.text; font.pixelSize: 16; opacity: mic.on ? 1 : 0.6 }
                    MouseArea { anchors.fill: parent; anchors.margins: -6; onClicked: mic.toggle(); onPressAndHold: { t.page = 5; more.sub = 5 } }
                }
                Pill { label: automix.mixing ? qsTr("AUTO · mezclando") : qsTr("AUTO"); on: automix.enabled; tint: Theme.green; onTapped: t.page = 2 }
                Pill { label: qsTr("REC ") + Theme.formatTime(recorder.seconds).slice(0, 5); on: recorder.recording; tint: Theme.red; onTapped: { t.page = 5; more.sub = 0 } }
                Pill { label: "📻 " + radio.listeners; on: radio.running; tint: Theme.green; onTapped: { t.page = 5; more.sub = 3 } }
                Pill { label: broadcast.state === 2 ? qsTr("EN VIVO") : qsTr("RECONECTANDO"); on: broadcast.onAir; tint: broadcast.state === 2 ? Theme.red : Theme.gold
                       onTapped: { t.page = 5; more.sub = 2 } }
                Item { Layout.preferredWidth: 60; Layout.preferredHeight: 8; visible: t.width > 360
                       VuMeter { anchors.centerIn: parent; width: 6; height: 60; rotation: 90; level: Math.max(deckA.level, deckB.level) } }
                Text { id: clock; color: Theme.dim; font.pixelSize: 13; font.weight: Font.DemiBold
                       Timer { interval: 10000; running: true; repeat: true; triggeredOnStart: true
                               onTriggered: clock.text = Qt.formatTime(new Date(), "hh:mm") } }
            }
        }

        // ---- Páginas
        StackLayout {
            id: pages
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 6
            currentIndex: t.page

            // 0 · Decks + mezclador
            Item {
                GridLayout {
                    anchors.fill: parent
                    flow: t.landscape ? GridLayout.LeftToRight : GridLayout.TopToBottom
                    rows: t.landscape ? 1 : 3
                    columns: t.landscape ? 3 : 1
                    rowSpacing: 6; columnSpacing: 6
                    TouchDeck { deck: deckA; index: 0; Layout.fillWidth: true; Layout.fillHeight: true; onOpenLibrary: t.page = 1 }
                    TouchMixer {
                        horizontal: t.landscape
                        Layout.fillHeight: t.landscape
                        Layout.fillWidth: !t.landscape
                        Layout.preferredWidth: t.landscape ? Math.min(250, Math.max(190, t.width * 0.22)) : -1
                        Layout.preferredHeight: t.landscape ? -1 : 162
                    }
                    TouchDeck { deck: deckB; index: 1; Layout.fillWidth: true; Layout.fillHeight: true; onOpenLibrary: t.page = 1 }
                }
            }
            TouchLibrary { onLoaded: t.page = 0 }
            TouchAutomix {}
            TouchPads {}
            TouchKaraoke {}
            TouchMore { id: more; onOpenMidi: t.openMidi() }
        }

        // ---- Pestañas
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            color: "#1c1d1f"
            Row {
                id: navRow
                anchors.fill: parent
                anchors.margins: 5
                spacing: 5
                Repeater {
                    id: navRep
                    model: [["🎛", qsTr("Decks")], ["🎵", qsTr("Música")], ["🔁", qsTr("Automix")], ["🥁", qsTr("Pads")], ["🎤", qsTr("Karaoke")], ["⋯", qsTr("Más")]]
                    TouchButton {
                        width: (navRow.width - 25) / 6
                        height: navRow.height
                        text: modelData[0]
                        sub: t.width > 520 ? modelData[1] : ""
                        fontSize: 18
                        accent: Theme.gold
                        active: t.page === index
                        onClicked: { if (index === 5 && t.page === 5) more.sub = 0; t.page = index }
                    }
                }
            }
        }
    }
}
