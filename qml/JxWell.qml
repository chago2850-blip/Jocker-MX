// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Pantalla hundida en el panel: formas de onda, título, medidores.
Rectangle {
    id: well
    radius: Theme.controlRadius
    border.color: "#08090a"
    gradient: Gradient {
        GradientStop { position: 0; color: "#0b0c0d" }
        GradientStop { position: 0.25; color: "#121314" }
        GradientStop { position: 1; color: "#17181a" }
    }
    Rectangle { x: well.radius; y: well.height; width: well.width - 2 * well.radius; height: 1; color: "#1fffffff" }
}
