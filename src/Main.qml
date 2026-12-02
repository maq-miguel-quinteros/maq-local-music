import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120
    height: 720
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: qsTr("Maq Local Music")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property color dividerColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
    readonly property color panelTint: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)
    readonly property color subtleHover: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.07)
    readonly property color mutedColor: theme.colors.muted || Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.6)
    readonly property bool typing: searchField.activeFocus

    // 0 = Folder tree, 1 = Library, 2 = Playback queue
    property int activePane: 1

    function moveSelection(delta) {
        if (activePane === 0 && folderList.count > 0) {
            const next = Math.max(0, Math.min(folderList.count - 1, folderList.currentIndex + delta))
            folderList.currentIndex = next
            backend.selectFolderRow(next)
        } else if (activePane === 1 && libraryList.count > 0) {
            const base = libraryList.currentIndex < 0 ? 0 : libraryList.currentIndex
            libraryList.currentIndex = Math.max(0, Math.min(libraryList.count - 1, base + delta))
        } else if (activePane === 2 && queueList.count > 0) {
            const base = queueList.currentIndex < 0 ? 0 : queueList.currentIndex
            queueList.currentIndex = Math.max(0, Math.min(queueList.count - 1, base + delta))
        }
    }

    function activateSelection() {
        if (activePane === 0 && folderList.currentIndex >= 0) {
            backend.playFolderRow(folderList.currentIndex)
        } else if (activePane === 1 && libraryList.currentIndex >= 0) {
            backend.playLibraryRow(libraryList.currentIndex)
        } else if (activePane === 2 && queueList.currentIndex >= 0) {
            backend.playQueueRow(queueList.currentIndex)
        }
    }

    function enqueueSelection() {
        if (activePane === 0 && folderList.currentIndex >= 0) {
            backend.enqueueFolderRow(folderList.currentIndex)
        } else if (activePane === 1 && libraryList.currentIndex >= 0) {
            backend.enqueueLibraryRow(libraryList.currentIndex)
        }
    }

    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; enabled: !win.typing; onActivated: backend.togglePlayPause() }
    Shortcut { sequence: "N"; enabled: !win.typing; onActivated: backend.nextTrack() }
    Shortcut { sequence: "P"; enabled: !win.typing; onActivated: backend.previousTrack() }
    Shortcut { sequence: "S"; enabled: !win.typing; onActivated: backend.toggleShuffle() }
    Shortcut { sequence: "L"; enabled: !win.typing; onActivated: backend.cycleRepeat() }
    Shortcut { sequence: "M"; enabled: !win.typing; onActivated: backend.toggleMute() }
    Shortcut { sequence: "/"; enabled: !win.typing; onActivated: searchField.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+F"; onActivated: searchField.forceActiveFocus() }
    Shortcut { sequence: "O"; enabled: !win.typing; onActivated: backend.chooseMusicFolder() }
    Shortcut { sequence: "Ctrl+O"; onActivated: backend.chooseMusicFolder() }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: backend.rescan() }
    Shortcut { sequence: "F5"; onActivated: backend.rescan() }
    Shortcut { sequence: "1"; enabled: !win.typing; onActivated: win.activePane = 0 }
    Shortcut { sequence: "2"; enabled: !win.typing; onActivated: win.activePane = 1 }
    Shortcut { sequence: "3"; enabled: !win.typing; onActivated: win.activePane = 2 }
    Shortcut { sequence: "Up"; enabled: !win.typing; onActivated: win.moveSelection(-1) }
    Shortcut { sequence: "Down"; enabled: !win.typing; onActivated: win.moveSelection(1) }
    Shortcut { sequence: "Right"; enabled: !win.typing && win.activePane === 0; onActivated: backend.expandFolder(folderList.currentIndex) }
    Shortcut { sequence: "Left"; enabled: !win.typing && win.activePane === 0; onActivated: backend.collapseFolder(folderList.currentIndex) }
    Shortcut { sequence: "Return"; enabled: !win.typing; onActivated: win.activateSelection() }
    Shortcut { sequence: "A"; enabled: !win.typing; onActivated: win.enqueueSelection() }
    Shortcut { sequence: "Delete"; enabled: !win.typing && win.activePane === 2 && queueList.currentIndex >= 0; onActivated: backend.removeQueueRow(queueList.currentIndex) }
    Shortcut { sequence: "Shift+C"; enabled: !win.typing; onActivated: backend.clearQueue() }
    Shortcut {
        sequence: "Escape"
        enabled: win.typing || help.opened
        onActivated: {
            if (help.opened) {
                help.close()
            } else if (searchField.text.length > 0) {
                searchField.clear()
            } else {
                searchField.focus = false
            }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Optional error banner
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? 40 : 0
                visible: backend.statusError.length > 0
                color: theme.colors.red || "#f7768e"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12
                    spacing: 12

                    Label {
                        Layout.fillWidth: true
                        text: backend.statusError
                        color: "#000000"
                        elide: Text.ElideRight
                        font.pixelSize: 13
                    }

                    Button {
                        text: qsTr("Dismiss")
                        flat: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.clearError()
                    }
                }
            }

            // Main 3-pane workspace: Folder Tree | Library | Current Queue
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // 1. Folder Tree Pane
                Rectangle {
                    Layout.preferredWidth: 268
                    Layout.minimumWidth: 220
                    Layout.fillHeight: true
                    color: win.panelTint

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        // Folder Tree Header
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.margins: 12
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: 3
                                Layout.preferredHeight: 16
                                radius: 2
                                color: win.activePane === 0 ? theme.accent : "transparent"
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Folders")
                                font.pixelSize: 15
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Button {
                                objectName: "addFolderButton"
                                text: qsTr("Add")
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                padding: 6
                                onClicked: backend.chooseMusicFolder()
                            }

                            Button {
                                objectName: "rescanButton"
                                text: "↻"
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                padding: 6
                                enabled: backend.rootFolders.length > 0 && !backend.scanning
                                onClicked: backend.rescan()
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: win.dividerColor
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: folderList
                                objectName: "folderList"
                                anchors.fill: parent
                                anchors.margins: 8
                                clip: true
                                spacing: 2
                                model: backend.folderModel
                                currentIndex: backend.folderModel.selectedRow

                                Connections {
                                    target: backend.folderModel
                                    function onSelectionChanged() {
                                        if (backend.folderModel.selectedRow >= 0)
                                            folderList.currentIndex = backend.folderModel.selectedRow
                                    }
                                }

                                delegate: Rectangle {
                                    id: folderDelegate
                                    required property int index
                                    required property string name
                                    required property string path
                                    required property int depth
                                    required property bool expanded
                                    required property bool hasChildren
                                    required property int trackCount
                                    required property bool isRootAll
                                    required property bool isRootFolder
                                    required property bool selected

                                    width: ListView.view.width
                                    height: 36
                                    radius: Math.min(4, theme.radius)
                                    color: selected
                                           ? theme.colors.selection
                                           : (folderHover.hovered ? win.subtleHover : "transparent")

                                    HoverHandler { id: folderHover }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: {
                                            win.activePane = 0
                                            folderList.currentIndex = folderDelegate.index
                                            backend.selectFolderRow(folderDelegate.index)
                                        }
                                        onDoubleClicked: {
                                            win.activePane = 0
                                            backend.playFolderRow(folderDelegate.index)
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8 + folderDelegate.depth * 14
                                        anchors.rightMargin: 8
                                        spacing: 4

                                        Item {
                                            Layout.preferredWidth: 22
                                            Layout.preferredHeight: 22

                                            Label {
                                                anchors.centerIn: parent
                                                visible: folderDelegate.hasChildren
                                                text: folderDelegate.expanded ? "▾" : (win.rightToLeft ? "◂" : "▸")
                                                font.pixelSize: 13
                                                color: folderDelegate.selected ? theme.accent : win.mutedColor
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                enabled: folderDelegate.hasChildren
                                                onClicked: {
                                                    win.activePane = 0
                                                    backend.toggleFolderExpanded(folderDelegate.index)
                                                }
                                            }
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            horizontalAlignment: Text.AlignLeft
                                            text: folderDelegate.isRootAll ? qsTr("All Music") : folderDelegate.name
                                            elide: Text.ElideRight
                                            font.pixelSize: 13
                                            font.bold: folderDelegate.selected || folderDelegate.isRootAll
                                            color: folderDelegate.selected ? theme.accent : theme.foreground
                                        }

                                        Label {
                                            visible: folderDelegate.trackCount > 0
                                            text: translator.language.length >= 0 ? folderDelegate.trackCount.toLocaleString(Qt.locale(), 'f', 0) : ""
                                            font.pixelSize: 11
                                            color: win.mutedColor
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 22
                                            Layout.preferredHeight: 22
                                            radius: Math.min(4, theme.radius)
                                            visible: folderHover.hovered && folderDelegate.trackCount > 0
                                            color: enqueueFolderMouse.containsMouse ? win.subtleHover : "transparent"

                                            Label {
                                                anchors.centerIn: parent
                                                text: "+"
                                                font.pixelSize: 14
                                                color: theme.foreground
                                            }
                                            MouseArea {
                                                id: enqueueFolderMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                onClicked: backend.enqueueFolderRow(folderDelegate.index)
                                            }
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 22
                                            Layout.preferredHeight: 22
                                            radius: Math.min(4, theme.radius)
                                            visible: folderHover.hovered && folderDelegate.isRootFolder
                                            color: removeRootMouse.containsMouse ? win.subtleHover : "transparent"

                                            Label {
                                                anchors.centerIn: parent
                                                text: "×"
                                                font.pixelSize: 14
                                                color: theme.foreground
                                            }
                                            MouseArea {
                                                id: removeRootMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                onClicked: backend.removeRootFolder(folderDelegate.path)
                                            }
                                        }
                                    }
                                }
                            }

                            ColumnLayout {
                                anchors.centerIn: parent
                                width: parent.width - 32
                                spacing: 10
                                visible: backend.rootFolders.length === 0

                                Label {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.Wrap
                                    text: qsTr("No music folders added yet")
                                    color: win.mutedColor
                                    font.pixelSize: 13
                                }

                                Button {
                                    id: emptyChooseFolderButton
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("Choose Music Folder")
                                    highlighted: true
                                    Material.roundedScale: theme.radius
                                    focusPolicy: Qt.NoFocus
                                    onClicked: backend.chooseMusicFolder()
                                    contentItem: Label {
                                        text: emptyChooseFolderButton.text
                                        font: emptyChooseFolderButton.font
                                        color: theme.accentForeground
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    color: win.dividerColor
                }

                // 2. Library Pane
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        // Library Header & Search
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.margins: 12
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Rectangle {
                                    Layout.preferredWidth: 3
                                    Layout.preferredHeight: 18
                                    radius: 2
                                    color: win.activePane === 1 ? theme.accent : "transparent"
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 120
                                    spacing: 2

                                    Label {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignLeft
                                        text: backend.selectedFolder.length > 0
                                              ? backend.selectedFolderName
                                              : qsTr("Library")
                                        font.pixelSize: 16
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignLeft
                                        text: backend.scanning && backend.scanTotal > 0
                                              ? qsTr("Scanning %1 / %2…").arg(backend.scanDone).arg(backend.scanTotal)
                                              : qsTr("%Ln tracks", "", backend.filteredTrackCount)
                                        font.pixelSize: 12
                                        color: win.mutedColor
                                        elide: Text.ElideRight
                                    }
                                }

                                Button {
                                    id: playAllButton
                                    objectName: "playAllButton"
                                    text: qsTr("Play All")
                                    highlighted: true
                                    Material.roundedScale: theme.radius
                                    focusPolicy: Qt.NoFocus
                                    enabled: backend.filteredTrackCount > 0
                                    onClicked: backend.playAllFiltered()
                                    contentItem: Label {
                                        text: playAllButton.text
                                        font: playAllButton.font
                                        color: theme.accentForeground
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }

                                Button {
                                    objectName: "enqueueAllButton"
                                    text: qsTr("Enqueue")
                                    Material.roundedScale: theme.radius
                                    focusPolicy: Qt.NoFocus
                                    enabled: backend.filteredTrackCount > 0
                                    onClicked: backend.enqueueAllFiltered()
                                }
                            }

                            TextField {
                                id: searchField
                                objectName: "searchField"
                                Layout.fillWidth: true
                                placeholderText: qsTr("Search tracks…")
                                text: backend.searchQuery
                                horizontalAlignment: Text.AlignLeft
                                onTextEdited: backend.searchQuery = text
                                onActiveFocusChanged: {
                                    if (activeFocus)
                                        win.activePane = 1
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: win.dividerColor
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: libraryList
                                objectName: "libraryList"
                                anchors.fill: parent
                                anchors.margins: 8
                                clip: true
                                spacing: 2
                                model: backend.libraryModel

                                delegate: Rectangle {
                                    id: libDelegate
                                    required property int index
                                    required property string path
                                    required property string title
                                    required property string subtitle
                                    required property string durationText

                                    readonly property bool isPlayingTrack: backend.currentPath === path && backend.hasCurrentTrack
                                    readonly property bool isCurrentRow: ListView.isCurrentItem && win.activePane === 1

                                    width: ListView.view.width
                                    height: 48
                                    radius: Math.min(4, theme.radius)
                                    color: isCurrentRow
                                           ? theme.colors.selection
                                           : (libHover.hovered ? win.subtleHover : "transparent")

                                    HoverHandler { id: libHover }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: {
                                            win.activePane = 1
                                            libraryList.currentIndex = libDelegate.index
                                        }
                                        onDoubleClicked: {
                                            win.activePane = 1
                                            backend.playLibraryRow(libDelegate.index)
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 10
                                        spacing: 10

                                        Label {
                                            Layout.preferredWidth: 18
                                            horizontalAlignment: Text.AlignHCenter
                                            text: libDelegate.isPlayingTrack ? (backend.playing ? "▶" : "❚❚") : ""
                                            color: theme.accent
                                            font.pixelSize: 12
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2

                                            Label {
                                                Layout.fillWidth: true
                                                horizontalAlignment: Text.AlignLeft
                                                text: libDelegate.title
                                                elide: Text.ElideRight
                                                font.pixelSize: 14
                                                font.bold: libDelegate.isPlayingTrack
                                                color: libDelegate.isPlayingTrack ? theme.accent : theme.foreground
                                            }

                                            Label {
                                                Layout.fillWidth: true
                                                horizontalAlignment: Text.AlignLeft
                                                visible: libDelegate.subtitle.length > 0
                                                text: libDelegate.subtitle
                                                elide: Text.ElideRight
                                                font.pixelSize: 12
                                                color: win.mutedColor
                                            }
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 26
                                            Layout.preferredHeight: 26
                                            radius: Math.min(4, theme.radius)
                                            visible: libHover.hovered
                                            color: enqueueLibMouse.containsMouse ? win.subtleHover : "transparent"

                                            Label {
                                                anchors.centerIn: parent
                                                text: "+"
                                                font.pixelSize: 15
                                                color: theme.foreground
                                            }
                                            MouseArea {
                                                id: enqueueLibMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                onClicked: backend.enqueueLibraryRow(libDelegate.index)
                                            }
                                        }

                                        Label {
                                            text: libDelegate.durationText
                                            font.pixelSize: 12
                                            color: win.mutedColor
                                        }
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                width: parent.width - 48
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                visible: libraryList.count === 0
                                text: backend.rootFolders.length === 0
                                      ? qsTr("Add a music folder (O) to build your library")
                                      : (backend.searchQuery.length > 0
                                         ? qsTr("No tracks match your search")
                                         : (backend.scanning
                                            ? qsTr("Scanning music folder…")
                                            : qsTr("No audio tracks found in this folder")))
                                color: win.mutedColor
                                font.pixelSize: 14
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    color: win.dividerColor
                }

                // 3. Current Playback Queue Pane
                Rectangle {
                    Layout.preferredWidth: 300
                    Layout.minimumWidth: 240
                    Layout.fillHeight: true
                    color: win.panelTint

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.margins: 12
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: 3
                                Layout.preferredHeight: 16
                                radius: 2
                                color: win.activePane === 2 ? theme.accent : "transparent"
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Playing Queue")
                                    font.pixelSize: 15
                                    font.bold: true
                                    elide: Text.ElideRight
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("%Ln tracks", "", backend.queueCount)
                                    font.pixelSize: 11
                                    color: win.mutedColor
                                    elide: Text.ElideRight
                                }
                            }

                            Button {
                                objectName: "clearQueueButton"
                                text: qsTr("Clear")
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                enabled: backend.queueCount > 0
                                onClicked: backend.clearQueue()
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: win.dividerColor
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: queueList
                                objectName: "queueList"
                                anchors.fill: parent
                                anchors.margins: 8
                                clip: true
                                spacing: 2
                                model: backend.queueModel

                                delegate: Rectangle {
                                    id: queueDelegate
                                    required property int index
                                    required property string title
                                    required property string subtitle
                                    required property string durationText
                                    required property bool current

                                    readonly property bool isSelectedRow: ListView.isCurrentItem && win.activePane === 2

                                    width: ListView.view.width
                                    height: 46
                                    radius: Math.min(4, theme.radius)
                                    color: current
                                           ? theme.colors.selection
                                           : (isSelectedRow
                                              ? win.subtleHover
                                              : (queueHover.hovered ? win.subtleHover : "transparent"))

                                    HoverHandler { id: queueHover }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: {
                                            win.activePane = 2
                                            queueList.currentIndex = queueDelegate.index
                                        }
                                        onDoubleClicked: {
                                            win.activePane = 2
                                            backend.playQueueRow(queueDelegate.index)
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 8
                                        spacing: 6

                                        Label {
                                            Layout.preferredWidth: 16
                                            horizontalAlignment: Text.AlignHCenter
                                            text: queueDelegate.current ? (backend.playing ? "▶" : "❚❚") : (queueDelegate.index + 1).toString()
                                            font.pixelSize: 11
                                            color: queueDelegate.current ? theme.accent : win.mutedColor
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 1

                                            Label {
                                                Layout.fillWidth: true
                                                horizontalAlignment: Text.AlignLeft
                                                text: queueDelegate.title
                                                elide: Text.ElideRight
                                                font.pixelSize: 13
                                                font.bold: queueDelegate.current
                                                color: queueDelegate.current ? theme.accent : theme.foreground
                                            }

                                            Label {
                                                Layout.fillWidth: true
                                                horizontalAlignment: Text.AlignLeft
                                                visible: queueDelegate.subtitle.length > 0
                                                text: queueDelegate.subtitle
                                                elide: Text.ElideRight
                                                font.pixelSize: 11
                                                color: win.mutedColor
                                            }
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 22
                                            Layout.preferredHeight: 22
                                            radius: Math.min(4, theme.radius)
                                            visible: queueHover.hovered && queueDelegate.index > 0
                                            color: moveUpMouse.containsMouse ? win.subtleHover : "transparent"
                                            Label { anchors.centerIn: parent; text: "↑"; font.pixelSize: 12; color: theme.foreground }
                                            MouseArea { id: moveUpMouse; anchors.fill: parent; hoverEnabled: true; onClicked: backend.moveQueueRow(queueDelegate.index, queueDelegate.index - 1) }
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 22
                                            Layout.preferredHeight: 22
                                            radius: Math.min(4, theme.radius)
                                            visible: queueHover.hovered && queueDelegate.index + 1 < backend.queueCount
                                            color: moveDownMouse.containsMouse ? win.subtleHover : "transparent"
                                            Label { anchors.centerIn: parent; text: "↓"; font.pixelSize: 12; color: theme.foreground }
                                            MouseArea { id: moveDownMouse; anchors.fill: parent; hoverEnabled: true; onClicked: backend.moveQueueRow(queueDelegate.index, queueDelegate.index + 1) }
                                        }

                                        Rectangle {
                                            Layout.preferredWidth: 22
                                            Layout.preferredHeight: 22
                                            radius: Math.min(4, theme.radius)
                                            visible: queueHover.hovered
                                            color: removeQueueMouse.containsMouse ? win.subtleHover : "transparent"
                                            Label { anchors.centerIn: parent; text: "×"; font.pixelSize: 14; color: theme.foreground }
                                            MouseArea { id: removeQueueMouse; anchors.fill: parent; hoverEnabled: true; onClicked: backend.removeQueueRow(queueDelegate.index) }
                                        }

                                        Label {
                                            visible: !queueHover.hovered
                                            text: queueDelegate.durationText
                                            font.pixelSize: 11
                                            color: win.mutedColor
                                        }
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                width: parent.width - 32
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                visible: queueList.count === 0
                                text: qsTr("Queue is empty")
                                color: win.mutedColor
                                font.pixelSize: 13
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: win.dividerColor
            }

            // Bottom Player Bar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 86
                color: theme.background

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 16

                    // Current track info
                    RowLayout {
                        Layout.preferredWidth: 260
                        spacing: 12

                        Rectangle {
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                            radius: theme.radius
                            color: backend.hasCurrentTrack ? theme.accent : theme.colors.selection

                            Label {
                                anchors.centerIn: parent
                                text: "♫"
                                font.pixelSize: 22
                                color: backend.hasCurrentTrack ? theme.accentForeground : win.mutedColor
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                objectName: "nowPlayingTitle"
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignLeft
                                text: backend.hasCurrentTrack ? backend.currentTitle : qsTr("Nothing playing")
                                font.pixelSize: 14
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Label {
                                objectName: "nowPlayingSubtitle"
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignLeft
                                text: {
                                    if (!backend.hasCurrentTrack)
                                        return qsTr("Select a track to play")
                                    if (backend.currentArtist.length > 0 && backend.currentAlbum.length > 0)
                                        return backend.currentArtist + " · " + backend.currentAlbum
                                    if (backend.currentArtist.length > 0)
                                        return backend.currentArtist
                                    if (backend.currentAlbum.length > 0)
                                        return backend.currentAlbum
                                    return ""
                                }
                                font.pixelSize: 12
                                color: win.mutedColor
                                elide: Text.ElideRight
                            }
                        }
                    }

                    // Transport controls & seek bar
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 8

                            Button {
                                objectName: "shuffleButton"
                                text: qsTr("Shuffle")
                                flat: !backend.shuffle
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                font.pixelSize: 12
                                onClicked: backend.toggleShuffle()
                            }

                            Button {
                                objectName: "prevButton"
                                text: "⏮"
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                enabled: backend.queueCount > 0
                                onClicked: backend.previousTrack()
                            }

                            Button {
                                id: playPauseButton
                                objectName: "playPauseButton"
                                text: backend.playing ? qsTr("Pause") : qsTr("Play")
                                highlighted: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                onClicked: backend.togglePlayPause()
                                contentItem: Label {
                                    text: playPauseButton.text
                                    font: playPauseButton.font
                                    color: theme.accentForeground
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Button {
                                objectName: "nextButton"
                                text: "⏭"
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                enabled: backend.queueCount > 0
                                onClicked: backend.nextTrack()
                            }

                            Button {
                                objectName: "repeatButton"
                                text: backend.repeatMode === 2
                                      ? qsTr("Repeat 1")
                                      : (backend.repeatMode === 1 ? qsTr("Repeat All") : qsTr("Repeat"))
                                flat: backend.repeatMode === 0
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                font.pixelSize: 12
                                onClicked: backend.cycleRepeat()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Label {
                                objectName: "positionLabel"
                                text: backend.positionText
                                font.pixelSize: 11
                                color: win.mutedColor
                            }

                            Slider {
                                id: seekSlider
                                objectName: "seekSlider"
                                Layout.fillWidth: true
                                from: 0
                                to: Math.max(1, backend.durationMs)
                                enabled: backend.hasCurrentTrack && backend.durationMs > 0
                                focusPolicy: Qt.NoFocus
                                onMoved: backend.seek(Math.round(value))

                                Connections {
                                    target: backend
                                    function onPositionChanged() {
                                        if (!seekSlider.pressed)
                                            seekSlider.value = backend.positionMs
                                    }
                                    function onCurrentTrackChanged() {
                                        if (!seekSlider.pressed)
                                            seekSlider.value = backend.positionMs
                                    }
                                }
                            }

                            Label {
                                objectName: "durationLabel"
                                text: backend.durationText
                                font.pixelSize: 11
                                color: win.mutedColor
                            }
                        }
                    }

                    // Volume & shortcuts
                    RowLayout {
                        Layout.preferredWidth: 200
                        spacing: 6

                        Button {
                            objectName: "muteButton"
                            text: backend.muted ? qsTr("Muted") : qsTr("Vol")
                            flat: !backend.muted
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            font.pixelSize: 12
                            onClicked: backend.toggleMute()
                        }

                        Slider {
                            id: volumeSlider
                            objectName: "volumeSlider"
                            Layout.fillWidth: true
                            from: 0
                            to: 1
                            value: backend.volume
                            focusPolicy: Qt.NoFocus
                            onMoved: backend.volume = value

                            Connections {
                                target: backend
                                function onVolumeChanged() {
                                    if (!volumeSlider.pressed)
                                        volumeSlider.value = backend.volume
                                }
                            }
                        }

                        Button {
                            objectName: "helpButton"
                            text: "?"
                            flat: true
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            onClicked: help.opened ? help.close() : help.open()
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Keyboard Shortcuts")
                font.pixelSize: 16
                font.bold: true
                Layout.bottomMargin: 6
            }

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Play or pause") },
                    { keys: "N / P", action: qsTr("Next or previous track") },
                    { keys: "S / L", action: qsTr("Toggle shuffle / cycle repeat") },
                    { keys: "M", action: qsTr("Mute or unmute") },
                    { keys: "1 / 2 / 3", action: qsTr("Focus folders, library, or queue") },
                    { keys: "Up / Down", action: qsTr("Move selection") },
                    { keys: "Left / Right", action: qsTr("Collapse or expand folder") },
                    { keys: "Return", action: qsTr("Play selected folder, track, or queue item") },
                    { keys: "A", action: qsTr("Append selected track or folder to queue") },
                    { keys: "Delete", action: qsTr("Remove selected item from queue") },
                    { keys: "Shift+C", action: qsTr("Clear queue") },
                    { keys: "/", action: qsTr("Search library") },
                    { keys: "O", action: qsTr("Add music folder") },
                    { keys: "R", action: qsTr("Rescan library") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 110
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
