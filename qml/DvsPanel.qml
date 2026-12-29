// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Vinilos o CD de control (DVS) en modo relativo: el tocadiscos mueve la pista del deck.
Item {
    id: root
    Component.onCompleted: dvs.refreshDevices()

    component Turntable: Rectangle {
        id: tt
        property string deckName
        property color accent
        property bool use
        property bool swap
        property double level
        property double speed
        property bool signal
        property bool present
        property bool locked
        signal toggleUse()
        signal toggleSwap()
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.fillHeight: true
        radius: Theme.controlRadius; color: Theme.bg2; border.color: tt.signal && tt.use ? tt.accent : Theme.border
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 12; spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Text { text: qsTr("DECK ") + tt.deckName; color: tt.accent; font.pixelSize: 16; font.weight: Font.Black; font.letterSpacing: 1.5 }
                Text { text: tt.deckName === "A" ? qsTr("entradas 1-2") : qsTr("entradas 3-4"); color: Theme.faint; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                JxButton { Layout.preferredWidth: 120; Layout.preferredHeight: 26; fontSize: 10; accent: tt.accent; active: tt.use
                           text: tt.use ? qsTr("CONTROLA EL DECK") : qsTr("SIN USAR"); onClicked: tt.toggleUse() }
            }
            // Disco que gira con la velocidad leída
            Item {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 120
                Rectangle {
                    id: disc
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height) - 8; height: width; radius: width / 2
                    color: "#0c0d0e"; border.color: tt.signal ? tt.accent : Theme.border; border.width: 3
                    Repeater {
                        model: 4
                        Rectangle { anchors.centerIn: parent; width: disc.width * (0.85 - index * 0.13); height: width; radius: width / 2
                                    color: "transparent"; border.color: Qt.rgba(1, 1, 1, 0.06) }
                    }
                    Rectangle { anchors.centerIn: parent; width: disc.width * 0.3; height: width; radius: width / 2; color: tt.accent; opacity: 0.85 }
                    Rectangle { x: disc.width / 2 - 2; y: 6; width: 4; height: disc.height * 0.3; radius: 2; color: "white" }
                    property real angle: 0
                    rotation: angle
                    Timer {
                        interval: 33; repeat: true; running: tt.signal
                        onTriggered: disc.angle = (disc.angle + tt.speed * 200 * 0.033 + 360) % 360   // 33⅓ rpm = 200 °/s
                    }
                    Text { anchors.centerIn: parent; text: tt.signal ? (tt.speed >= 0 ? "▶" : "◀") : "—"; color: "white"; font.pixelSize: disc.width * 0.1 }
                }
            }
            GridLayout {
                Layout.fillWidth: true; columns: 2; columnSpacing: 10; rowSpacing: 4
                Text { text: qsTr("SEÑAL"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Rectangle {
                    Layout.fillWidth: true; height: 8; radius: 4; color: Theme.panel2
                    Rectangle { width: parent.width * Math.min(1, tt.level * 2.5); height: parent.height; radius: 4
                                color: tt.signal ? Theme.green : Theme.gold }
                }
                Text { visible: dvs.absolute; text: qsTr("POSICIÓN"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Text { visible: dvs.absolute; font.pixelSize: 12; font.weight: Font.Bold
                       color: tt.locked ? Theme.green : Theme.dim
                       text: tt.locked ? qsTr("leída del disco (la aguja manda)") : qsTr("buscando… (mientras, modo relativo)") }
                Text { text: qsTr("VELOCIDAD"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Text { color: Theme.text; font.pixelSize: 14; font.weight: Font.Bold
                       text: !tt.present ? qsTr("la tarjeta no tiene estas entradas")
                             : tt.signal ? ((tt.speed >= 0 ? "+" : "") + ((tt.speed - (tt.speed >= 0 ? 1 : -1)) * 100).toFixed(1) + " %   (" + (tt.speed >= 0 ? qsTr("adelante") : qsTr("atrás")) + ")")
                             : qsTr("sin aguja / sin disco") }
            }
            JxButton { Layout.fillWidth: true; Layout.preferredHeight: 26; fontSize: 10; active: tt.swap
                       text: tt.swap ? qsTr("⇄ IZQUIERDA/DERECHA INVERTIDAS") : qsTr("⇄ ¿VA AL REVÉS? INVERTIR IZQUIERDA/DERECHA")
                       onClicked: tt.toggleSwap() }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            TouchButton {
                Layout.preferredWidth: 230; Layout.preferredHeight: 50; Layout.alignment: Qt.AlignTop
                text: dvs.on ? qsTr("💿  DVS ENCENDIDO") : qsTr("💿  ENCENDER DVS")
                sub: dvs.on ? (dvs.deviceName || qsTr("tocadiscos de prueba")) + " · " + dvs.channels + qsTr(" canales") : qsTr("vinilos o CD de control")
                fontSize: 15; accent: Theme.cyan; active: dvs.on
                onClicked: dvs.toggle()
            }
            ColumnLayout {
                Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.minimumWidth: 0; Layout.alignment: Qt.AlignTop; spacing: 4
                Text { text: qsTr("ENTRADA DE AUDIO"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Flickable {   // con muchas entradas la lista se desplaza en vez de empujar los platos
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(devFlow.implicitHeight, 82)
                    contentHeight: devFlow.implicitHeight
                    clip: true; boundsBehavior: Flickable.StopAtBounds
                    Flow {
                        id: devFlow; width: parent.width; spacing: 5
                        JxButton { height: 24; width: 120; fontSize: 10; text: qsTr("LA DEL SISTEMA"); active: dvs.device < 0; onClicked: dvs.device = -1 }
                        Repeater {
                            model: dvs.devices
                            JxButton { height: 24; width: Math.min(260, text.length * 6.5 + 24); elideText: true; fontSize: 10; text: modelData
                                       active: dvs.device === index; onClicked: dvs.device = index }
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.alignment: Qt.AlignTop; spacing: 4
                Text { text: qsTr("DISCO DE CONTROL"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                RowLayout {
                    spacing: 5
                    Repeater {
                        model: dvs.carrierNames
                        JxButton { Layout.preferredWidth: 100; Layout.preferredHeight: 24; fontSize: 10; text: modelData
                                   active: dvs.carrier === index; accent: Theme.gold; onClicked: dvs.carrier = index }
                    }
                    JxButton { objectName: "dvsAbsolute"; Layout.preferredWidth: 150; Layout.preferredHeight: 24; fontSize: 10; accent: Theme.green
                               text: dvs.absolute ? qsTr("ABSOLUTO: SÍ (beta)") : qsTr("ABSOLUTO: NO"); active: dvs.absolute
                               tip: qsTr("Lee la posición de la aguja (lado A del disco): al bajarla en otra parte, la pista salta ahí")
                               onClicked: dvs.absolute = !dvs.absolute }
                }
            }
        }
        Text { Layout.fillWidth: true; visible: dvs.errorText.length > 0; text: dvs.errorText; color: Theme.gold; font.pixelSize: 12; wrapMode: Text.WordWrap }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 10
            Turntable { deckName: "A"; accent: Theme.magenta; use: dvs.deckA; swap: dvs.swapA; level: dvs.levelA; speed: dvs.speedA; signal: dvs.signalA; locked: dvs.lockedA
                        present: !dvs.on || dvs.channels >= 2
                        onToggleUse: dvs.deckA = !dvs.deckA; onToggleSwap: dvs.swapA = !dvs.swapA }
            Turntable { deckName: "B"; accent: Theme.cyan; use: dvs.deckB; swap: dvs.swapB; level: dvs.levelB; speed: dvs.speedB; signal: dvs.signalB; locked: dvs.lockedB
                        present: !dvs.on || dvs.channels >= 4
                        onToggleUse: dvs.deckB = !dvs.deckB; onToggleSwap: dvs.swapB = !dvs.swapB }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.faint; font.pixelSize: 11
            text: qsTr("Modo relativo: conecta los tocadiscos (o CDJ) con discos de control Serato o Traktor a una tarjeta con dos entradas estéreo ") +
                  qsTr("(o una sola para el deck A). El disco mueve la pista: velocidad, sentido, scratch y frenar con la mano; al levantar la aguja, la pista se queda donde estaba. ") +
                  qsTr("Usa la entrada de línea (o un previo phono) y que la señal quede en verde. ") +
                  qsTr("Modo absoluto (beta, lado A de Serato CV02 o Traktor MK2): además, la posición de la aguja es la posición de la pista.")
        }
    }
}
