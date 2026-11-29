// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Layouts

// Video y visuales: vista previa de lo que verá el público, mezcla de video de los dos decks,
// visuales que siguen a la música y efectos de video.
Rectangle {
    id: root
    color: Theme.panel
    radius: 12
    border.color: Theme.border
    readonly property bool narrow: width < 640
    readonly property int bh: uiPrefs.touch ? 40 : 26          // alto de botón
    readonly property int fs: uiPrefs.touch ? 14 : 11
    readonly property var dA: deckA      // (dentro de VideoMixItem «deckA» sería su propia propiedad)
    readonly property var dB: deckB
    readonly property var vis: visuals
    property int tab: startupPanel === "camara" ? 3 : (Stage.anyVideo ? 0 : 1)   // 0 video · 1 visuales · 2 efectos · 3 cámara

    GridLayout {
        anchors.fill: parent
        anchors.margins: 10
        columns: root.narrow ? 1 : 3
        rowSpacing: 8
        columnSpacing: 12

        // ---------- Vista previa (lo que verá el público)
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: !root.narrow
            Layout.preferredHeight: root.narrow ? (root.width - 20) * 9 / 16 + 34 : -1
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Text { text: "PÚBLICO"; color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.5 }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    color: Theme.dim; font.pixelSize: 11
                    text: Stage.videoOut ? "mezcla de video · sigue al crossfader"
                        : Stage.visualsOut ? "visuales · " + visuals.styleNames[visuals.activeStyle] + (visuals.bpm > 0 ? " · " + visuals.bpm.toFixed(0) + " BPM" : "")
                        : ""
                }
                JxButton { Layout.preferredWidth: root.narrow ? 120 : 180; Layout.preferredHeight: root.bh; fontSize: root.fs; accent: Theme.cyan
                           text: Stage.audienceVisible ? "📺  Cerrar" + (root.narrow ? "" : " pantalla") : "📺  Pantalla" + (root.narrow ? "" : " del público")
                           active: Stage.audienceVisible; onClicked: Stage.audienceVisible = !Stage.audienceVisible }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 8
                color: "black"
                border.color: Theme.border
                clip: true
                Item {   // 16:9 centrado
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 8, (parent.height - 8) * 16 / 9)
                    height: width * 9 / 16
                    VideoMixItem {
                        anchors.fill: parent
                        visible: Stage.videoOut
                        deckA: root.dA
                        deckB: root.dB
                        crossfader: mixer.crossfader
                        transition: Stage.videoTransition
                        fill: Stage.videoFill
                        visuals: root.vis
                    }
                    VisualItem {
                        anchors.fill: parent
                        visible: Stage.visualsOut
                        source: root.vis
                    }
                    CameraOverlayItem {
                        anchors.fill: parent
                        visible: camera.onAudience && camera.active
                        source: camera
                    }
                }
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 20
                    wrapMode: Text.WordWrap
                    visible: !Stage.videoOut && !Stage.visualsOut
                    horizontalAlignment: Text.AlignHCenter
                    text: visuals.mode === 2
                          ? "Visuales apagados.\nCarga un video (MP4, MOV, MKV, WebM…) en un deck: la imagen sigue al audio."
                          : "Dale play: los visuales se mueven con la música.\nO carga un video (MP4, MOV, MKV, WebM…) en un deck: la imagen sigue al audio."
                    color: Theme.faint; font.pixelSize: 13
                }
            }
        }

        Rectangle { visible: !root.narrow; Layout.fillHeight: true; width: 1; color: Theme.border }

        // ---------- Controles
        ColumnLayout {
            Layout.preferredWidth: root.narrow ? -1 : (uiPrefs.touch ? 380 : 320)
            Layout.maximumWidth: root.narrow ? 100000 : (uiPrefs.touch ? 380 : 320)
            Layout.fillWidth: root.narrow
            Layout.fillHeight: true
            spacing: 6
            Row {
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: ["Video", "Visuales", "Efectos", "Cámara"]
                    JxButton {
                        width: (parent.width - 12) / 4; height: root.bh; fontSize: root.fs
                        text: modelData + ((index === 2 && visuals.effect > 0) || (index === 3 && camera.active) ? " ●" : "")
                        accent: Theme.cyan; active: root.tab === index; onClicked: root.tab = index
                    }
                }
            }
            Flickable {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentHeight: stack.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                StackLayout {
                    id: stack
                    width: parent.width
                    currentIndex: root.tab

                    // ----- Video: decks y transición
                    ColumnLayout {
                        spacing: 6
                        Row {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: [deckA, deckB]
                                Rectangle {
                                    width: (stack.width - 6) / 2; height: width * 9 / 16
                                    radius: 6
                                    color: "black"
                                    border.color: modelData.hasVideo ? Theme.deckColor(index) : Theme.border
                                    clip: true
                                    VideoItem { anchors.fill: parent; anchors.margins: 1; deck: modelData; fill: Stage.videoFill }
                                    Rectangle {
                                        x: 4; y: 4; width: dl.implicitWidth + 8; height: 16; radius: 4
                                        color: Qt.rgba(0, 0, 0, 0.6)
                                        Text { id: dl; anchors.centerIn: parent; text: modelData.name + (modelData.hasVideo ? "" : " · audio")
                                               color: Theme.deckColor(index); font.pixelSize: 9; font.weight: Font.Bold }
                                    }
                                }
                            }
                        }
                        Text { text: "TRANSICIÓN"; color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
                        Row {
                            spacing: 4
                            Repeater {
                                model: Stage.transitionNames
                                JxButton { width: (stack.width - 8) / 3; height: root.bh; fontSize: root.fs; text: modelData; accent: Theme.magenta
                                           active: Stage.videoTransition === index; onClicked: Stage.videoTransition = index }
                            }
                        }
                        Row {
                            spacing: 4
                            JxButton { width: (stack.width - 4) / 2; height: root.bh; fontSize: root.fs; text: "Llenar pantalla"; accent: Theme.gold
                                       active: Stage.videoFill; onClicked: Stage.videoFill = true }
                            JxButton { width: (stack.width - 4) / 2; height: root.bh; fontSize: root.fs; text: "Ajustar (bandas)"; accent: Theme.gold
                                       active: !Stage.videoFill; onClicked: Stage.videoFill = false }
                        }
                    }

                    // ----- Visuales
                    ColumnLayout {
                        spacing: 6
                        Text { text: "MOSTRAR VISUALES"; color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
                        Row {
                            spacing: 4
                            Repeater {
                                model: visuals.modeNames
                                JxButton { width: (stack.width - 8) / 3; height: root.bh; fontSize: root.fs - 1; text: modelData; accent: Theme.green
                                           active: visuals.mode === index; onClicked: visuals.mode = index }
                            }
                        }
                        Text { text: "ESTILO"; color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
                        Grid {
                            columns: 3
                            spacing: 4
                            Repeater {
                                model: visuals.styleNames
                                JxButton { width: (stack.width - 8) / 3; height: root.bh; fontSize: root.fs; text: modelData; accent: Theme.magenta
                                           active: visuals.activeStyle === index; onClicked: visuals.style = index }
                            }
                            JxButton { width: (stack.width - 8) / 3; height: root.bh; fontSize: root.fs; text: "Siguiente ▸"; accent: Theme.magenta
                                       onClicked: visuals.nextStyle() }
                        }
                        Row {
                            spacing: 4
                            JxButton { width: (stack.width - 4) / 2; height: root.bh; fontSize: root.fs; accent: Theme.gold
                                       text: "Cambio automático"; active: visuals.autoCycle; onClicked: visuals.autoCycle = !visuals.autoCycle }
                            JxButton { width: (stack.width - 4) / 2; height: root.bh; fontSize: root.fs; accent: Theme.gold
                                       text: "Mostrar canción y DJ"; active: visuals.showTitle; onClicked: visuals.showTitle = !visuals.showTitle }
                        }
                        JxField {
                            Layout.fillWidth: true
                            label: "NOMBRE DEL DJ (ARRIBA A LA DERECHA)"
                            placeholder: "DJ …"
                            text: visuals.djName
                            onEdited: (v) => visuals.djName = v
                        }
                        Row {   // medidor en vivo: graves, medios, agudos y golpe
                            spacing: 6
                            Repeater {
                                model: [{n: "GRAVES", v: visuals.bass, c: Theme.red}, {n: "MEDIOS", v: visuals.mid, c: Theme.gold},
                                        {n: "AGUDOS", v: visuals.high, c: Theme.cyan}, {n: "GOLPE", v: visuals.beat, c: Theme.magenta}]
                                Column {
                                    spacing: 2
                                    width: (stack.width - 18) / 4
                                    Rectangle {
                                        width: parent.width; height: 8; radius: 4; color: Theme.bg2
                                        Rectangle { width: parent.width * Math.min(1, modelData.v); height: parent.height; radius: 4; color: modelData.c }
                                    }
                                    Text { text: modelData.n; color: Theme.faint; font.pixelSize: 9; font.weight: Font.Bold }
                                }
                            }
                        }
                    }

                    // ----- Efectos de video
                    ColumnLayout {
                        spacing: 6
                        Text { text: "EFECTO (SOBRE EL VIDEO O LOS VISUALES)"; color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.2 }
                        Grid {
                            columns: 3
                            spacing: 4
                            Repeater {
                                model: visuals.fxNames
                                JxButton { width: (stack.width - 8) / 3; height: root.bh; fontSize: root.fs; text: modelData; accent: Theme.red
                                           active: visuals.effect === index; onClicked: visuals.effect = index }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.dim; font.pixelSize: 11
                            text: "Estrobo y Pulso van al ritmo: usan el BPM del deck que suena (o el golpe del bajo)."
                        }
                    }

                    // ----- Cámara web
                    CameraControls { bh: root.bh; fs: root.fs }
                }
            }
        }
    }
}
