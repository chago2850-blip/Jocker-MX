// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Fader de pitch vertical (arriba = más lento, como en los platos; centro = 0 %).
Item {
    id: root
    property real value: 0            // -1..1
    property color accent: Theme.gold
    signal moved(real v)
    implicitWidth: 34
    implicitHeight: 200

    Repeater {     // marcas a los dos lados del riel
        model: 34
        Rectangle {
            readonly property int step: index >> 1
            readonly property bool major: step % 4 === 0
            width: major ? 9 : 5; height: 1
            x: index % 2 ? root.width / 2 + 5 : root.width / 2 - 5 - width
            y: Math.round(10 + step * (root.height - 20) / 16)
            color: step === 8 ? Theme.gold : "#ffffff"
            opacity: step === 8 ? 1 : (major ? 0.5 : 0.24)
        }
    }
    Rectangle {   // riel hundido
        anchors.horizontalCenter: parent.horizontalCenter
        width: 6; radius: 3
        anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.topMargin: 6; anchors.bottomMargin: 6
        color: "#0a0b0c"
        border.color: "#3a3c3f"
    }
    FaderCap {
        id: cap
        width: root.width; height: 24
        y: 10 + (root.value + 1) / 2 * (root.height - 20) - height / 2
        accent: Math.abs(root.value) < 0.001 ? Theme.gold : root.accent
    }
    MouseArea {
        anchors.fill: parent
        property real grabOffset: 0
        onPressed: function(m) { grabOffset = m.y - (cap.y + cap.height / 2) ; if (Math.abs(grabOffset) > 12) grabOffset = 0 }
        onPositionChanged: function(m) {
            var v = ((m.y - grabOffset) - 10) / (root.height - 20) * 2 - 1
            v = Math.max(-1, Math.min(1, v))
            if (Math.abs(v) < 0.015) v = 0
            root.moved(v)
        }
        onDoubleClicked: root.moved(0)
    }
}
