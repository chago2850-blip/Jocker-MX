// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import JockerMX

// Panel de un deck: información, vista general, plato, pitch, transporte, hot cues y loops.
JxPanel {
    id: root
    property var deck
    property bool mirrored: false
    readonly property color accent: Theme.deckColor(deck ? deck.index : 0)

    border.color: dropArea.containsDrag ? accent : Theme.edge
    border.width: dropArea.containsDrag ? 2 : 1

    DropArea {
        id: dropArea
        anchors.fill: parent
        onDropped: function(drop) {
            if (drop.hasUrls && drop.urls.length > 0) root.deck.load(drop.urls[0].toString())
            else if (drop.hasText) root.deck.load(drop.text)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 11
        spacing: 7

        // ---------- Encabezado
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            DeckSelector { deck: root.deck }   // con más de 2 decks: clic para elegir el deck de este lado
            JxWell {     // pantalla del deck: título, artista, tonalidad y tempo
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10; anchors.rightMargin: 10
                    spacing: 10
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            text: root.deck.loading ? qsTr("Analizando…") : (root.deck.loaded ? root.deck.title : qsTr("Arrastra una pista aquí"))
                            color: root.deck.loaded ? Theme.text : Theme.faint
                            font.pixelSize: 16; font.weight: Font.Bold
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.deck.error.length ? root.deck.error : (root.deck.artist.length ? root.deck.artist : (root.deck.loaded ? qsTr("Artista desconocido") : qsTr("o usa los botones A / B del navegador")))
                            color: root.deck.error.length ? Theme.red : Theme.dim
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                    Rectangle {     // video
                        visible: root.deck.hasVideo
                        width: 26; height: 22; radius: Theme.controlRadius
                        color: Qt.rgba(0.25, 0.88, 1, 0.14); border.color: Theme.cyan
                        Text { anchors.centerIn: parent; text: "🎬"; color: Theme.cyan; font.pixelSize: 12 }
                    }
                    Rectangle {     // karaoke (CD+G / letra) y tono del cantante
                        visible: root.deck.hasCdg || root.deck.hasLyrics || root.deck.keyShift !== 0
                        width: kTxt.implicitWidth + 12; height: 22; radius: Theme.controlRadius
                        color: Qt.rgba(1, 0.18, 0.55, 0.14); border.color: Theme.magenta
                        Text {
                            id: kTxt
                            anchors.centerIn: parent
                            text: (root.deck.hasCdg || root.deck.hasLyrics ? "🎤" : "♪") +
                                  (root.deck.keyShift !== 0 ? " " + (root.deck.keyShift > 0 ? "+" : "") + root.deck.keyShift : "")
                            color: Theme.magenta; font.pixelSize: 11; font.weight: Font.Bold
                        }
                    }
                    Rectangle {     // tonalidad (Camelot), verde si combina con el otro deck
                        visible: root.deck.musicalKey.length > 0
                        readonly property var other: mixer.decks[root.deck.index % 2 === 0 ? mixer.rightDeck : mixer.leftDeck]
                        readonly property bool compatible: other.loaded && other.keyCompatibleWith(root.deck.musicalKey)
                        width: Math.max(keyTxt.implicitWidth, keyNm.implicitWidth) + 14; height: 36; radius: Theme.controlRadius
                        color: compatible ? Qt.rgba(0.33, 0.88, 0.54, 0.15) : Theme.panel2
                        border.color: compatible ? Theme.green : Theme.border
                        Column {
                            anchors.centerIn: parent
                            Text { id: keyTxt; anchors.horizontalCenter: parent.horizontalCenter; text: root.deck.musicalKey
                                   color: parent.parent.compatible ? Theme.green : Theme.cyan; font.pixelSize: 15; font.weight: Font.Black }
                            Text { id: keyNm; anchors.horizontalCenter: parent.horizontalCenter; text: root.deck.keyName; color: Theme.dim; font.pixelSize: 9 }
                        }
                    }
                    ColumnLayout {
                        spacing: 0
                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: root.deck.bpm > 0 ? root.deck.bpm.toFixed(2) : "--.--"
                            color: Theme.text; font.pixelSize: 22; font.weight: Font.Bold
                        }
                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: qsTr("BPM  ") + (root.deck.pitchPercent >= 0 ? "+" : "") + root.deck.pitchPercent.toFixed(2) + " %"
                            color: Math.abs(root.deck.pitchPercent) < 0.005 ? Theme.dim : Theme.gold
                            font.pixelSize: 11; font.weight: Font.DemiBold
                        }
                    }
                }
            }
            Grid {      // herramientas de beatgrid
                columns: 3
                spacing: 3
                visible: root.deck.loaded
                JxButton { width: 30; height: 18; text: "½"; fontSize: 10; onClicked: root.deck.bpmHalve() }
                JxButton { width: 30; height: 18; text: "×2"; fontSize: 10; onClicked: root.deck.bpmDouble() }
                JxButton { width: 30; height: 18; text: qsTr("TAP"); fontSize: 8; onClicked: root.deck.tapBpm() }
                JxButton { width: 30; height: 18; text: "◂"; fontSize: 10; onClicked: root.deck.gridShift(-10) }
                JxButton { width: 30; height: 18; text: "⌖"; fontSize: 10; onClicked: root.deck.gridSetBeatHere() }
                JxButton { width: 30; height: 18; text: "▸"; fontSize: 10; onClicked: root.deck.gridShift(10) }
                JxButton { width: 30; height: 18; text: "≈"; fontSize: 11; accent: Theme.cyan
                           visible: root.deck.hasFluidGrid; active: root.deck.fluidGrid
                           tip: qsTr("Fluid BeatGrid: la rejilla sigue el tempo variable de la pista")
                           onClicked: root.deck.fluidGrid = !root.deck.fluidGrid }
                JxButton { width: 30; height: 18; text: qsTr("EST"); fontSize: 8; accent: Theme.cyan
                           visible: root.deck.hasFluidGrid; active: root.deck.stabilizer; enabledLook: root.deck.fluidGrid
                           tip: qsTr("BPM Stabilizer: reproduce a tempo constante una pista de tempo variable")
                           onClicked: root.deck.stabilizer = !root.deck.stabilizer }
            }
        }

        // ---------- Tiempo + indicador de beat
        RowLayout {
            Layout.fillWidth: true
            Text { text: Theme.formatTime(root.deck.position); color: Theme.text; font.pixelSize: 15; font.weight: Font.DemiBold }
            Item { Layout.fillWidth: true
                Text {     // sección actual (intro, cuerpo, break, drop, outro)
                    readonly property var sec: root.deck.sectionIndex >= 0 ? root.deck.sections[root.deck.sectionIndex] : null
                    visible: sec !== null && root.deck.sections.length > 1
                    anchors.right: beatRow.left; anchors.rightMargin: 10; anchors.verticalCenter: parent.verticalCenter
                    text: sec ? sec.name.toUpperCase() : ""
                    color: sec ? Theme.sectionColor(sec.kind) : Theme.faint
                    font.pixelSize: 10; font.weight: Font.Black; font.letterSpacing: 1
                }
                Row {
                    id: beatRow
                    anchors.centerIn: parent
                    spacing: 5
                    Repeater {
                        model: 4
                        Rectangle {
                            width: 18; height: 5; radius: 2
                            readonly property bool lit: root.deck.trackBpm > 0 && ((root.deck.beatIndex % 4) + 4) % 4 === index
                            color: lit ? (index === 0 ? root.accent : Theme.gold) : "#141516"
                            opacity: lit && root.deck.playing ? (1.0 - root.deck.beatPhase * 0.6) : 1.0
                        }
                    }
                }
            }
            Text { text: "-" + Theme.formatTime(root.deck.duration - root.deck.position); color: (root.deck.loaded && root.deck.duration - root.deck.position < 30) ? Theme.red : Theme.dim; font.pixelSize: 15; font.weight: Font.DemiBold }
        }

        // ---------- Vista general
        JxWell {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            WaveformItem {
                anchors.fill: parent; anchors.margins: 2
                anchors.bottomMargin: root.deck.sections.length > 1 ? 9 : 2
                deck: root.deck
                accent: root.accent
            }
            MouseArea {
                anchors.fill: parent
                onPressed: function(m) { root.deck.seekFraction(m.x / width) }
                onPositionChanged: function(m) { if (pressed) root.deck.seekFraction(m.x / width) }
            }
            Item {     // franja de secciones: clic = saltar a esa sección (respetando el compás)
                id: secStrip
                visible: root.deck.sections.length > 1 && root.deck.duration > 0
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.margins: 2
                height: 6
                Repeater {
                    model: root.deck.sections
                    Rectangle {
                        x: secStrip.width * modelData.start / root.deck.duration + 1
                        width: Math.max(2, secStrip.width * (modelData.end - modelData.start) / root.deck.duration - 2)
                        height: secStrip.height; radius: 2
                        color: Theme.sectionColor(modelData.kind)
                        opacity: root.deck.sectionIndex === index ? 1.0 : 0.55
                        MouseArea {
                            anchors.fill: parent; anchors.topMargin: -4
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.deck.jumpToSection(index)
                        }
                    }
                }
            }
        }

        // ---------- Plato + pitch + controles
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            layoutDirection: root.mirrored ? Qt.RightToLeft : Qt.LeftToRight

            ColumnLayout {   // transporte
                spacing: 8
                Layout.alignment: Qt.AlignBottom
                JxButton { text: qsTr("CUE"); Layout.preferredWidth: 72; Layout.preferredHeight: 50; accent: Theme.gold; fontSize: 15
                           active: root.deck.loaded && !root.deck.playing
                           onPressed: root.deck.cueDown(); onReleased: root.deck.cueUp() }
                JxButton { text: root.deck.playing ? "❚❚" : "▶"; Layout.preferredWidth: 72; Layout.preferredHeight: 50; accent: Theme.green; fontSize: 20
                           active: root.deck.playing; onClicked: root.deck.playPause() }
            }
            JogWheel {
                deck: root.deck
                accent: root.accent
                Layout.preferredWidth: Math.min(236, parent.height)
                Layout.preferredHeight: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
            }
            ColumnLayout {
                spacing: 6
                Layout.alignment: Qt.AlignTop
                JxButton { text: qsTr("SYNC"); Layout.preferredWidth: 70; accent: root.accent; active: root.deck.syncLock
                           onClicked: root.deck.sync(); onRightClicked: root.deck.syncLock = !root.deck.syncLock }
                JxButton { text: qsTr("LOCK"); Layout.preferredWidth: 70; accent: root.accent; active: root.deck.syncLock
                           onClicked: root.deck.syncLock = !root.deck.syncLock }
                JxButton { text: qsTr("KEY"); Layout.preferredWidth: 70; accent: Theme.cyan; active: root.deck.keyLock
                           onClicked: root.deck.keyLock = !root.deck.keyLock }
                JxButton { text: "Q"; Layout.preferredWidth: 70; accent: Theme.green; active: root.deck.quantize
                           onClicked: root.deck.quantize = !root.deck.quantize }
                JxButton { text: "±" + Math.round(root.deck.pitchRange * 100) + "%"; Layout.preferredWidth: 70; bold: false
                           onClicked: {
                               var r = [0.08, 0.16, 0.25, 0.5, 1.0]
                               var i = r.indexOf(root.deck.pitchRange)
                               root.deck.pitchRange = r[(i + 1) % r.length]
                           } }
            }
            ColumnLayout {   // interpretación
                spacing: 6
                Layout.alignment: Qt.AlignTop
                JxButton { text: qsTr("REV"); Layout.preferredWidth: 70; accent: Theme.orange; active: root.deck.reverse
                           onClicked: root.deck.reverse = !root.deck.reverse }
                JxButton { text: qsTr("SLIP"); Layout.preferredWidth: 70; accent: Theme.green; active: root.deck.slip || root.deck.slipping
                           onClicked: root.deck.slip = !root.deck.slip }
                JxButton { text: qsTr("FRENO"); Layout.preferredWidth: 70; accent: Theme.magenta; active: root.deck.spinning
                           onClicked: root.deck.brake() }
                JxButton { text: qsTr("⟲ SPIN"); Layout.preferredWidth: 70; accent: Theme.magenta
                           onClicked: root.deck.backspin() }
                JxButton { text: qsTr("CENSURA"); Layout.preferredWidth: 70; accent: Theme.orange; bold: false
                           onPressed: root.deck.censor(true); onReleased: root.deck.censor(false) }
            }
            Item { Layout.fillWidth: true }
            ColumnLayout {
                spacing: 4
                Layout.fillHeight: true
                PitchFader {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 34
                    accent: root.accent
                    value: root.deck.pitch
                    onMoved: function(v) { root.deck.syncLock = false; root.deck.pitch = v }
                }
                Row {
                    spacing: 2
                    JxButton { text: "−"; width: 16; height: 20; fontSize: 11; onPressed: root.deck.nudge(-0.04); onReleased: root.deck.nudge(0) }
                    JxButton { text: "+"; width: 16; height: 20; fontSize: 11; onPressed: root.deck.nudge(0.04); onReleased: root.deck.nudge(0) }
                }
            }
        }

        // ---------- Hot cues
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Text {   // clic = cambiar los pads entre hot cues y slicer
                text: root.deck.padMode === 1 ? qsTr("SLICER") : qsTr("HOT CUE")
                color: root.deck.padMode === 1 ? Theme.orange : Theme.dim
                font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.5; Layout.preferredWidth: 46
                font.underline: padModeArea.containsMouse
                MouseArea { id: padModeArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: root.deck.padMode = root.deck.padMode === 1 ? 0 : 1 }
            }
            Repeater {
                model: 8
                JxButton {
                    id: pad
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    readonly property bool slicer: root.deck.padMode === 1
                    readonly property int slot: root.deck.hotCuePage * 8 + index
                    readonly property bool isSet: root.deck.hotCues.length > slot && root.deck.hotCues[slot] >= 0
                    readonly property string cueName: root.deck.hotCueNames[slot] || ""
                    readonly property string cueColor: root.deck.hotCueColors[slot] || ""
                    text: slicer ? (index + 1) : (isSet && cueName.length ? cueName : (slot + 1))
                    fontSize: !slicer && isSet && cueName.length > 4 ? 9 : 12
                    elideText: true
                    accent: slicer ? Theme.orange : (cueColor.length ? cueColor : Theme.hotColors[slot % 8])
                    active: slicer ? (root.deck.activeSlice === index || (root.deck.activeSlice < 0 && root.deck.playing && root.deck.currentSlice === index)) : isSet
                    onPressed: if (slicer) root.deck.slicePress(index)
                    onReleased: if (slicer) root.deck.sliceRelease()
                    onClicked: if (!slicer) root.deck.hotCue(slot)
                    onRightClicked: if (!slicer && isSet) { cueMenu.slot = slot; cueMenu.popup() }
                }
            }
            JxButton {   // página de pads: 1-8 / 9-16
                Layout.preferredWidth: 38; Layout.preferredHeight: 30; fontSize: 9; bold: false
                visible: root.deck.padMode !== 1
                text: root.deck.hotCuePage === 0 ? "9-16" : "1-8"
                onClicked: root.deck.hotCuePage = root.deck.hotCuePage === 0 ? 1 : 0
            }
            JxMenu {
                id: cueMenu
                property int slot: 0
                JxMenuItem { text: qsTr("✏  Nombre…"); onTriggered: cueNamePrompt.ask(qsTr("Nombre del hot cue ") + (cueMenu.slot + 1), root.deck.hotCueNames[cueMenu.slot] || "", qsTr("Guardar")) }
                JxMenu {
                    title: qsTr("🎨  Color")
                    Repeater {
                        model: ["#ff4646", "#ffa028", "#fae63c", "#50e678", "#3cc8ff", "#5a6eff", "#be5aff", "#ff5ac8", ""]
                        JxMenuItem { text: modelData.length ? "⬤  " + modelData : qsTr("Color de fábrica")
                                     onTriggered: root.deck.setHotCueColor(cueMenu.slot, modelData) }
                    }
                }
                JxMenuItem { text: qsTr("🗑  Borrar"); onTriggered: root.deck.clearHotCue(cueMenu.slot) }
            }
            JxPrompt { id: cueNamePrompt; onAccepted: function(t) { root.deck.setHotCueName(cueMenu.slot, t) } }
        }

        // ---------- Loops y salto de beats
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Text { text: qsTr("LOOP"); color: Theme.dim; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.5; Layout.preferredWidth: 46 }
            Repeater {
                model: [0.5, 1, 2, 4, 8, 16]
                JxButton {
                    Layout.fillWidth: true; Layout.preferredHeight: 28
                    text: modelData === 0.5 ? "½" : modelData
                    accent: Theme.green
                    active: root.deck.loopActive && Math.abs(root.deck.loopBeats - modelData) < 0.001
                    onClicked: root.deck.autoLoop(modelData)
                }
            }
            JxButton { Layout.preferredWidth: 34; Layout.preferredHeight: 28; text: "÷2"; bold: false; onClicked: root.deck.loopHalve() }
            JxButton { Layout.preferredWidth: 34; Layout.preferredHeight: 28; text: "×2"; bold: false; onClicked: root.deck.loopDouble() }
            JxButton {   // guardar el loop activo (POI)
                Layout.preferredWidth: 30; Layout.preferredHeight: 28; text: "💾"; bold: false; fontSize: 13
                enabledLook: root.deck.loopActive
                onClicked: if (root.deck.loopActive) root.deck.saveCurrentLoop("")
            }
            JxButton {   // loops guardados de la pista
                Layout.preferredWidth: 34; Layout.preferredHeight: 28; bold: false; fontSize: 10
                text: root.deck.savedLoops.length + " ▾"
                enabledLook: root.deck.savedLoops.length > 0
                onClicked: if (root.deck.savedLoops.length > 0) loopMenu.popup()
            }
            JxMenu {
                id: loopMenu
                property int target: 0
                Repeater {
                    model: root.deck.savedLoops
                    JxMenuItem { text: "🔁  " + modelData.name + (modelData.beats > 0 ? "  ·  " + modelData.beats + qsTr(" beats") : "")
                                 onTriggered: root.deck.recallLoop(index) }
                }
                JxMenu {
                    title: qsTr("✏  Renombrar")
                    Repeater { model: root.deck.savedLoops
                               JxMenuItem { text: modelData.name; onTriggered: { loopMenu.target = index; loopNamePrompt.ask(qsTr("Nombre del loop"), modelData.name, qsTr("Guardar")) } } }
                }
                JxMenu {
                    title: qsTr("🗑  Borrar")
                    Repeater { model: root.deck.savedLoops
                               JxMenuItem { text: modelData.name; onTriggered: root.deck.deleteLoop(index) } }
                }
            }
            JxPrompt { id: loopNamePrompt; onAccepted: function(t) { root.deck.renameLoop(loopMenu.target, t) } }
            JxButton { Layout.preferredWidth: 30; Layout.preferredHeight: 28; text: "◀"; bold: false; onClicked: root.deck.beatJump(-4) }
            JxButton { Layout.preferredWidth: 30; Layout.preferredHeight: 28; text: "▶"; bold: false; onClicked: root.deck.beatJump(4) }
        }

        // ---------- Stems (IA): voz, batería, bajo, melodía
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Text { text: qsTr("STEMS"); color: Theme.dim; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.5; Layout.preferredWidth: 46 }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                RowLayout {
                    anchors.fill: parent
                    spacing: 6
                    opacity: root.deck.stemsState === 2 ? 1.0 : 0.55
                    Repeater {
                        // i = índice del stem en el deck (el bombo es el 4.º separado de la batería)
                        model: [ { t: qsTr("VOZ"), c: Theme.magenta, i: 0 }, { t: qsTr("BATERÍA"), c: Theme.orange, i: 1, tip: qsTr("Caja, hi-hat y platillos (sin el bombo)") },
                                 { t: qsTr("BOMBO"), c: Theme.red, i: 4, tip: qsTr("Sólo el bombo, separado de la batería") },
                                 { t: qsTr("BAJO"), c: Theme.cyan, i: 2 }, { t: qsTr("MELODÍA"), c: Theme.gold, i: 3 } ]
                        JxButton {
                            Layout.fillWidth: true; Layout.preferredHeight: 28
                            text: modelData.t; fontSize: 10
                            accent: modelData.c
                            tip: modelData.tip || ""
                            active: root.deck.stemOn[modelData.i] === true
                            onClicked: root.deck.toggleStem(modelData.i)
                        }
                    }
                    JxButton { Layout.preferredWidth: 72; Layout.preferredHeight: 28; text: qsTr("ACAPELLA"); fontSize: 9; accent: Theme.magenta
                               active: root.deck.stemOn[0] === true && root.deck.stemOn[1] === false && root.deck.stemOn[2] === false && root.deck.stemOn[3] === false && root.deck.stemOn[4] === false
                               onClicked: root.deck.acapella() }
                    JxButton { Layout.preferredWidth: 82; Layout.preferredHeight: 28; text: qsTr("INSTRUMENTAL"); fontSize: 9; accent: Theme.gold
                               active: root.deck.stemOn[0] === false && root.deck.stemOn[1] === true && root.deck.stemOn[2] === true && root.deck.stemOn[3] === true && root.deck.stemOn[4] === true
                               onClicked: root.deck.instrumental() }
                }
                // Estado de la separación
                Rectangle {
                    visible: root.deck.loaded && root.deck.stemsState !== 2
                    anchors.fill: parent
                    radius: Theme.controlRadius
                    color: Qt.rgba(0.07, 0.07, 0.075, 0.86)
                    border.color: root.deck.stemsState === 3 ? Theme.red : Theme.border
                    Rectangle {
                        visible: root.deck.stemsState === 1
                        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.margins: 1
                        radius: Theme.controlRadius
                        width: (parent.width - 2) * root.deck.stemsProgress
                        color: Qt.rgba(0.96, 0.73, 0.26, 0.25)
                    }
                    Text {
                        anchors.centerIn: parent
                        font.pixelSize: 11; font.weight: Font.DemiBold
                        color: root.deck.stemsState === 3 ? Theme.red : Theme.gold
                        text: root.deck.stemsState === 1 ? (qsTr("🧠  Separando stems con IA… ") + Math.round(root.deck.stemsProgress * 100) + " %")
                            : root.deck.stemsState === 3 ? root.deck.stemsError
                            : (root.deck.stemsAvailable ? qsTr("🧠  Separar voz, batería, bajo y melodía") : qsTr("Modelo de stems no instalado"))
                    }
                    MouseArea { anchors.fill: parent; enabled: root.deck.stemsState === 0 || root.deck.stemsState === 3; onClicked: root.deck.prepareStems() }
                }
            }
        }

        // ---------- Efectos sincronizados al beat
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Text { text: qsTr("FX"); color: Theme.dim; font.pixelSize: 9; font.weight: Font.Bold; font.letterSpacing: 0.5; Layout.preferredWidth: 46 }
            Repeater {
                model: 6
                JxButton {
                    Layout.fillWidth: true; Layout.preferredHeight: 28
                    text: root.deck.fxNames[index + 1]
                    fontSize: 10
                    accent: Theme.orange
                    active: root.deck.fxType === index + 1
                    onClicked: root.deck.toggleFx(index + 1)
                }
            }
            JxButton {
                Layout.preferredWidth: 44; Layout.preferredHeight: 28
                readonly property var steps: [0.25, 0.5, 1, 2, 4, 8]
                text: root.deck.fxBeats < 1 ? (root.deck.fxBeats === 0.25 ? "¼" : "½") : root.deck.fxBeats
                accent: Theme.orange; bold: true
                onClicked: { var i = steps.indexOf(root.deck.fxBeats); root.deck.fxBeats = steps[(i + 1) % steps.length] }
                onRightClicked: { var i = steps.indexOf(root.deck.fxBeats); root.deck.fxBeats = steps[(i + steps.length - 1) % steps.length] }
            }
            Knob { size: 28; from: 0; to: 1; defaultValue: 0.5; bipolar: false; accent: Theme.orange
                   value: root.deck.fxWet; onMoved: function(v) { root.deck.fxWet = v } }
            JxButton {   // efecto CLAP de terceros
                objectName: "pluginButton"
                Layout.preferredWidth: 34; Layout.preferredHeight: 28; fontSize: 14
                text: "🔌"; accent: Theme.orange; active: root.deck.pluginName.length > 0 && !root.deck.pluginBypass
                tip: root.deck.pluginName.length ? qsTr("Plugin: ") + root.deck.pluginName : qsTr("Cargar un efecto CLAP")
                onClicked: pluginPopup.open()
            }
        }
    }
    PluginPopup { id: pluginPopup; deck: root.deck }
}
