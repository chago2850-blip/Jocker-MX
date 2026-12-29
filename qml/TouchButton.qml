// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import "nav.js" as Nav

// Botón grande para pantallas táctiles y control remoto de TV (flechas mueven el foco, OK pulsa).
Rectangle {
    id: b
    property string text: ""
    property string sub: ""              // segunda línea pequeña
    property color accent: Theme.gold
    property bool active: false
    property bool enabledLook: true
    property int fontSize: 15
    property bool keyDown: false
    signal clicked()
    signal pressed()
    signal released()
    signal longPressed()

    implicitWidth: 72
    implicitHeight: 48
    radius: Theme.controlRadius
    activeFocusOnTab: true
    opacity: enabledLook ? 1 : 0.4
    readonly property bool down: ma.pressed || keyDown
    readonly property color glow: Qt.rgba(accent.r, accent.g, accent.b, down ? 0.60 : 0.42)
    border.color: activeFocus ? "#ffffff" : Theme.edge
    border.width: activeFocus ? 2.5 : 1
    gradient: Gradient {
        GradientStop { position: 0; color: b.active || b.down ? Qt.tint("#3b3d40", b.glow) : "#46494c" }
        GradientStop { position: 1; color: b.active || b.down ? Qt.tint("#2a2b2d", b.glow) : "#333537" }
    }
    Rectangle {   // filo de luz del bisel
        visible: !b.activeFocus
        x: b.radius; y: 1; width: b.width - 2 * b.radius; height: 1
        color: b.down ? "#40000000" : (b.active ? Qt.rgba(b.accent.r, b.accent.g, b.accent.b, 0.55) : Theme.glint)
    }
    Rectangle {   // piloto encendido
        visible: b.active
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: 3
        width: Math.max(14, b.width * 0.36); height: 2; radius: 1
        color: Qt.lighter(b.accent, 1.15)
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 8
        spacing: 1
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: b.text
            color: b.active ? "#ffffff" : "#e4e5e6"
            font.pixelSize: b.fontSize
            font.weight: Font.Bold
            elide: Text.ElideRight
        }
        Text {
            visible: b.sub.length > 0
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: b.sub
            color: Theme.dim
            font.pixelSize: Math.max(9, b.fontSize - 5)
            elide: Text.ElideRight
        }
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        onPressed: b.pressed()
        onReleased: b.released()
        onCanceled: b.released()
        onClicked: b.clicked()
        onPressAndHold: b.longPressed()
    }
    Keys.onPressed: function(e) {
        if (Nav.isOk(e.key)) {
            if (!e.isAutoRepeat) { b.keyDown = true; b.pressed() }
            e.accepted = true
        } else if (Nav.handleArrows(b, e)) {
            e.accepted = true
        }
    }
    Keys.onReleased: function(e) {
        if (Nav.isOk(e.key) && !e.isAutoRepeat && b.keyDown) {
            b.keyDown = false
            b.released()
            b.clicked()
            e.accepted = true
        }
    }
}
