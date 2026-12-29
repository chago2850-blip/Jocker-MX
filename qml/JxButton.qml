// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import JockerMX

// Botón estilo controlador: retroiluminado cuando está activo.
Rectangle {
    id: root
    property string text: ""
    property bool active: false
    property color accent: Theme.gold
    property int fontSize: 12
    property bool bold: true
    property bool enabledLook: true
    property string tip: ""          // ayuda al pasar el ratón
    property bool elideText: false   // textos largos (p. ej. nombres de tarjetas de sonido)
    signal clicked()
    signal pressed()
    signal released()
    signal rightClicked()

    implicitWidth: 64
    implicitHeight: 32
    radius: Theme.controlRadius
    border.color: Theme.edge
    opacity: enabledLook ? 1.0 : 0.45
    readonly property color glow: Qt.rgba(accent.r, accent.g, accent.b, area.pressed ? 0.60 : 0.46)
    gradient: Gradient {
        GradientStop { position: 0; color: root.active || area.pressed ? Qt.tint("#3b3d40", root.glow) : (area.containsMouse ? "#55585b" : "#46494c") }
        GradientStop { position: 1; color: root.active || area.pressed ? Qt.tint("#2a2b2d", root.glow) : (area.containsMouse ? "#424547" : "#343638") }
    }

    Rectangle {   // filo de luz del bisel (se apaga al hundirse)
        x: root.radius; y: 1; width: root.width - 2 * root.radius; height: 1
        color: area.pressed ? "#40000000" : (root.active ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.55) : Theme.glint)
    }
    Rectangle {   // piloto encendido
        visible: root.active
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: 2
        width: Math.min(root.width - 10, Math.max(12, root.width * 0.42)); height: 2; radius: 1
        color: Qt.lighter(root.accent, 1.15)
    }
    Text {
        anchors.centerIn: parent
        text: root.text
        color: root.active ? "#ffffff" : "#e4e5e6"
        font.pixelSize: root.fontSize
        font.weight: root.bold ? Font.DemiBold : Font.Normal
        font.letterSpacing: 0.3
        width: root.elideText ? Math.min(implicitWidth, root.width - 8) : implicitWidth
        elide: root.elideText ? Text.ElideRight : Text.ElideNone
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: function(m) { if (m.button === Qt.LeftButton) root.pressed() }
        onReleased: function(m) { if (m.button === Qt.LeftButton) root.released() }
        onClicked: function(m) { if (m.button === Qt.RightButton) root.rightClicked(); else root.clicked() }
    }
    ToolTip.visible: tip !== "" && area.containsMouse
    ToolTip.delay: 600
    ToolTip.text: tip
}
