// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Panel mate: degradado muy suave, canto oscuro y filo de luz arriba.
Rectangle {
    id: panel
    radius: Theme.panelRadius
    border.color: Theme.edge
    gradient: Gradient {
        GradientStop { position: 0; color: "#323436" }
        GradientStop { position: 0.10; color: "#2b2d2f" }
        GradientStop { position: 1; color: "#232426" }
    }
    Rectangle { x: panel.radius; y: 1; width: panel.width - 2 * panel.radius; height: 1; color: Theme.glint }
}
