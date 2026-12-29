// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX

// Perilla giratoria. Arrastre vertical para ajustar, doble clic para regresar al valor por defecto.
// El cuerpo y el indicador son imágenes compartidas por todas las perillas: al moverla sólo gira el indicador en la GPU.
Item {
    id: root
    property real value: 0
    property real from: -1
    property real to: 1
    property real defaultValue: 0
    property string label: ""
    property color accent: Theme.gold
    property bool bipolar: from < 0
    property int size: 40
    property bool showValue: false      // nombre arriba y valor abajo; si no, el nombre abajo (y el valor mientras se mueve)
    property string valueText: bipolar ? signed(value * 10, 1) : Math.round(norm(value) * 100) + "%"
    signal moved(real v)

    implicitWidth: size + 8
    implicitHeight: size + (showValue ? 25 : (label.length ? 16 : 0))

    function norm(v) { return (v - from) / (to - from) }
    function signed(v, digits) { var t = Math.abs(v).toFixed(digits); return (Number(t) === 0 ? "" : (v > 0 ? "+" : "−")) + t }

    Text {
        id: topLabel
        visible: root.showValue
        anchors.horizontalCenter: parent.horizontalCenter
        height: 12; verticalAlignment: Text.AlignVCenter
        text: root.label
        color: Theme.dim
        font.pixelSize: 10; font.weight: Font.DemiBold; font.letterSpacing: 0.4
    }
    Item {
        id: cv
        width: root.size; height: root.size
        y: root.showValue ? 12 : 0
        anchors.horizontalCenter: parent.horizontalCenter
        TickRing {
            anchors.fill: parent
            value: root.norm(root.value)
            origin: root.bipolar ? root.norm(root.defaultValue) : 0
            accent: root.accent
        }
        Image {
            anchors.centerIn: parent
            width: root.size * 1.02; height: width
            source: "qrc:/JockerMX/resources/ui/knob-base.png"
            smooth: true; mipmap: true
        }
        Image {
            anchors.centerIn: parent
            width: root.size * 1.02; height: width
            source: "qrc:/JockerMX/resources/ui/knob-pointer.png"
            smooth: true; mipmap: true
            rotation: -135 + 270 * root.norm(root.value)
        }
        MouseArea {
            id: ma
            anchors.fill: parent
            property real startY: 0
            property real startV: 0
            cursorShape: Qt.SizeVerCursor
            onPressed: function(m) { startY = m.y; startV = root.value }
            onPositionChanged: function(m) {
                var v = startV + (startY - m.y) / 150 * (root.to - root.from)
                v = Math.max(root.from, Math.min(root.to, v))
                if (root.bipolar && Math.abs(v - root.defaultValue) < 0.02 * (root.to - root.from)) v = root.defaultValue
                root.moved(v)
            }
            onDoubleClicked: root.moved(root.defaultValue)
            onWheel: function(w) {
                var v = root.value + (w.angleDelta.y > 0 ? 1 : -1) * 0.04 * (root.to - root.from)
                root.moved(Math.max(root.from, Math.min(root.to, v)))
            }
        }
    }
    Text {
        visible: root.showValue || root.label.length > 0
        y: cv.y + cv.height + 1
        anchors.horizontalCenter: parent.horizontalCenter
        text: root.showValue || ma.pressed ? root.valueText : root.label
        color: root.showValue || ma.pressed ? Theme.text : Theme.dim
        font.pixelSize: 10
        font.weight: Font.DemiBold
        font.letterSpacing: root.showValue ? 0 : 0.6
    }
}
