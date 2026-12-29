// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Tirador de fader en relieve (imagen precalculada; aquí sólo se mueve). El tamaño del Item es el del cuerpo, sin sombra.
Item {
    id: cap
    property bool vertical: true        // sentido del recorrido
    property color accent: "transparent"
    implicitWidth: vertical ? 34 : 24
    implicitHeight: vertical ? 24 : 34
    Image {
        readonly property real k: cap.width / (cap.vertical ? 34 : 24)
        readonly property real ky: cap.height / (cap.vertical ? 24 : 34)
        x: -6 * k; y: -6 * ky
        width: cap.width + 12 * k; height: cap.height + 12 * ky
        source: cap.vertical ? "qrc:/JockerMX/resources/ui/cap-v.png" : "qrc:/JockerMX/resources/ui/cap-h.png"
        smooth: true; mipmap: true
    }
    Rectangle {   // tinte de la línea indicadora con el color del deck
        anchors.centerIn: parent
        color: cap.accent
        radius: 1
        width: cap.vertical ? cap.width * 0.80 : cap.width * 0.125
        height: cap.vertical ? cap.height * 0.125 : cap.height * 0.80
    }
}
