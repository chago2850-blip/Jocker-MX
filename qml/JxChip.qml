// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Botón plano de la barra superior y las pestañas: gris con bisel; «lit» = encendido en el color «tint».
Rectangle {
    id: chip
    property bool lit: false
    property bool hovered: false
    property color tint: Theme.gold
    radius: Theme.controlRadius
    border.color: Theme.edge
    gradient: Gradient {
        GradientStop { position: 0; color: chip.lit ? Qt.tint("#4a4d50", Qt.rgba(chip.tint.r, chip.tint.g, chip.tint.b, 0.30)) : (chip.hovered ? "#54575a" : "#434649") }
        GradientStop { position: 1; color: chip.lit ? Qt.tint("#303234", Qt.rgba(chip.tint.r, chip.tint.g, chip.tint.b, 0.16)) : (chip.hovered ? "#404346" : "#333537") }
    }
    Rectangle { x: chip.radius; y: 1; width: chip.width - 2 * chip.radius; height: 1; color: Theme.glint }
    Rectangle {   // piloto inferior
        visible: chip.lit
        anchors.bottom: parent.bottom; anchors.bottomMargin: 1; anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width - 2 * chip.radius; height: 2; radius: 1; color: chip.tint
    }
}
