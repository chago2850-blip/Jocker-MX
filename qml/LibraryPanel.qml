// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import JockerMX
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Navegador de música: vistas, carpeta, búsqueda, columnas ordenables y carga a decks.
JxPanel {
    id: root

    function loadToFreeDeck(path) {
        if (!deckA.loaded || !deckA.playing) deckA.load(path)
        else if (!deckB.playing) deckB.load(path)
    }
    function fmtDur(s) {
        if (!s || s <= 0) return "—"
        var m = Math.floor(s / 60), x = Math.floor(s % 60)
        return m + ":" + (x < 10 ? "0" : "") + x
    }
    function fmtWhen(t) {
        if (!t) return ""
        var d = new Date(t * 1000)
        return Qt.formatDateTime(d, "dd/MM hh:mm")
    }

    readonly property var currentPlaylist: {
        var l = library.playlists
        for (var i = 0; i < l.length; ++i) if (l[i].id === library.playlistId) return l[i]
        return null
    }
    readonly property bool inPlaylist: library.view === 4 && currentPlaylist !== null

    // ---- Menú de una pista
    property string menuPath: ""
    property int menuRow: -1
    JxMenu {
        id: trackMenu
        JxMenuItem { text: qsTr("Cargar en deck A"); onTriggered: deckA.load(root.menuPath) }
        JxMenuItem { text: qsTr("Cargar en deck B"); onTriggered: deckB.load(root.menuPath) }
        JxMenu {
            title: qsTr("Cargar en otro deck")
            enabled: mixer.deckCount > 2
            Repeater {
                model: mixer.decks.slice(2, mixer.deckCount)
                JxMenuItem { text: qsTr("Deck ") + modelData.name + (modelData.playing ? "  ▶" : ""); onTriggered: modelData.load(root.menuPath) }
            }
        }
        MenuSeparator { contentItem: Rectangle { implicitHeight: 1; color: Theme.border } }
        JxMenuItem { text: qsTr("➕  Agregar a la cola de Automix"); onTriggered: automix.add([root.menuPath]) }
        JxMenuItem { text: qsTr("⤒  Automix: reproducir a continuación"); onTriggered: automix.addNext([root.menuPath]) }
        JxMenuItem { text: qsTr("🎤  Agregar a karaoke…"); onTriggered: singerPrompt.askFor(root.menuPath) }
        JxMenu {
            id: addToMenu
            title: qsTr("📃  Agregar a lista")
            JxMenuItem { text: qsTr("Nueva lista…"); onTriggered: newPrompt.askFor([root.menuPath]) }
            MenuSeparator { contentItem: Rectangle { implicitHeight: 1; color: Theme.border } }
            Instantiator {
                model: library.playlists
                delegate: JxMenuItem {
                    text: modelData.name + "  (" + modelData.count + ")"
                    onTriggered: library.addToPlaylist(modelData.id, [root.menuPath])
                }
                onObjectAdded: function(i, o) { addToMenu.insertItem(i + 2, o) }
                onObjectRemoved: function(i, o) { addToMenu.removeItem(o) }
            }
        }
        MenuSeparator { visible: root.inPlaylist; height: visible ? implicitHeight : 0; contentItem: Rectangle { implicitHeight: 1; color: Theme.border } }
        JxMenuItem { visible: root.inPlaylist; height: visible ? implicitHeight : 0; text: qsTr("▲  Subir en la lista")
                     onTriggered: library.movePlaylistItem(root.menuRow, root.menuRow - 1) }
        JxMenuItem { visible: root.inPlaylist; height: visible ? implicitHeight : 0; text: qsTr("▼  Bajar en la lista")
                     onTriggered: library.movePlaylistItem(root.menuRow, root.menuRow + 1) }
        JxMenuItem { visible: root.inPlaylist; height: visible ? implicitHeight : 0; text: qsTr("✕  Quitar de la lista")
                     onTriggered: library.removeFromPlaylist(root.menuRow) }
    }
    function openTrackMenu(path, row) { menuPath = path; menuRow = row; trackMenu.popup() }

    // ---- Menú de una lista
    property var menuPlaylist: null
    JxMenu {
        id: playlistMenu
        JxMenuItem { text: qsTr("▶  Reproducir en Automix"); onTriggered: { automix.clear(); automix.add(library.playlistPaths(root.menuPlaylist.id)); automix.enabled = true } }
        JxMenuItem { text: qsTr("➕  Agregar a la cola de Automix"); onTriggered: automix.add(library.playlistPaths(root.menuPlaylist.id)) }
        JxMenuItem { text: qsTr("✎  Renombrar…"); onTriggered: renamePrompt.ask("Renombrar lista", root.menuPlaylist.name, "Renombrar") }
        JxMenuItem { text: qsTr("🗑  Borrar lista"); onTriggered: library.deletePlaylist(root.menuPlaylist.id) }
    }

    JxPrompt {
        id: newPrompt
        property var pending: []
        function askFor(paths) { pending = paths; ask("Nueva lista de reproducción", "", "Crear") }
        onAccepted: function(name) {
            var id = library.createPlaylist(name, pending)
            pending = []
            if (id > 0) library.playlistId = id
        }
    }
    JxPrompt {
        id: singerPrompt
        property string path: ""
        function askFor(p) { path = p; ask("¿Quién canta?", "", "Agregar") }
        onAccepted: function(name) { karaoke.addSinger(name, path, 0) }
    }
    JxPrompt {
        id: renamePrompt
        onAccepted: function(name) { if (root.menuPlaylist) library.renamePlaylist(root.menuPlaylist.id, name) }
    }

    // ---- Carpetas inteligentes e importación
    property var menuSmart: null
    JxPrompt {
        id: smartNamePrompt
        property string rule: ""
        property var editing: null
        function newFrom(r) { editing = null; rule = r; ask(qsTr("Nombre de la carpeta inteligente"), "", qsTr("Siguiente")) }
        onAccepted: function(name) {
            if (rule.trim().length) { var id = library.saveSmartFolder(0, name, rule); if (id > 0) library.smartFolderId = id }
            else { smartRulePrompt.pendingName = name; smartRulePrompt.ask(qsTr("Regla (ej. genre:house bpm:120-128 plays:0 added:30d)"), "", qsTr("Crear")) }
        }
    }
    JxPrompt {
        id: smartRulePrompt
        property string pendingName: ""
        property var editId: 0
        onAccepted: function(rule) {
            var id = library.saveSmartFolder(editId, editId ? root.menuSmart.name : pendingName, rule)
            editId = 0
            if (id > 0) library.smartFolderId = id
        }
    }
    JxPrompt {
        id: smartRenamePrompt
        onAccepted: function(name) { if (root.menuSmart) library.saveSmartFolder(root.menuSmart.id, name, root.menuSmart.rule) }
    }
    JxMenu {
        id: smartMenu
        JxMenuItem { text: qsTr("➕  Agregar a la cola de Automix"); onTriggered: { library.smartFolderId = root.menuSmart.id; automix.add(library.visiblePaths()) } }
        JxMenuItem { text: qsTr("⚙  Cambiar la regla…"); onTriggered: { smartRulePrompt.editId = root.menuSmart.id; smartRulePrompt.ask(qsTr("Regla de «") + root.menuSmart.name + "»", root.menuSmart.rule, qsTr("Guardar")) } }
        JxMenuItem { text: qsTr("✎  Renombrar…"); onTriggered: smartRenamePrompt.ask(qsTr("Renombrar carpeta inteligente"), root.menuSmart.name, qsTr("Renombrar")) }
        JxMenuItem { text: qsTr("🗑  Borrar"); onTriggered: library.deleteSmartFolder(root.menuSmart.id) }
    }
    JxMenu {
        id: importMenu
        Repeater {
            model: library.importSources()
            JxMenuItem { text: (modelData.indexOf("_Serato_") >= 0 ? "Serato:  " : modelData.toLowerCase().endsWith(".nml") ? "Traktor:  " : "Rekordbox:  ") + modelData
                         onTriggered: library.importFrom(modelData) }
        }
        JxMenuItem { text: qsTr("📄  Archivo de Rekordbox (.xml) o Traktor (.nml)…"); onTriggered: importFileDialog.open() }
        JxMenuItem { text: qsTr("📁  Carpeta _Serato_…"); onTriggered: importFolderDialog.open() }
    }
    FileDialog {
        id: importFileDialog
        title: qsTr("Colección de Rekordbox (.xml) o Traktor (collection.nml)")
        nameFilters: [qsTr("Colecciones DJ (*.xml *.nml)"), qsTr("Todos los archivos (*)")]
        onAccepted: library.importFrom(selectedFile.toString())
    }
    FolderDialog {
        id: importFolderDialog
        title: qsTr("Carpeta _Serato_ (en tu carpeta Música o en la raíz del disco)")
        onAccepted: library.importFrom(selectedFolder.toString())
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Elige tu carpeta de música")
        onAccepted: library.folder = selectedFolder.toString()
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 10

        // ---------- Barra lateral (se desplaza si la ventana es baja, para que «Carpeta…» siempre quede a la mano)
        Flickable {
            id: sideScroll
            Layout.preferredWidth: 170
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: sideCol.height
            interactive: contentHeight > height + 1
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollBar { policy: sideScroll.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        ColumnLayout {
            id: sideCol
            width: sideScroll.width - (sideScroll.interactive ? 8 : 0)
            height: Math.max(sideScroll.height, implicitHeight)
            spacing: 4
            Text { text: qsTr("BIBLIOTECA"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.5; Layout.bottomMargin: 4 }
            Repeater {
                model: [ { t: qsTr("🎵  Toda la música"), v: 0 }, { t: qsTr("🕘  Historial"), v: 1 }, { t: qsTr("🔥  Más tocadas"), v: 2 }, { t: qsTr("✨  Agregadas"), v: 3 } ]
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 26
                    radius: Theme.controlRadius
                    color: library.view === modelData.v ? Qt.rgba(0.96, 0.73, 0.26, 0.15) : (ma.containsMouse ? Theme.panel2 : "transparent")
                    border.color: library.view === modelData.v ? Theme.gold : "transparent"
                    Text { anchors.verticalCenter: parent.verticalCenter; x: 10; text: modelData.t; color: library.view === modelData.v ? Theme.gold : Theme.text; font.pixelSize: 13 }
                    MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; onClicked: library.view = modelData.v }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                Text { text: qsTr("LISTAS"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.5; Layout.fillWidth: true }
                JxButton { width: 24; height: 20; Layout.preferredWidth: 24; Layout.preferredHeight: 20; text: "+"; fontSize: 12
                           onClicked: newPrompt.askFor([]) }
            }
            ListView {
                id: plList
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 28
                Layout.preferredHeight: Math.max(28, Math.min(contentHeight, 160))
                clip: true
                spacing: 2
                model: library.playlists
                boundsBehavior: Flickable.StopAtBounds
                delegate: Rectangle {
                    id: plRow
                    width: plList.width
                    height: 26
                    radius: Theme.controlRadius
                    readonly property bool current: library.view === 4 && library.playlistId === modelData.id
                    color: plDrop.containsDrag ? Qt.rgba(0.33, 0.88, 0.54, 0.18)
                           : current ? Qt.rgba(0.96, 0.73, 0.26, 0.15) : (plMa.containsMouse ? Theme.panel2 : "transparent")
                    border.color: plDrop.containsDrag ? Theme.green : (current ? Theme.gold : "transparent")
                    Text { anchors.verticalCenter: parent.verticalCenter; x: 10; width: parent.width - 44; elide: Text.ElideRight
                           text: "📃  " + modelData.name; color: plRow.current ? Theme.gold : Theme.text; font.pixelSize: 13 }
                    Text { anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; anchors.rightMargin: 8
                           text: modelData.count; color: Theme.faint; font.pixelSize: 10 }
                    MouseArea {
                        id: plMa; anchors.fill: parent; hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(m) {
                            if (m.button === Qt.RightButton) { root.menuPlaylist = modelData; playlistMenu.popup() }
                            else library.playlistId = modelData.id
                        }
                    }
                    DropArea {   // soltar una pista sobre la lista la agrega
                        id: plDrop; anchors.fill: parent
                        onDropped: function(d) { if (d.hasText) library.addToPlaylist(modelData.id, [d.text]) }
                    }
                }
                Text { visible: plList.count === 0; text: qsTr("Pulsa + o arrastra\npistas para crear listas"); color: Theme.faint; font.pixelSize: 10; x: 10 }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                Text { text: qsTr("INTELIGENTES"); color: Theme.faint; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1.5; Layout.fillWidth: true }
                JxButton { Layout.preferredWidth: 24; Layout.preferredHeight: 20; text: "+"; fontSize: 12
                           onClicked: smartNamePrompt.newFrom(library.filter) }
            }
            Repeater {
                model: library.smartFolders
                Rectangle {
                    id: sfRow
                    Layout.fillWidth: true
                    Layout.preferredHeight: 24
                    radius: Theme.controlRadius
                    readonly property bool current: library.view === 5 && library.smartFolderId === modelData.id
                    color: current ? Qt.rgba(0.96, 0.73, 0.26, 0.15) : (sfMa.containsMouse ? Theme.panel2 : "transparent")
                    border.color: current ? Theme.gold : "transparent"
                    Text { anchors.verticalCenter: parent.verticalCenter; x: 10; width: parent.width - 16; elide: Text.ElideRight
                           text: "🧠  " + modelData.name; color: sfRow.current ? Theme.gold : Theme.text; font.pixelSize: 13 }
                    MouseArea {
                        id: sfMa; anchors.fill: parent; hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(m) {
                            if (m.button === Qt.RightButton) { root.menuSmart = modelData; smartMenu.popup() }
                            else library.smartFolderId = modelData.id
                        }
                    }
                    ToolTip.visible: sfMa.containsMouse
                    ToolTip.text: modelData.rule
                    ToolTip.delay: 600
                }
            }
            JxButton { text: library.importing ? qsTr("Importando…") : qsTr("⇪  Importar de Rekordbox / Traktor / Serato"); Layout.fillWidth: true
                       fontSize: 10; elideText: true; accent: Theme.cyan; active: library.importing
                       onClicked: if (!library.importing) importMenu.popup() }
            Text { Layout.fillWidth: true; visible: library.importMessage.length > 0 && !library.importing; text: library.importMessage
                   color: Theme.dim; font.pixelSize: 10; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight }
            JxButton { text: qsTr("📁  Carpeta…"); Layout.fillWidth: true; onClicked: folderDialog.open() }
            Text {
                Layout.fillWidth: true
                text: library.folder
                color: Theme.faint; font.pixelSize: 10; elide: Text.ElideMiddle
            }
            Text {
                Layout.fillWidth: true
                text: library.scanning ? (qsTr("Escaneando… ") + library.scanned) : (library.totalCount + qsTr(" pistas"))
                color: library.scanning ? Theme.gold : Theme.dim; font.pixelSize: 11
            }
            JxButton {
                Layout.fillWidth: true
                text: library.analyzing ? (qsTr("Analizando ") + library.analyzedCount + " / " + library.analysisTotal + "  ✕") : qsTr("⚡  Analizar todo")
                accent: Theme.cyan; active: library.analyzing; fontSize: 11
                onClicked: library.analyzing ? library.cancelAnalysis() : library.analyzeAll()
            }
        }
        }

        Rectangle { Layout.fillHeight: true; width: 1; color: Theme.border }

        // ---------- Lista
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6

            RowLayout {     // cabecera de la lista abierta
                visible: root.inPlaylist
                Layout.fillWidth: true
                spacing: 8
                Text { text: "📃  " + (root.currentPlaylist ? root.currentPlaylist.name : ""); color: Theme.gold; font.pixelSize: 15; font.weight: Font.Bold }
                Text { text: (root.currentPlaylist ? root.currentPlaylist.count : 0) + qsTr(" pistas"); color: Theme.dim; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                JxButton { text: qsTr("▶  Reproducir en Automix"); fontSize: 11; Layout.preferredHeight: 26; Layout.preferredWidth: 176; accent: Theme.green; active: true
                           onClicked: { automix.clear(); automix.add(library.playlistPaths(library.playlistId)); automix.enabled = true } }
                JxButton { text: qsTr("➕  A la cola"); fontSize: 11; Layout.preferredHeight: 26; Layout.preferredWidth: 100
                           onClicked: automix.add(library.playlistPaths(library.playlistId)) }
                JxButton { text: "⋯"; fontSize: 13; Layout.preferredHeight: 26; Layout.preferredWidth: 32
                           onClicked: { root.menuPlaylist = root.currentPlaylist; playlistMenu.popup() } }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 32
                    radius: Theme.controlRadius; color: Theme.bg2; border.color: search.activeFocus ? Theme.gold : Theme.border
                    Text { anchors.left: parent.left; anchors.leftMargin: 12; anchors.verticalCenter: parent.verticalCenter; text: "🔍"; color: Theme.dim; font.pixelSize: 14 }
                    TextInput {
                        id: search
                        anchors.fill: parent; anchors.leftMargin: 34; anchors.rightMargin: 12
                        verticalAlignment: TextInput.AlignVCenter
                        color: Theme.text; font.pixelSize: 13
                        selectByMouse: true
                        onTextChanged: library.filter = text
                        Keys.onEscapePressed: { text = ""; focus = false }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Buscar…  (ej. bpm:120-128 key:8A genre:house plays:0 added:30d -remix)"); color: Theme.faint; visible: !search.text.length && !search.activeFocus; font.pixelSize: 13 }
                    }
                }
                Text { text: library.count + qsTr(" resultados"); color: Theme.dim; font.pixelSize: 11 }
                JxButton { text: "⟳"; Layout.preferredWidth: 34; onClicked: library.rescan() }
            }

            // Encabezados ordenables
            RowLayout {
                id: header
                Layout.fillWidth: true
                Layout.leftMargin: 8; Layout.rightMargin: 18
                spacing: 10
                component Head: Text {
                    property string key: ""
                    color: library.sortKey === key && key.length ? Theme.gold : Theme.faint
                    font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1
                    text: label + (library.sortKey === key && key.length ? (library.ascending ? " ▲" : " ▼") : "")
                    property string label: ""
                    elide: Text.ElideRight
                    MouseArea { anchors.fill: parent; enabled: parent.key.length > 0; cursorShape: Qt.PointingHandCursor; onClicked: library.sortBy(parent.key) }
                }
                Head { label: qsTr("CARGAR"); Layout.preferredWidth: 96 }
                Head { label: qsTr("TÍTULO"); key: "title"; Layout.fillWidth: true; Layout.preferredWidth: 30 }
                Head { label: qsTr("ARTISTA"); key: "artist"; Layout.fillWidth: true; Layout.preferredWidth: 22 }
                Head { label: qsTr("ÁLBUM"); key: "album"; Layout.fillWidth: true; Layout.preferredWidth: 18 }
                Head { label: qsTr("GÉNERO"); key: "genre"; Layout.preferredWidth: 84 }
                Head { label: qsTr("BPM"); key: "bpm"; Layout.preferredWidth: 50; horizontalAlignment: Text.AlignRight }
                Head { label: qsTr("TONO"); key: "key"; Layout.preferredWidth: 40 }
                Head { label: qsTr("TIEMPO"); key: "duration"; Layout.preferredWidth: 50; horizontalAlignment: Text.AlignRight }
                Head { label: library.view === 1 ? qsTr("TOCADA") : qsTr("VECES"); key: library.view === 1 ? "" : "plays"; Layout.preferredWidth: library.view === 1 ? 80 : 46; horizontalAlignment: Text.AlignRight }
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: library
                currentIndex: -1
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                delegate: Rectangle {
                    id: row
                    width: ListView.view.width - 10
                    height: 30
                    radius: Theme.controlRadius
                    readonly property bool onA: deckA.filePath === model.path
                    readonly property bool onB: deckB.filePath === model.path
                    color: ListView.isCurrentItem ? Theme.raised : (index % 2 ? "transparent" : Qt.rgba(1, 1, 1, 0.025))
                    border.color: onA ? Theme.magenta : (onB ? Theme.cyan : "transparent")

                    Drag.active: dragArea.drag.active
                    Drag.dragType: Drag.Automatic
                    Drag.supportedActions: Qt.CopyAction
                    Drag.mimeData: { "text/plain": model.path }

                    MouseArea {
                        id: dragArea
                        anchors.fill: parent
                        drag.target: row
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: function(m) {
                            list.currentIndex = index
                            if (m.button === Qt.RightButton) root.openTrackMenu(model.path, index)
                        }
                        onDoubleClicked: function(m) { if (m.button === Qt.LeftButton) root.loadToFreeDeck(model.path) }
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8; anchors.rightMargin: 8
                        spacing: 10
                        Row {
                            Layout.preferredWidth: 96
                            spacing: 4
                            JxButton { width: 30; height: 22; text: "A"; fontSize: 11; accent: Theme.magenta; active: row.onA; onClicked: deckA.load(model.path) }
                            JxButton { width: 30; height: 22; text: "B"; fontSize: 11; accent: Theme.cyan; active: row.onB; onClicked: deckB.load(model.path) }
                            JxButton { width: 26; height: 22; text: "+"; fontSize: 12; accent: Theme.green; onClicked: automix.add([model.path]); onRightClicked: root.openTrackMenu(model.path, index) }
                        }
                        Text { Layout.fillWidth: true; Layout.preferredWidth: 30; text: (model.karaoke ? "🎤 " : "") + (/\.(mp4|m4v|mov|mkv|webm|avi)$/i.test(model.path) ? "🎬 " : "") + model.title; color: Theme.text; font.pixelSize: 13; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; Layout.preferredWidth: 22; text: model.artist; color: Theme.dim; font.pixelSize: 13; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; Layout.preferredWidth: 18; text: model.album; color: Theme.faint; font.pixelSize: 12; elide: Text.ElideRight }
                        Text { Layout.preferredWidth: 84; text: model.genre; color: Theme.faint; font.pixelSize: 12; elide: Text.ElideRight }
                        Text { Layout.preferredWidth: 50; horizontalAlignment: Text.AlignRight; text: model.bpm > 0 ? model.bpm.toFixed(1) : "—"; color: model.bpm > 0 ? Theme.gold : Theme.faint; font.pixelSize: 13 }
                        Text { Layout.preferredWidth: 40; text: model.musicalKey; font.pixelSize: 12
                               font.weight: compat ? Font.Bold : Font.Normal
                               readonly property bool compat: model.musicalKey.length > 0 &&
                                   ((deckA.playing && deckA.keyCompatibleWith(model.musicalKey)) || (deckB.playing && deckB.keyCompatibleWith(model.musicalKey)))
                               color: compat ? Theme.green : Theme.cyan }
                        Text { Layout.preferredWidth: 50; horizontalAlignment: Text.AlignRight; text: root.fmtDur(model.duration); color: Theme.dim; font.pixelSize: 12 }
                        Text { Layout.preferredWidth: library.view === 1 ? 80 : 46; horizontalAlignment: Text.AlignRight
                               text: library.view === 1 ? root.fmtWhen(model.lastPlayed) : (model.plays > 0 ? model.plays : "")
                               color: Theme.faint; font.pixelSize: 11 }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: list.count === 0 && !library.scanning
                    horizontalAlignment: Text.AlignHCenter
                    text: library.filter.length ? (qsTr("Sin resultados para «") + library.filter + "»")
                          : (library.view === 1 ? qsTr("Aún no has tocado nada en esta sesión.")
                          : (library.view === 4 ? qsTr("Esta lista está vacía.\nArrastra pistas sobre su nombre o usa clic derecho → Agregar a lista.")
                          : (library.view === 2 ? qsTr("Aquí aparecerán tus pistas más tocadas.")
                          : qsTr("No hay música en esta carpeta.\nPulsa «Carpeta…» para elegir dónde está tu música (MP3, WAV, FLAC, OGG)."))))
                    color: Theme.faint; font.pixelSize: 13
                }
            }
        }
    }
}
