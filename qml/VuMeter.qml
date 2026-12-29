// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Medidor de nivel vertical con LED. Dos degradados fijos y un recorte: el nivel sólo cambia una altura.
Item {
    id: root
    property real level: 0          // amplitud lineal 0..1+
    implicitWidth: 8
    implicitHeight: 120
    readonly property real db: level > 0.00001 ? 20 * Math.log(level) / Math.LN10 : -90
    readonly property real fill: Math.max(0, Math.min(1, (db + 48) / 48))

    component Leds: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.red }
            GradientStop { position: 0.11; color: Theme.red }
            GradientStop { position: 0.112; color: Theme.gold }
            GradientStop { position: 0.28; color: Theme.gold }
            GradientStop { position: 0.282; color: Theme.green }
            GradientStop { position: 1; color: "#3da868" }
        }
    }
    Rectangle { anchors.fill: parent; anchors.margins: -2; radius: 2; color: "#0d0e0f"; border.color: "#08090a" }
    Leds { anchors.fill: parent; opacity: 0.14 }
    Item {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: Math.round(root.height * root.fill / 4) * 4      // de LED en LED
        clip: true
        Leds { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: root.height }
    }
    Image {
        anchors.fill: parent
        source: "qrc:/JockerMX/resources/ui/meter-gaps.png"
        fillMode: Image.Tile; verticalAlignment: Image.AlignBottom
        smooth: false
    }
}
