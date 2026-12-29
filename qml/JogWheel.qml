// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Plato virtual. Centro: scratch (como tocar el vinilo). Aro exterior: empujar/frenar (pitch bend).
Item {
    id: root
    property var deck
    property color accent: Theme.magenta
    implicitWidth: 190
    implicitHeight: 190

    readonly property real secondsPerTurn: 1.8          // 33⅓ RPM
    readonly property real angle: deck ? (deck.position / secondsPerTurn * 360) % 360 : 0

    readonly property string art: "qrc:/JockerMX/resources/ui/"

    // Base fija: aro metálico y vinilo (el reflejo de la luz no gira con el disco)
    Image { anchors.fill: parent; source: root.art + "jog-base.png"; smooth: true; mipmap: true }
    // Puntos estroboscópicos: giran con la pista
    Image { anchors.fill: parent; source: root.art + "jog-dots.png"; smooth: true; mipmap: true; rotation: root.angle }
    // Anillo luminoso del color del deck
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 0.806; height: width; radius: width / 2
        color: "transparent"
        border.width: 5; border.color: root.accent
        opacity: root.deck && root.deck.playing ? 0.22 : 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 0.792; height: width; radius: width / 2
        color: "transparent"
        border.width: 2; border.color: root.accent
        opacity: root.deck && root.deck.playing ? 1 : 0.28
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }
    // Lo que gira con el disco: etiqueta y marca de posición
    Item {
        id: platter
        anchors.centerIn: parent
        width: parent.width * 0.775; height: width
        rotation: root.angle
        Image {
            anchors.centerIn: parent
            width: parent.width * 0.58; height: width
            source: "qrc:/JockerMX/resources/logo-3d-256.png"
            smooth: true
            mipmap: true
        }
        Rectangle {   // marca de posición
            width: 4; height: platter.height * 0.15; radius: 2
            antialiasing: true
            color: root.accent
            anchors.horizontalCenter: parent.horizontalCenter
            y: platter.height * 0.045
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        property real lastAngle: 0
        property real accum: 0
        property bool scratching: false
        property real lastT: 0

        function angleAt(x, y) { return Math.atan2(y - height / 2, x - width / 2) * 180 / Math.PI }

        onPressed: function(m) {
            if (!root.deck || !root.deck.loaded) return
            var dx = m.x - width / 2, dy = m.y - height / 2
            scratching = Math.sqrt(dx * dx + dy * dy) < width * 0.39
            lastAngle = angleAt(m.x, m.y)
            accum = 0
            lastT = Date.now()
            if (scratching) root.deck.scratchBegin()
            tick.start()
        }
        onPositionChanged: function(m) {
            var a = angleAt(m.x, m.y)
            var d = a - lastAngle
            if (d > 180) d -= 360
            if (d < -180) d += 360
            accum += d
            lastAngle = a
        }
        onReleased: {
            tick.stop()
            if (!root.deck) return
            if (scratching) root.deck.scratchEnd(); else root.deck.nudge(0)
        }
        onWheel: function(w) { if (root.deck) root.deck.beatJump(w.angleDelta.y > 0 ? 0.25 : -0.25) }

        Timer {
            id: tick
            interval: 16; repeat: true
            onTriggered: {
                var now = Date.now()
                var dt = Math.max(1, now - ma.lastT) / 1000
                ma.lastT = now
                var turns = ma.accum / 360
                ma.accum = 0
                if (!root.deck) return
                if (ma.scratching) {
                    root.deck.scratchMove(turns * root.secondsPerTurn / dt)
                } else {
                    root.deck.nudge(Math.max(-0.25, Math.min(0.25, turns / dt * 0.15)))
                }
            }
        }
    }
}
