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
    title: qsTr("maq-local-music")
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
    property string draggingColumnId: ""
    property bool draggingLibraryTrack: false
    property string draggingLibraryTrackPath: ""
    property string draggingLibraryTrackTitle: ""
    property bool draggingLibraryAlbum: false
    property string draggingLibraryAlbumPath: ""
    property bool draggingQueueRow: false
    property int draggingQueueRowIndex: -1
    property string draggingQueueRowTitle: ""
    property real queueDragPressY: 0
    property point queueDragPosition: Qt.point(0, 0)
    property point libraryDragPosition: Qt.point(0, 0)
    property int columnWidthRevision: 0
    property real previousKeyFeedbackScale: 1
    property real nextKeyFeedbackScale: 1
    property real playPauseKeyFeedbackScale: 1
    property bool playPauseKeyPressed: false
    // Library multi-selection: row index -> true, plus the anchor row for ranges.
    property var librarySelection: ({})
    property int librarySelectionAnchor: -1
    property var draggingLibraryTrackPaths: []

    // 0 = Folder tree, 1 = Library, 2 = Playback queue
    property int activePane: 1

    // Row -> flash color for queue add/remove feedback (green added,
    // red removed, yellow no-op). Cleared by flashTimer.
    property var libraryFlash: ({})
    property var queueFlash: ({})
    // Paths waiting for their red flash to expire before leaving the queue.
    property var pendingDequeues: ({})

    // Accent blended with the playing cover's dominant color, so the
    // player subtly follows the album art. Falls back to the theme accent.
    property color coverAccent: backend.coverColor.length > 0
                                ? mixColors(theme.accent, Qt.color(backend.coverColor), 0.55)
                                : theme.accent

    function mixColors(a, b, t) {
        return Qt.rgba(a.r + (b.r - a.r) * t,
                       a.g + (b.g - a.g) * t,
                       a.b + (b.b - a.b) * t, 1)
    }

    function animateTrackSkip(next) {
        if (next)
            nextSkipAnimation.restart()
        else
            previousSkipAnimation.restart()
    }

    function animatePlayPauseKey() {
        playPauseKeyAnimation.restart()
    }

    SequentialAnimation {
        id: playPauseKeyAnimation
        ParallelAnimation {
            PropertyAction { target: win; property: "playPauseKeyPressed"; value: true }
            NumberAnimation {
                target: win
                property: "playPauseKeyFeedbackScale"
                to: 0.94
                duration: 65
                easing.type: Easing.OutCubic
            }
        }
        ParallelAnimation {
            PropertyAction { target: win; property: "playPauseKeyPressed"; value: false }
            NumberAnimation {
                target: win
                property: "playPauseKeyFeedbackScale"
                to: 1
                duration: 130
                easing.type: Easing.OutCubic
            }
        }
    }

    SequentialAnimation {
        id: previousSkipAnimation
        NumberAnimation {
            target: win
            property: "previousKeyFeedbackScale"
            to: 0.88
            duration: 65
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: win
            property: "previousKeyFeedbackScale"
            to: 1
            duration: 130
            easing.type: Easing.OutCubic
        }
    }

    SequentialAnimation {
        id: nextSkipAnimation
        NumberAnimation {
            target: win
            property: "nextKeyFeedbackScale"
            to: 0.88
            duration: 65
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: win
            property: "nextKeyFeedbackScale"
            to: 1
            duration: 130
            easing.type: Easing.OutCubic
        }
    }

    ListModel { id: libraryColumns }

    function savedColumnWidth(columnId) {
        for (let i = 0; i < libraryColumns.count; ++i) {
            const column = libraryColumns.get(i)
            if (column.columnId === columnId)
                return column.savedWidth
        }
        return 0
    }

    function queueInsertionIndexAt(dropPoint) {
        const local = queueList.mapFromItem(queueDropArea, dropPoint.x, dropPoint.y)
        const contentY = local.y + queueList.contentY
        const row = queueList.indexAt(local.x, contentY)
        if (row < 0) {
            if (contentY <= 0)
                return 0
            const step = 48
            const approximateRow = Math.floor(contentY / step)
            return approximateRow >= queueList.count ? queueList.count : approximateRow + 1
        }
        const delegate = queueList.itemAtIndex(row)
        if (!delegate)
            return row
        const rowTop = row * (delegate.height + queueList.spacing)
        return contentY < rowTop + delegate.height / 2 ? row : row + 1
    }

    function queueReorderDestination(fromRow) {
        const point = queueDropArea.mapFromItem(appContent, queueDragPosition.x, queueDragPosition.y)
        const insertionRow = queueInsertionIndexAt(point)
        const destination = insertionRow > fromRow ? insertionRow - 1 : insertionRow
        return Math.max(0, Math.min(queueList.count - 1, destination))
    }

    function queueInsertionMarkerY() {
        const point = queueDropArea.mapFromItem(appContent, queueDragPosition.x, queueDragPosition.y)
        const insertionRow = queueInsertionIndexAt(point)
        if (insertionRow >= queueList.count)
            return Math.max(0, queueList.contentHeight - queueList.contentY - 2)
        const row = queueList.itemAtIndex(insertionRow)
        return row ? row.y - queueList.contentY : 0
    }

    function columnWidth(columnId) {
        const revision = columnWidthRevision
        const saved = savedColumnWidth(columnId)
        if (saved > 0)
            return saved

        const baseWidth = Math.max(libraryFlick.width, 560)
        let reservedWidth = 104 // Duration and row action
        let flexWeightTotal = 0
        const weights = {artist: 0.25, title: 0.40, album: 0.35}
        for (let i = 0; i < libraryColumns.count; ++i) {
            const column = libraryColumns.get(i)
            if (column.savedWidth > 0)
                reservedWidth += column.savedWidth
            else if (column.columnId === "trackNumber")
                reservedWidth += 72
            else if (column.columnId === "year")
                reservedWidth += 64
            else
                flexWeightTotal += weights[column.columnId] || 0
        }

        if (columnId === "trackNumber") return 72
        if (columnId === "year") return 64
        const weight = weights[columnId] || 0
        const flexWidth = Math.max(0, baseWidth - reservedWidth)
        if (columnId === "album")
            return flexWidth - Math.floor(flexWidth * (flexWeightTotal - weight) / flexWeightTotal)
        return Math.floor(flexWidth * weight / flexWeightTotal)
    }

    function libraryTableWidth() {
        let width = 104
        for (let i = 0; i < libraryColumns.count; ++i)
            width += columnWidth(libraryColumns.get(i).columnId)
        return Math.max(Math.max(libraryFlick.width, 560), width)
    }

    function setColumnWidth(columnId, width) {
        for (let i = 0; i < libraryColumns.count; ++i) {
            if (libraryColumns.get(i).columnId === columnId) {
                libraryColumns.setProperty(i, "savedWidth", Math.max(56, Math.min(500, Math.round(width))))
                columnWidthRevision += 1
                return
            }
        }
    }

    function persistColumnWidths() {
        const widths = {}
        for (let i = 0; i < libraryColumns.count; ++i) {
            const column = libraryColumns.get(i)
            if (column.savedWidth > 0)
                widths[column.columnId] = column.savedWidth
        }
        backend.libraryColumnWidths = JSON.stringify(widths)
    }

    function columnTitle(columnId) {
        switch (columnId) {
        case "trackNumber": return qsTr("Track")
        case "artist": return qsTr("Artist")
        case "title": return qsTr("Title")
        case "album": return qsTr("Album")
        case "year": return qsTr("Year")
        }
        return ""
    }

    function formatAlbumSize(bytes) {
        if (bytes <= 0)
            return "—"
        if (bytes < 1024 * 1024)
            return qsTr("%1 KB").arg(Math.max(1, Math.round(bytes / 1024)))
        return qsTr("%1 MB").arg((bytes / (1024 * 1024)).toFixed(1))
    }

    function moveLibraryColumn(columnId, targetIndex) {
        let sourceIndex = -1
        for (let i = 0; i < libraryColumns.count; ++i) {
            if (libraryColumns.get(i).columnId === columnId) {
                sourceIndex = i
                break
            }
        }
        if (sourceIndex < 0 || targetIndex < 0 || targetIndex >= libraryColumns.count || sourceIndex === targetIndex)
            return
        libraryColumns.move(sourceIndex, targetIndex, 1)
        let order = []
        for (let i = 0; i < libraryColumns.count; ++i)
            order.push(libraryColumns.get(i).columnId)
        backend.libraryColumnOrder = order.join(",")
    }

    Component.onCompleted: {
        const allowed = ["trackNumber", "artist", "title", "album", "year"]
        const saved = backend.libraryColumnOrder.split(",")
        const order = saved.filter(columnId => allowed.indexOf(columnId) >= 0)
        let savedWidths = {}
        try { savedWidths = JSON.parse(backend.libraryColumnWidths) } catch (e) { savedWidths = {} }
        for (const columnId of allowed) {
            if (order.indexOf(columnId) < 0)
                order.push(columnId)
        }
        for (const columnId of order) {
            const savedWidth = Number(savedWidths[columnId])
            libraryColumns.append({columnId: columnId, savedWidth: Number.isFinite(savedWidth) && savedWidth >= 56 && savedWidth <= 500 ? savedWidth : 0})
        }
    }

    // Each navigation device owns one list: WASD folders, arrows library,
    // numpad queue. The pane-specific movers never dispatch on activePane.
    function moveFolderCursor(delta) {
        if (folderList.count <= 0)
            return
        const base = folderList.currentIndex < 0 ? 0 : folderList.currentIndex
        folderList.currentIndex = Math.max(0, Math.min(folderList.count - 1, base + delta))
    }

    function setLibraryCursor(row, revealMode, revealRow) {
        if (libraryList.count <= 0)
            return
        libraryList.currentIndex = Math.max(0, Math.min(libraryList.count - 1, row))
        // Plain moves collapse the multi-selection to the new row.
        const single = {}
        single[libraryList.currentIndex] = true
        librarySelection = single
        librarySelectionAnchor = libraryList.currentIndex
        // Big jumps reveal explicitly: the ListView's own follow-the-cursor
        // only guarantees bare visibility. revealRow can differ from the
        // cursor row (e.g. show an album from its header).
        if (revealMode !== undefined) {
            const target = revealRow === undefined ? libraryList.currentIndex : revealRow
            Qt.callLater(function() {
                libraryList.positionViewAtIndex(target, revealMode)
            })
        }
    }

    // Whether the whole album around row fits inside the library viewport.
    function libraryAlbumFits(row) {
        const model = backend.libraryModel
        const first = model.albumFirstRowFor(row)
        const last = model.albumLastRowFor(row)
        let px = (last - first + 1) * model.trackStripHeight
               + (last - first) * model.rowSpacing
        if (model.albumHeaderAtRow(first))
            px += model.albumHeaderHeight
        return px <= libraryList.height
    }

    // Reveal an album boundary track: if its album fits on screen, show it
    // from the header at the top; if it is taller than the viewport, pin
    // the boundary track to the bottom edge.
    function revealAlbumEdge(row) {
        const model = backend.libraryModel
        if (libraryAlbumFits(row))
            setLibraryCursor(row, ListView.Beginning, model.albumFirstRowFor(row))
        else
            setLibraryCursor(row, ListView.End)
    }

    function moveLibraryCursor(delta) {
        if (libraryList.count <= 0)
            return
        const base = libraryList.currentIndex < 0 ? 0 : libraryList.currentIndex
        setLibraryCursor(base + delta)
    }

    // PageUp/PageDown walk album boundaries: PageDown lands on the last
    // track of the current album, then on the first track of the next one,
    // alternating; PageUp mirrors it backwards. Last-track landings reveal
    // the whole album from its header when it fits, or pin the track to
    // the bottom edge when the album is taller than the viewport.
    function libraryPageDown() {
        if (libraryList.count <= 0)
            return
        const model = backend.libraryModel
        const row = libraryList.currentIndex < 0 ? 0 : libraryList.currentIndex
        const last = model.albumLastRowFor(row)
        if (row === last && last + 1 < libraryList.count) {
            setLibraryCursor(last + 1, ListView.Beginning)
            return
        }
        revealAlbumEdge(last)
    }

    function libraryPageUp() {
        if (libraryList.count <= 0)
            return
        const model = backend.libraryModel
        const row = libraryList.currentIndex < 0 ? libraryList.count - 1 : libraryList.currentIndex
        const first = model.albumFirstRowFor(row)
        if (row === first && first > 0) {
            revealAlbumEdge(first - 1)
            return
        }
        setLibraryCursor(first, ListView.Beginning)
    }

    function libraryJumpHome() {
        setLibraryCursor(0, ListView.Beginning)
    }

    function libraryJumpEnd() {
        setLibraryCursor(libraryList.count - 1, ListView.End)
    }

    function moveQueueCursor(delta) {
        if (queueList.count <= 0)
            return
        const base = queueList.currentIndex < 0 ? 0 : queueList.currentIndex
        queueList.currentIndex = Math.max(0, Math.min(queueList.count - 1, base + delta))
    }

    function folderGoRight() {
        if (activePane !== 0 || folderList.currentIndex < 0 || folderList.currentIndex >= folderList.count)
            return
        const model = backend.folderModel
        const row = folderList.currentIndex
        if (!model.hasChildrenAt(row))
            return
        if (model.isExpandedAt(row)) {
            folderList.currentIndex = row + 1
        } else {
            backend.expandFolder(row)
        }
    }

    function folderGoLeft() {
        if (activePane !== 0 || folderList.currentIndex < 0 || folderList.currentIndex >= folderList.count)
            return
        const model = backend.folderModel
        const row = folderList.currentIndex
        if (model.hasChildrenAt(row) && model.isExpandedAt(row)) {
            backend.collapseFolder(row)
            return
        }
        const parent = model.parentRowAt(row)
        if (parent >= 0)
            folderList.currentIndex = parent
    }

    function commitFolderCursor() {
        if (activePane === 0 && folderList.currentIndex >= 0)
            backend.selectFolderRow(folderList.currentIndex)
    }

    function libraryRowsForSelection() {
        // Rows involved: the multi-selection, or the cursor row.
        const rows = []
        for (const key in librarySelection)
            rows.push(Number(key))
        if (rows.length === 0 && libraryList.currentIndex >= 0)
            rows.push(libraryList.currentIndex)
        rows.sort((a, b) => a - b)
        return rows
    }

    function libraryRowsForCursorAlbum() {
        const row = libraryList.currentIndex
        if (row < 0 || row >= libraryList.count)
            return []
        const first = backend.libraryModel.albumFirstRowFor(row)
        const last = backend.libraryModel.albumLastRowFor(row)
        if (first < 0 || last < 0)
            return []
        const rows = []
        for (let r = first; r <= last; ++r)
            rows.push(r)
        return rows
    }

    function enqueueLibraryPaths(paths) {
        if (paths.length === 0)
            return
        const freshPaths = []
        const libColors = {}
        const queueColors = {}
        for (const path of paths) {
            if (path.length === 0)
                continue
            const row = backend.libraryModel.rowForPath(path)
            const queued = backend.queueRowForPath(path)
            if (queued >= 0) {
                if (row >= 0)
                    libColors[row] = "#FFD54F"
                queueColors[queued] = "#FFD54F"
            } else {
                if (row >= 0)
                    libColors[row] = "#66BB6A"
                freshPaths.push(path)
            }
        }
        if (freshPaths.length > 0) {
            const firstNew = backend.queueCount
            backend.enqueueTrackPathsAtQueuePosition(freshPaths, -1)
            for (let i = firstNew; i < backend.queueCount; ++i)
                queueColors[i] = "#66BB6A"
        }
        mergeFlash("libraryFlash", libColors)
        mergeFlash("queueFlash", queueColors)
        flashTimer.restart()
    }

    function enqueueLibraryRows(rows) {
        const paths = []
        for (const row of rows)
            paths.push(backend.libraryModel.pathAtRow(row))
        enqueueLibraryPaths(paths)
    }

    function enqueueLibrarySelection() {
        enqueueLibraryRows(libraryRowsForSelection())
    }

    function enqueueLibraryAlbum() {
        enqueueLibraryRows(libraryRowsForCursorAlbum())
    }

    function enqueueLibraryArtist() {
        const row = libraryList.currentIndex
        if (row < 0)
            return
        enqueueLibraryPaths(backend.libraryModel.artistPathsForRow(row))
    }

    function dequeueLibraryArtist() {
        // Numpad /: pull every queued track of the library cursor's artist,
        // leaving other artists in place.
        const row = libraryList.currentIndex
        if (row < 0)
            return
        dequeueLibraryPaths(backend.libraryModel.artistPathsForRow(row))
    }

    function mergeFlash(mapName, colors) {
        const current = mapName === "libraryFlash" ? libraryFlash : queueFlash
        const next = {}
        for (const key in current)
            next[key] = current[key]
        for (const key in colors)
            next[key] = colors[key]
        if (mapName === "libraryFlash")
            libraryFlash = next
        else
            queueFlash = next
    }

    function dequeueLibraryPaths(paths) {
        if (paths.length === 0)
            return
        const libColors = {}
        const queueColors = {}
        const next = {}
        for (const key in pendingDequeues)
            next[key] = pendingDequeues[key]
        const deadline = Date.now() + 1000
        for (const path of paths) {
            if (path.length === 0)
                continue
            const row = backend.libraryModel.rowForPath(path)
            const queuedRows = backend.queueRowsForPath(path)
            if (queuedRows.length === 0) {
                if (row >= 0)
                    libColors[row] = "#FFD54F"
            } else {
                if (row >= 0)
                    libColors[row] = "#EF5350"
                for (const queued of queuedRows)
                    queueColors[queued] = "#EF5350"
                // The removal waits for the red flash to be seen.
                next[path] = deadline
            }
        }
        pendingDequeues = next
        mergeFlash("libraryFlash", libColors)
        mergeFlash("queueFlash", queueColors)
        flashTimer.restart()
    }

    function dequeueLibraryRows(rows) {
        const paths = []
        for (const row of rows)
            paths.push(backend.libraryModel.pathAtRow(row))
        dequeueLibraryPaths(paths)
    }

    function dequeueLibrarySelection() {
        dequeueLibraryRows(libraryRowsForSelection())
    }

    function dequeueLibraryAlbum() {
        dequeueLibraryRows(libraryRowsForCursorAlbum())
    }

    function completeAlbumFromQueue() {
        // Numpad Insert: append the album-mates of the current queue track
        // that are not queued yet.
        const row = queueList.currentIndex
        if (row < 0 || row >= backend.queueCount)
            return
        const before = backend.queueCount
        const added = backend.enqueueMissingAlbumForQueueRow(row)
        const libColors = {}
        const queueColors = {}
        if (added.length === 0) {
            queueColors[row] = "#FFD54F"
        } else {
            for (let i = 0; i < added.length; ++i) {
                const libRow = backend.libraryModel.rowForPath(added[i])
                if (libRow >= 0)
                    libColors[libRow] = "#66BB6A"
                queueColors[before + i] = "#66BB6A"
            }
        }
        mergeFlash("libraryFlash", libColors)
        mergeFlash("queueFlash", queueColors)
        flashTimer.restart()
    }

    function flushDequeuers() {
        const now = Date.now()
        const next = {}
        const expired = []
        for (const path in pendingDequeues) {
            if (pendingDequeues[path] <= now)
                expired.push(path)
            else
                next[path] = pendingDequeues[path]
        }
        pendingDequeues = next
        if (expired.length > 0)
            backend.dequeueTrackPaths(expired)
    }

    function moveQueueSelection(delta) {
        const row = queueList.currentIndex
        if (row < 0 || row >= queueList.count)
            return
        const to = row + delta
        if (to < 0 || to >= queueList.count)
            return
        backend.moveQueueRow(row, to)
        queueList.currentIndex = to
    }

    function jumpQueueCursor(edge) {
        // edge < 0 -> first row, otherwise last row.
        if (queueList.count > 0)
            queueList.currentIndex = edge < 0 ? 0 : queueList.count - 1
    }

    // NumpadFilter routes the layout-specific º key here.
    function focusSearch() {
        if (!typing)
            executeCommand("search.focus")
    }

    // NumpadFilter asks this before eating a keypad key, so digits still
    // reach the search field while typing.
    function numpadBlocked() {
        return typing || help.opened
    }

    // NumpadFilter maps physical keys to the same stable command IDs used by
    // the rest of the app, keeping the keyboard layout separate from behavior.
    function numpadAction(commandId) {
        if (numpadBlocked())
            return
        executeCommand(commandId)
    }

    function clearLibrarySelection() {
        librarySelection = {}
        librarySelectionAnchor = -1
    }

    function selectLibraryRange(fromRow, toRow) {
        const lo = Math.min(fromRow, toRow)
        const hi = Math.max(fromRow, toRow)
        const next = {}
        for (let i = lo; i <= hi; ++i)
            next[i] = true
        librarySelection = next
    }

    // Track rows select single tracks; Shift ranges stay at row level so a
    // partial album can be picked. Only the album header selects whole albums.
    function selectLibraryRow(index, modifiers) {
        if (index < 0 || index >= libraryList.count) {
            clearLibrarySelection()
            return
        }
        if (modifiers & Qt.ControlModifier) {
            const next = {}
            for (const key in librarySelection)
                next[key] = true
            if (next[index] === undefined)
                next[index] = true
            else
                delete next[index]
            librarySelection = next
            librarySelectionAnchor = index
        } else if (modifiers & Qt.ShiftModifier && librarySelectionAnchor >= 0) {
            selectLibraryRange(librarySelectionAnchor, index)
        } else {
            const next = {}
            next[index] = true
            librarySelection = next
            librarySelectionAnchor = index
        }
    }

    // Album-granularity selection, used by the album header row. Shift ranges
    // snap outward so whole albums are always covered.
    function selectLibraryAlbum(index, modifiers) {
        if (index < 0 || index >= libraryList.count) {
            clearLibrarySelection()
            return
        }
        const model = backend.libraryModel
        const first = model.albumFirstRowFor(index)
        const last = model.albumLastRowFor(index)
        if (modifiers & Qt.ControlModifier) {
            const next = {}
            for (const key in librarySelection)
                next[key] = true
            let allSelected = true
            for (let i = first; i <= last; ++i) {
                if (next[i] === undefined) {
                    allSelected = false
                    break
                }
            }
            for (let i = first; i <= last; ++i) {
                if (allSelected)
                    delete next[i]
                else
                    next[i] = true
            }
            librarySelection = next
            librarySelectionAnchor = index
        } else if (modifiers & Qt.ShiftModifier && librarySelectionAnchor >= 0) {
            // Selects whole albums: both ends of the range snap outward to
            // their album's first and last rows.
            const lo = Math.min(librarySelectionAnchor, index)
            const hi = Math.max(librarySelectionAnchor, last)
            const rangeFirst = Math.max(0, model.albumFirstRowFor(lo))
            const rangeLast = Math.min(libraryList.count - 1, model.albumLastRowFor(hi))
            const next = {}
            for (let i = rangeFirst; i <= rangeLast; ++i)
                next[i] = true
            librarySelection = next
        } else {
            const next = {}
            for (let i = first; i <= last; ++i)
                next[i] = true
            librarySelection = next
            librarySelectionAnchor = first
        }
    }

    // True when every row of the album that owns `index` is selected, so the
    // album header only lights up for a complete album selection.
    function libraryAlbumFullySelected(index) {
        const model = backend.libraryModel
        const first = model.albumFirstRowFor(index)
        const last = model.albumLastRowFor(index)
        if (first < 0 || last < 0)
            return false
        for (let i = first; i <= last; ++i) {
            if (librarySelection[i] === undefined)
                return false
        }
        return true
    }

    function extendLibrarySelection(delta) {
        const count = libraryList.count
        if (count === 0)
            return
        const base = libraryList.currentIndex < 0 ? 0 : libraryList.currentIndex
        const next = Math.max(0, Math.min(count - 1, base + delta))
        if (next === base)
            return
        libraryList.currentIndex = next
        const anchor = librarySelectionAnchor >= 0 && librarySelectionAnchor < count
                       ? librarySelectionAnchor : base
        selectLibraryRange(anchor, next)
        librarySelectionAnchor = anchor
    }

    function selectedLibraryPaths() {
        const paths = []
        for (let i = 0; i < libraryList.count; ++i) {
            if (librarySelection[i] !== undefined) {
                const path = backend.libraryModel.pathAtRow(i)
                if (path)
                    paths.push(path)
            }
        }
        return paths
    }

    function libraryDragPaths(index, fallbackPath) {
        if (librarySelection[index] === undefined)
            return [fallbackPath]
        const paths = selectedLibraryPaths()
        return paths.length > 0 ? paths : [fallbackPath]
    }

    function activateSelection() {
        if (activePane === 0 && folderList.currentIndex >= 0) {
            backend.playFolderRow(folderList.currentIndex)
        } else if (activePane === 1 && libraryList.currentIndex >= 0) {
            backend.playLibraryRow(libraryList.currentIndex)
        } else if (activePane === 2 && queueList.currentIndex >= 0) {
            backend.togglePlayQueueRow(queueList.currentIndex)
        }
    }

    function executeCommand(commandId) {
        switch (commandId) {
        case "app.quit": Qt.quit(); break
        case "help.toggle": help.opened ? help.close() : help.open(); break
        case "search.focus": searchField.forceActiveFocus(); break
        case "playback.toggle": animatePlayPauseKey(); backend.togglePlayPause(); break
        case "track.next": animateTrackSkip(true); backend.nextTrack(); break
        case "track.previous": animateTrackSkip(false); backend.previousTrack(); break
        case "shuffle.toggle": backend.toggleShuffle(); break
        case "repeat.cycle": backend.cycleRepeat(); break
        case "volume.mute": backend.toggleMute(); break
        case "volume.raise": backend.volume = Math.min(1, backend.volume + 0.05); break
        case "volume.lower": backend.volume = Math.max(0, backend.volume - 0.05); break
        case "music.addFolder": backend.chooseMusicFolder(); break
        case "library.rescan": backend.rescan(); break
        case "pane.focusFolders": activePane = 0; break
        case "pane.focusLibrary": activePane = 1; break
        case "pane.focusQueue": activePane = 2; break
        case "folder.cursor.up": activePane = 0; moveFolderCursor(-1); break
        case "folder.cursor.down": activePane = 0; moveFolderCursor(1); break
        case "folder.cursor.left": activePane = 0; folderGoLeft(); break
        case "folder.cursor.right": activePane = 0; folderGoRight(); break
        case "folder.load": commitFolderCursor(); break
        case "library.cursor.up": activePane = 1; moveLibraryCursor(-1); break
        case "library.cursor.down": activePane = 1; moveLibraryCursor(1); break
        case "library.selection.extendUp": extendLibrarySelection(-1); break
        case "library.selection.extendDown": extendLibrarySelection(1); break
        case "library.enqueueSelection": activePane = 1; enqueueLibrarySelection(); break
        case "library.dequeueSelection": activePane = 1; dequeueLibrarySelection(); break
        case "library.pageUp": activePane = 1; libraryPageUp(); break
        case "library.pageDown": activePane = 1; libraryPageDown(); break
        case "library.first": activePane = 1; libraryJumpHome(); break
        case "library.last": activePane = 1; libraryJumpEnd(); break
        case "selection.activate": activateSelection(); break
        case "library.enqueueAlbum": activePane = 1; enqueueLibraryAlbum(); break
        case "selection.delete":
            if (activePane === 2)
                backend.removeQueueRow(queueList.currentIndex)
            else if (activePane === 1)
                dequeueLibraryAlbum()
            break
        case "queue.clear": backend.clearQueue(); break
        case "selection.cancel":
            if (help.opened) {
                help.close()
            } else if (typing) {
                if (searchField.text.length > 0)
                    searchField.clear()
                else
                    searchField.focus = false
            } else {
                clearLibrarySelection()
            }
            break
        case "queue.item.activate":
            activePane = 2
            if (queueList.currentIndex >= 0)
                backend.togglePlayQueueRow(queueList.currentIndex)
            break
        case "queue.cursor.up": activePane = 2; moveQueueCursor(-1); break
        case "queue.cursor.down": activePane = 2; moveQueueCursor(1); break
        case "queue.cursor.pageUp": activePane = 2; moveQueueCursor(-10); break
        case "queue.cursor.pageDown": activePane = 2; moveQueueCursor(10); break
        case "queue.cursor.first": activePane = 2; jumpQueueCursor(-1); break
        case "queue.cursor.last": activePane = 2; jumpQueueCursor(1); break
        case "queue.item.moveUp": activePane = 2; moveQueueSelection(-1); break
        case "queue.item.moveDown": activePane = 2; moveQueueSelection(1); break
        case "queue.completeAlbum": activePane = 2; completeAlbumFromQueue(); break
        case "queue.enqueueOrDuplicate":
            if (activePane === 2 && queueList.currentIndex >= 0) {
                const row = queueList.currentIndex
                backend.duplicateQueueRow(row)
                mergeFlash("queueFlash", { [row + 1]: "#66BB6A" })
                flashTimer.restart()
            } else {
                enqueueSelection()
            }
            break
        case "queue.dequeueOrRemove":
            if (activePane === 1)
                dequeueLibrarySelection()
            else if (activePane === 2 && queueList.currentIndex >= 0)
                backend.removeQueueRow(queueList.currentIndex)
            break
        case "artist.enqueue": enqueueLibraryArtist(); break
        case "artist.dequeue": dequeueLibraryArtist(); break
        case "playback.seekBackward": backend.seek(backend.positionMs - 5000); break
        case "playback.seekForward": backend.seek(backend.positionMs + 5000); break
        default: console.warn("Unknown command:", commandId)
        }
    }

    function enqueueSelection() {
        if (activePane === 0 && folderList.currentIndex >= 0) {
            backend.enqueueFolderRow(folderList.currentIndex)
        } else if (activePane === 1) {
            enqueueLibrarySelection()
        }
    }

    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: win.executeCommand("help.toggle") }
    Shortcut { sequence: "F1"; onActivated: win.executeCommand("help.toggle") }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.executeCommand("app.quit") }
    Shortcut { sequence: "Space"; enabled: !win.typing; onActivated: win.executeCommand("playback.toggle") }
    Shortcut { sequence: "C"; enabled: !win.typing; onActivated: win.executeCommand("track.next") }
    Shortcut { sequence: "X"; enabled: !win.typing; onActivated: win.executeCommand("track.previous") }
    Shortcut { sequence: "Z"; enabled: !win.typing; onActivated: win.executeCommand("shuffle.toggle") }
    Shortcut { sequence: "V"; enabled: !win.typing; onActivated: win.executeCommand("repeat.cycle") }
    Shortcut { sequence: "M"; enabled: !win.typing; onActivated: win.executeCommand("volume.mute") }
    Shortcut { sequence: "Ctrl+F"; onActivated: win.executeCommand("search.focus") }
    Shortcut { sequence: "O"; enabled: !win.typing; onActivated: win.executeCommand("music.addFolder") }
    Shortcut { sequence: "Ctrl+O"; onActivated: win.executeCommand("music.addFolder") }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: win.executeCommand("library.rescan") }
    Shortcut { sequence: "F5"; onActivated: win.executeCommand("library.rescan") }
    // Pane switching on 1/2/3 lives in NumpadFilter (top row) so keypad
    // digits are not claimed by the Shortcut map.
    Shortcut { sequence: "Up"; enabled: !win.typing; onActivated: win.executeCommand("library.cursor.up") }
    Shortcut { sequence: "Down"; enabled: !win.typing; onActivated: win.executeCommand("library.cursor.down") }
    Shortcut { sequence: "W"; enabled: !win.typing; onActivated: win.executeCommand("folder.cursor.up") }
    Shortcut { sequence: "S"; enabled: !win.typing; onActivated: win.executeCommand("folder.cursor.down") }
    Shortcut { sequence: "A"; enabled: !win.typing; onActivated: win.executeCommand("folder.cursor.left") }
    Shortcut { sequence: "D"; enabled: !win.typing; onActivated: win.executeCommand("folder.cursor.right") }
    Shortcut { sequence: "Shift+Up"; enabled: !win.typing && win.activePane === 1; onActivated: win.executeCommand("library.selection.extendUp") }
    Shortcut { sequence: "Shift+Down"; enabled: !win.typing && win.activePane === 1; onActivated: win.executeCommand("library.selection.extendDown") }
    Shortcut { sequence: "Right"; enabled: !win.typing; onActivated: win.executeCommand("library.enqueueSelection") }
    Shortcut { sequence: "Left"; enabled: !win.typing; onActivated: win.executeCommand("library.dequeueSelection") }
    Shortcut { sequence: "PgDown"; enabled: !win.typing; onActivated: win.executeCommand("library.pageDown") }
    Shortcut { sequence: "PgUp"; enabled: !win.typing; onActivated: win.executeCommand("library.pageUp") }
    Shortcut { sequence: "Home"; enabled: !win.typing; onActivated: win.executeCommand("library.first") }
    Shortcut { sequence: "End"; enabled: !win.typing; onActivated: win.executeCommand("library.last") }
    Shortcut { sequence: "Return"; enabled: !win.typing; onActivated: win.executeCommand("selection.activate") }
    Shortcut { sequence: "E"; enabled: !win.typing && win.activePane === 0; onActivated: win.executeCommand("folder.load") }
    Shortcut { sequence: "Insert"; enabled: !win.typing; onActivated: win.executeCommand("library.enqueueAlbum") }
    Shortcut {
        sequence: "Delete"
        enabled: !win.typing && ((win.activePane === 1 && libraryList.currentIndex >= 0)
                                 || (win.activePane === 2 && queueList.currentIndex >= 0))
        onActivated: win.executeCommand("selection.delete")
    }
    Shortcut { sequence: "Shift+C"; enabled: !win.typing; onActivated: win.executeCommand("queue.clear") }
    Shortcut {
        sequence: "Escape"
        enabled: win.typing || help.opened || Object.keys(win.librarySelection).length > 0
        onActivated: win.executeCommand("selection.cancel")
    }

    // A rescan or filter change invalidates row indexes, so the selection resets.
    Connections {
        target: backend
        function onLibraryChanged() { win.clearLibrarySelection() }
    }

    // Tracks appended at the end of the queue scroll into view; inserts at
    // an arbitrary row (drag & drop reorder) leave the scroll alone. The
    // timer waits for the new delegate to be laid out, otherwise
    // contentHeight does not include it yet and the view stops one row short.
    Timer {
        id: queueScrollToEnd
        interval: 60
        onTriggered: queueList.positionViewAtEnd()
    }

    // Flash feedback for queue add/remove: one second of color, then the
    // row maps clear. dequeue removals wait for the same beat.
    Timer {
        id: flashTimer
        interval: 1000
        onTriggered: {
            win.libraryFlash = {}
            win.queueFlash = {}
        }
    }
    Timer {
        interval: 120
        repeat: true
        running: true
        onTriggered: win.flushDequeuers()
    }
    Connections {
        target: backend.queueModel
        function onRowsInserted(parent, first, last) {
            const inserted = last - first + 1
            if (first === backend.queueModel.count - inserted)
                queueScrollToEnd.restart()
        }
    }

    Item {
        id: appContent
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
            SplitView {
                id: paneSplitView
                Layout.fillWidth: true
                Layout.fillHeight: true
                orientation: Qt.Horizontal
                handle: Rectangle {
                    implicitWidth: 8
                    color: SplitHandle.hovered || SplitHandle.pressed ? win.subtleHover : "transparent"
                    Rectangle {
                        anchors.centerIn: parent
                        width: 1
                        height: parent.height
                        color: win.dividerColor
                    }
                }

                // 1. Folder Tree Pane
                Rectangle {
                    id: folderPane
                    objectName: "folderPane"
                    SplitView.preferredWidth: 276
                    SplitView.minimumWidth: 180
                    SplitView.fillHeight: true
                    color: win.panelTint

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        // App identity above the folder tree
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.margins: 12
                            spacing: 10

                            Image {
                                objectName: "appLogo"
                                Layout.preferredWidth: 40
                                Layout.preferredHeight: 40
                                source: "qrc:/maq-local-music.svg"
                                sourceSize.width: 80
                                sourceSize.height: 80
                                fillMode: Image.PreserveAspectFit
                                smooth: true
                            }

                            Label {
                                Layout.fillWidth: true
                                text: "maq-local-music"
                                font.pixelSize: 15
                                font.bold: true
                                elide: Text.ElideRight
                            }
                        }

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
                                onClicked: win.executeCommand("music.addFolder")
                            }

                            Button {
                                objectName: "rescanButton"
                                text: "↻"
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                padding: 6
                                enabled: backend.rootFolders.length > 0 && !backend.scanning
                                onClicked: win.executeCommand("library.rescan")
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
                                // Last row committed via selectFolderRow; expand/collapse
                                // also emits selectionChanged without moving the selection,
                                // and must not yank the preview cursor back.
                                property int lastCommittedRow: -1

                                Connections {
                                    target: backend.folderModel
                                    function onSelectionChanged() {
                                        const row = backend.folderModel.selectedRow
                                        if (row >= 0 && row !== folderList.lastCommittedRow) {
                                            folderList.lastCommittedRow = row
                                            folderList.currentIndex = row
                                        }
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
                                    color: ListView.isCurrentItem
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
                                                color: ListView.isCurrentItem ? theme.accent : win.mutedColor
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                enabled: folderDelegate.hasChildren
                                                onClicked: {
                                                    win.activePane = 0
                                                    backend.selectFolderRow(folderDelegate.index)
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
                                            font.bold: ListView.isCurrentItem || folderDelegate.isRootAll
                                            color: ListView.isCurrentItem ? theme.accent : theme.foreground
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
                                    onClicked: win.executeCommand("music.addFolder")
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

                // 2. Library Pane
                Item {
                    id: libraryPane
                    objectName: "libraryPane"
                    SplitView.preferredWidth: 552
                    SplitView.minimumWidth: 300
                    SplitView.fillWidth: true
                    SplitView.fillHeight: true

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

                            }

                            Label {
                                objectName: "mediaToolsNotice"
                                Layout.fillWidth: true
                                visible: backend.mediaToolsNotice.length > 0
                                text: backend.mediaToolsNotice
                                color: theme.colors.yellow || "#e0af68"
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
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

                            Flickable {
                                id: libraryFlick
                                anchors.fill: parent
                                clip: true
                                contentWidth: Math.max(width, libraryTable.width)
                                contentHeight: height
                                flickableDirection: Flickable.HorizontalFlick
                                boundsBehavior: Flickable.StopAtBounds

                                Column {
                                    id: libraryTable
                                    width: win.libraryTableWidth()
                                    height: libraryFlick.height

                                    Row {
                                        id: libraryHeader
                                        width: libraryTable.width
                                        height: 38

                                        Repeater {
                                            id: headerRepeater
                                            model: libraryColumns

                                            delegate: Item {
                                                id: headerCell
                                                objectName: "libraryColumn_" + columnId
                                                required property int index
                                                required property string columnId
                                                width: win.columnWidth(columnId)
                                                height: libraryHeader.height

                                                Rectangle {
                                                    anchors.fill: parent
                                                    anchors.margins: 2
                                                    radius: Math.min(4, theme.radius)
                                                    color: win.draggingColumnId === headerCell.columnId ? win.subtleHover : "transparent"

                                                    Label {
                                                        anchors.fill: parent
                                                        anchors.leftMargin: 8
                                                        anchors.rightMargin: 8
                                                        text: win.columnTitle(headerCell.columnId)
                                                        font.pixelSize: 12
                                                        font.bold: true
                                                        color: theme.foreground
                                                        elide: Text.ElideRight
                                                        verticalAlignment: Text.AlignVCenter
                                                    }
                                                }

                                                Rectangle {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    width: 1
                                                    height: parent.height - 12
                                                    color: resizeHandle.containsMouse || resizeHandle.pressed ? theme.accent : win.dividerColor
                                                }

                                                MouseArea {
                                                    id: headerMouse
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    acceptedButtons: Qt.LeftButton
                                                    preventStealing: true
                                                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                                    property real pressX: 0
                                                    property bool moved: false

                                                    onPressed: function(mouse) {
                                                        pressX = mouse.x
                                                        moved = false
                                                        win.draggingColumnId = headerCell.columnId
                                                        win.activePane = 1
                                                    }
                                                    onPositionChanged: function(mouse) {
                                                        if (pressed && Math.abs(mouse.x - pressX) > 8)
                                                            moved = true
                                                    }
                                                    onReleased: function(mouse) {
                                                        const columnId = win.draggingColumnId
                                                        if (moved && columnId.length > 0) {
                                                            const point = headerCell.mapToItem(libraryHeader, mouse.x, mouse.y)
                                                            let targetIndex = point.x < 0 ? 0 : libraryColumns.count - 1
                                                            for (let i = 0; i < headerRepeater.count; ++i) {
                                                                const targetCell = headerRepeater.itemAt(i)
                                                                if (point.x >= targetCell.x && point.x < targetCell.x + targetCell.width) {
                                                                    targetIndex = i
                                                                    break
                                                                }
                                                            }
                                                            win.moveLibraryColumn(columnId, targetIndex)
                                                        }
                                                        win.draggingColumnId = ""
                                                        moved = false
                                                    }

                                                    ToolTip.visible: containsMouse
                                                    ToolTip.text: qsTr("Drag to reorder columns")
                                                }

                                                MouseArea {
                                                    id: resizeHandle
                                                    objectName: "resizeLibraryColumn_" + headerCell.columnId
                                                    anchors.right: parent.right
                                                    width: 10
                                                    height: parent.height
                                                    z: 2
                                                    hoverEnabled: true
                                                    acceptedButtons: Qt.LeftButton
                                                    preventStealing: true
                                                    cursorShape: Qt.SizeHorCursor
                                                    property real pressX: 0
                                                    property real initialWidth: headerCell.width

                                                    onPressed: function(mouse) {
                                                        const point = resizeHandle.mapToItem(libraryHeader, mouse.x, mouse.y)
                                                        pressX = point.x
                                                        initialWidth = headerCell.width
                                                        win.draggingColumnId = ""
                                                    }
                                                    onPositionChanged: function(mouse) {
                                                        if (pressed) {
                                                            const point = resizeHandle.mapToItem(libraryHeader, mouse.x, mouse.y)
                                                            win.setColumnWidth(headerCell.columnId, initialWidth + point.x - pressX)
                                                        }
                                                    }
                                                    onReleased: win.persistColumnWidths()
                                                }
                                            }
                                        }

                                        Label {
                                            width: 44
                                            height: libraryHeader.height
                                            text: qsTr("Time")
                                            font.pixelSize: 12
                                            font.bold: true
                                            color: theme.foreground
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        Item { width: 60; height: libraryHeader.height }
                                    }

                                    ListView {
                                        id: libraryList
                                        objectName: "libraryList"
                                        width: libraryTable.width
                                        height: libraryTable.height - libraryHeader.height
                                        clip: true
                                        spacing: backend.libraryModel.rowSpacing
                                        // Variable-height delegates make contentHeight an
                                        // estimate; StopAtBounds keeps wheel/scrollbar
                                        // writes from overshooting it and bouncing back.
                                        boundsBehavior: Flickable.StopAtBounds
                                        // Instantiate every delegate so contentHeight is
                                        // exact — otherwise the bottom of the list is
                                        // unreachable because uncreated rows' heights are
                                        // only guessed.
                                        cacheBuffer: Math.max(400, backend.libraryModel.contentHeightPx)
                                        model: backend.libraryModel

                                        Behavior on contentY {
                                            enabled: !libraryList.moving
                                            NumberAnimation { duration: 90; easing.type: Easing.OutCubic }
                                        }

                                        // The default one-notch step feels slow in a
                                        // long library, so scroll a fixed amount.
                                        WheelHandler {
                                            // Wayland reports every pointer as TouchPad
                                            // (QTBUG-112394), so accept all device types.
                                            acceptedDevices: PointerDevice.AllDevices
                                            onWheel: function(event) {
                                                const maxY = Math.max(0, libraryList.contentHeight - libraryList.height)
                                                if (maxY <= 0) {
                                                    event.accepted = false
                                                    return
                                                }
                                                // A wheel notch arrives as angleDelta=±120
                                                // with a tiny pixelDelta; touchpad scroll is
                                                // pixel deltas only. Prefer the notch count.
                                                const step = Math.abs(event.angleDelta.y) >= 40
                                                             ? event.angleDelta.y / 120 * 140
                                                             : event.pixelDelta.y * 1.8
                                                if (step === 0) {
                                                    // Leave horizontal touchpad gestures to the
                                                    // Flickable that scrolls the wide table.
                                                    event.accepted = false
                                                    return
                                                }
                                                libraryList.contentY = Math.max(0, Math.min(maxY, libraryList.contentY - step))
                                                event.accepted = true
                                            }
                                        }

                                        delegate: Rectangle {
                                            id: libDelegate
                                            objectName: "libraryTrack_" + index
                                            required property int index
                                            required property string path
                                            required property string title
                                            required property string artist
                                            required property string album
                                            required property int trackNumber
                                            required property int year
                                            required property string durationText
                                            required property bool albumHeader
                                            required property string albumArtist
                                            required property bool albumVariousArtists
                                            required property string albumTitle
                                            required property int albumYear
                                            required property int albumTrackCount
                                            required property string albumDurationText
                                            required property int albumBitrateKbps
                                            required property string albumFormats
                                            required property double albumSizeBytes
                                            required property url albumCoverUrl

                                            readonly property bool isPlayingTrack: backend.currentPath === path && backend.hasCurrentTrack
                                            readonly property bool isCurrentRow: ListView.isCurrentItem && win.activePane === 1
                                            readonly property bool isSelectedRow: win.librarySelection[index] !== undefined
                                            readonly property bool albumFullySelected: albumHeader
                                                                                   && win.libraryAlbumFullySelected(index)
                                            readonly property string dragTrackPath: path

                                            width: ListView.view.width
                                            readonly property int albumHeaderHeight: backend.libraryModel.albumHeaderHeight
                                            height: (albumHeader ? albumHeaderHeight : 0) + backend.libraryModel.trackStripHeight
                                            radius: Math.min(4, theme.radius)
                                            color: libHover.hovered ? win.subtleHover : "transparent"
                                            border.color: win.libraryFlash[index] !== undefined
                                                          ? win.libraryFlash[index] : "transparent"
                                            border.width: win.libraryFlash[index] !== undefined ? 2 : 0

                                            HoverHandler { id: libHover }

                                            Item {
                                                id: albumHeaderRow
                                                x: 0
                                                y: 0
                                                width: parent.width
                                                height: libDelegate.albumHeader ? libDelegate.albumHeaderHeight : 0
                                                visible: libDelegate.albumHeader

                                                Rectangle {
                                                    anchors.fill: parent
                                                    anchors.bottomMargin: 1
                                                    color: libDelegate.albumFullySelected
                                                           ? theme.colors.selection : win.panelTint
                                                }

                                                Row {
                                                    anchors.fill: parent
                                                    anchors.leftMargin: 10
                                                    anchors.rightMargin: 12
                                                    anchors.topMargin: 8
                                                    anchors.bottomMargin: 8
                                                    spacing: 12

                                                    Item {
                                                        width: 104
                                                        height: parent.height

                                                        Rectangle {
                                                            anchors.centerIn: parent
                                                            width: 88
                                                            height: 88
                                                            radius: Math.min(6, theme.radius)
                                                            color: theme.colors.selection

                                                            Image {
                                                                id: albumCover
                                                                anchors.fill: parent
                                                                source: libDelegate.albumCoverUrl
                                                                fillMode: Image.PreserveAspectCrop
                                                                asynchronous: true
                                                                cache: true
                                                                visible: status === Image.Ready
                                                            }

                                                            Label {
                                                                anchors.centerIn: parent
                                                                text: "♫"
                                                                font.pixelSize: 34
                                                                color: theme.accent
                                                                visible: albumCover.status !== Image.Ready
                                                            }
                                                        }
                                                    }

                                                    Column {
                                                        width: parent.width - 116
                                                        height: parent.height
                                                        spacing: 3

                                                        Label {
                                                            width: parent.width
                                                            text: libDelegate.albumTitle || qsTr("Unknown album")
                                                            font.pixelSize: 16
                                                            font.bold: true
                                                            color: theme.foreground
                                                            elide: Text.ElideRight
                                                        }

                                                        Label {
                                                            width: parent.width
                                                            text: (libDelegate.albumVariousArtists
                                                                   ? qsTr("Various artists")
                                                                   : (libDelegate.albumArtist || qsTr("Unknown artist")))
                                                                  + (libDelegate.albumYear > 0 ? " · " + libDelegate.albumYear : "")
                                                            font.pixelSize: 12
                                                            color: win.mutedColor
                                                            elide: Text.ElideRight
                                                        }

                                                        Label {
                                                            width: parent.width
                                                            text: qsTr("Total duration %1").arg(libDelegate.albumDurationText)
                                                                  + "  ·  "
                                                                  + (libDelegate.albumBitrateKbps > 0
                                                                     ? qsTr("Average bitrate %1 kb/s").arg(libDelegate.albumBitrateKbps)
                                                                     : qsTr("Bitrate unavailable"))
                                                            font.pixelSize: 11
                                                            color: win.mutedColor
                                                            elide: Text.ElideRight
                                                        }

                                                        Label {
                                                            width: parent.width
                                                            text: qsTr("%1 files · %2 · %3")
                                                                  .arg(libDelegate.albumTrackCount)
                                                                  .arg(libDelegate.albumFormats || qsTr("Format unavailable"))
                                                                  .arg(win.formatAlbumSize(libDelegate.albumSizeBytes))
                                                            font.pixelSize: 11
                                                            color: win.mutedColor
                                                            elide: Text.ElideRight
                                                        }
                                                    }
                                                }

                                                MouseArea {
                                                    id: albumHeaderMouse
                                                    objectName: "albumHeaderMouse_" + libDelegate.index
                                                    anchors.fill: parent
                                                    z: 1
                                                    acceptedButtons: Qt.LeftButton
                                                    preventStealing: true
                                                    property real pressX: 0
                                                    property real pressY: 0

                                                    onPressed: function(mouse) {
                                                        pressX = mouse.x
                                                        pressY = mouse.y
                                                    }
                                                    onPositionChanged: function(mouse) {
                                                        if (pressed && !win.draggingLibraryAlbum
                                                                && Math.hypot(mouse.x - pressX, mouse.y - pressY) >= 10) {
                                                            win.draggingLibraryAlbum = true
                                                            win.draggingLibraryAlbumPath = libDelegate.path
                                                            win.draggingLibraryTrackTitle = libDelegate.albumTitle
                                                            // A selected album header drags the whole selection.
                                                            win.draggingLibraryTrackPaths = win.librarySelection[libDelegate.index] !== undefined
                                                                                      ? win.selectedLibraryPaths() : []
                                                        }
                                                        if (pressed && win.draggingLibraryAlbum) {
                                                            const point = albumHeaderMouse.mapToItem(appContent, mouse.x, mouse.y)
                                                            win.libraryDragPosition = Qt.point(point.x, point.y)
                                                        }
                                                    }
                                                    onClicked: function(mouse) {
                                                        win.activePane = 1
                                                        libraryList.currentIndex = libDelegate.index
                                                        win.selectLibraryAlbum(libDelegate.index, mouse.modifiers)
                                                    }
                                                    onDoubleClicked: {
                                                        win.activePane = 1
                                                        backend.playAlbumFromLibraryPath(libDelegate.path)
                                                    }
                                                    onReleased: function(mouse) {
                                                        if (!win.draggingLibraryAlbum)
                                                            return
                                                        const point = albumHeaderMouse.mapToItem(queueDropArea, mouse.x, mouse.y)
                                                        if (point.x >= 0 && point.y >= 0
                                                                && point.x < queueDropArea.width && point.y < queueDropArea.height) {
                                                            if (win.draggingLibraryTrackPaths.length > 1)
                                                                backend.enqueueTrackPathsAtQueuePosition(
                                                                            win.draggingLibraryTrackPaths,
                                                                            win.queueInsertionIndexAt(point))
                                                            else
                                                                backend.enqueueAlbumAtQueuePosition(
                                                                            win.draggingLibraryAlbumPath,
                                                                            win.queueInsertionIndexAt(point))
                                                        }
                                                        win.draggingLibraryAlbum = false
                                                        win.draggingLibraryAlbumPath = ""
                                                        win.draggingLibraryTrackTitle = ""
                                                        win.draggingLibraryTrackPaths = []
                                                    }
                                                    onCanceled: {
                                                        win.draggingLibraryAlbum = false
                                                        win.draggingLibraryAlbumPath = ""
                                                        win.draggingLibraryTrackTitle = ""
                                                        win.draggingLibraryTrackPaths = []
                                                    }
                                                }
                                            }

                                            // Selection/current highlight covers only the
                                            // track row; the album header lights up
                                            // separately when the whole album is selected.
                                            Rectangle {
                                                x: 0
                                                y: libDelegate.albumHeader ? libDelegate.albumHeaderHeight : 0
                                                width: parent.width
                                                height: backend.libraryModel.trackStripHeight
                                                radius: Math.min(4, theme.radius)
                                                color: (libDelegate.isCurrentRow || libDelegate.isSelectedRow)
                                                       ? theme.colors.selection : "transparent"
                                                visible: libDelegate.isCurrentRow || libDelegate.isSelectedRow
                                            }

                                            MouseArea {
                                                id: libraryMouse
                                                x: 0
                                                y: libDelegate.albumHeader ? libDelegate.albumHeaderHeight : 0
                                                width: parent.width
                                                height: backend.libraryModel.trackStripHeight
                                                acceptedButtons: Qt.LeftButton
                                                preventStealing: true
                                                property real pressX: 0
                                                property real pressY: 0

                                                onPressed: function(mouse) {
                                                    pressX = mouse.x
                                                    pressY = mouse.y
                                                }
                                                onPositionChanged: function(mouse) {
                                                    if (pressed && !win.draggingLibraryTrack
                                                            && Math.hypot(mouse.x - pressX, mouse.y - pressY) >= 10) {
                                                        win.draggingLibraryTrack = true
                                                        win.draggingLibraryTrackPath = libDelegate.dragTrackPath
                                                        win.draggingLibraryTrackTitle = libDelegate.title
                                                        win.draggingLibraryTrackPaths = win.libraryDragPaths(libDelegate.index, libDelegate.dragTrackPath)
                                                        if (win.draggingLibraryTrackPaths.length > 1)
                                                            win.draggingLibraryTrackTitle = qsTr("%Ln tracks", "", win.draggingLibraryTrackPaths.length)
                                                    }
                                                    if (pressed && win.draggingLibraryTrack
                                                            && win.draggingLibraryTrackPath === libDelegate.dragTrackPath) {
                                                        const point = libraryMouse.mapToItem(appContent, mouse.x, mouse.y)
                                                        win.libraryDragPosition = Qt.point(point.x, point.y)
                                                    }
                                                }
                                                onClicked: function(mouse) {
                                                    win.activePane = 1
                                                    libraryList.currentIndex = libDelegate.index
                                                    win.selectLibraryRow(libDelegate.index, mouse.modifiers)
                                                }
                                                onDoubleClicked: {
                                                    win.activePane = 1
                                                    backend.playLibraryRow(libDelegate.index)
                                                }
                                                onReleased: function(mouse) {
                                                    if (win.draggingLibraryTrack
                                                            && win.draggingLibraryTrackPath === libDelegate.dragTrackPath) {
                                                        const point = libraryMouse.mapToItem(queueDropArea, mouse.x, mouse.y)
                                                        if (point.x >= 0 && point.y >= 0
                                                                && point.x < queueDropArea.width && point.y < queueDropArea.height) {
                                                            if (win.draggingLibraryTrackPaths.length > 1)
                                                                backend.enqueueTrackPathsAtQueuePosition(
                                                                            win.draggingLibraryTrackPaths,
                                                                            win.queueInsertionIndexAt(point))
                                                            else
                                                                backend.enqueueTrackAtQueuePosition(
                                                                            libDelegate.dragTrackPath,
                                                                            win.queueInsertionIndexAt(point))
                                                        }
                                                        win.draggingLibraryTrack = false
                                                        win.draggingLibraryTrackPath = ""
                                                        win.draggingLibraryTrackTitle = ""
                                                        win.draggingLibraryTrackPaths = []
                                                    }
                                                }
                                                onCanceled: {
                                                    win.draggingLibraryTrack = false
                                                    win.draggingLibraryTrackPath = ""
                                                    win.draggingLibraryTrackTitle = ""
                                                    win.draggingLibraryTrackPaths = []
                                                }
                                            }

                                            Row {
                                                id: libraryTrackRow
                                                objectName: "libraryTrackRow_" + libDelegate.index
                                                x: 0
                                                y: libDelegate.albumHeader ? libDelegate.albumHeaderHeight : 0
                                                width: parent.width
                                                height: backend.libraryModel.trackStripHeight
                                                Repeater {
                                                    model: libraryColumns
                                                    delegate: Label {
                                                        required property string columnId
                                                        width: win.columnWidth(columnId)
                                                        height: libraryTrackRow.height
                                                        leftPadding: 8
                                                        rightPadding: 8
                                                        verticalAlignment: Text.AlignVCenter
                                                        elide: Text.ElideRight
                                                        font.pixelSize: 13
                                                        font.bold: columnId === "title" && libDelegate.isPlayingTrack
                                                        color: columnId === "title" && libDelegate.isPlayingTrack ? win.coverAccent : theme.foreground
                                                        text: {
                                                            switch (columnId) {
                                                            case "trackNumber": return libDelegate.trackNumber > 0 ? libDelegate.trackNumber.toString() : "—"
                                                            case "artist": return libDelegate.artist || "—"
                                                            case "title": return libDelegate.title
                                                            case "album": return libDelegate.album || "—"
                                                            case "year": return libDelegate.year > 0 ? libDelegate.year.toString() : "—"
                                                            }
                                                            return ""
                                                        }
                                                    }
                                                }

                                                Label {
                                                    width: 44
                                                    height: libraryTrackRow.height
                                                    text: libDelegate.durationText
                                                    font.pixelSize: 12
                                                    color: win.mutedColor
                                                    verticalAlignment: Text.AlignVCenter
                                                }
                                                ToolButton {
                                                    width: 60
                                                    height: libraryTrackRow.height
                                                    text: libHover.hovered ? "+  " + qsTr("Add") : (libDelegate.isPlayingTrack ? (backend.playing ? "▶" : "❚❚") : "")
                                                    flat: true
                                                    focusPolicy: Qt.NoFocus
                                                    onClicked: backend.enqueueLibraryRow(libDelegate.index)
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            ScrollBar {
                                id: libraryScrollBar
                                objectName: "libraryScrollBar"
                                orientation: Qt.Vertical
                                anchors.top: libraryFlick.top
                                anchors.topMargin: libraryHeader.height
                                anchors.bottom: libraryFlick.bottom
                                anchors.right: libraryFlick.right
                                width: 10
                                padding: 2
                                z: 2
                                // Always present, even when the tracks fit on screen.
                                policy: ScrollBar.AlwaysOn
                                // Drive the bar from the model's exact pixel height:
                                // ListView.contentHeight is only an estimate until every
                                // delegate exists, and a wrong size makes the thumb
                                // shrink while scrolling.
                                readonly property real trackAreaHeight: backend.libraryModel.contentHeightPx
                                readonly property real trackMaxY: Math.max(0, trackAreaHeight - libraryList.height)
                                readonly property real trackThumbFraction: Math.max(0.06, Math.min(1,
                                        libraryList.height / Math.max(1, trackAreaHeight)))
                                size: trackThumbFraction
                                onPositionChanged: {
                                    if (!libraryScrollBar.pressed || trackMaxY <= 0)
                                        return
                                    // ScrollBar.position only ranges to 1 - size, so
                                    // normalize it before mapping onto contentY.
                                    const span = Math.max(0.001, 1 - trackThumbFraction)
                                    libraryList.contentY = Math.max(0, Math.min(trackMaxY,
                                            position / span * trackMaxY))
                                }

                                Connections {
                                    target: libraryList
                                    function syncScrollBar() {
                                        if (libraryScrollBar.pressed || libraryScrollBar.trackMaxY <= 0)
                                            return
                                        const span = Math.max(0.001, 1 - libraryScrollBar.trackThumbFraction)
                                        libraryScrollBar.position = libraryList.contentY / libraryScrollBar.trackMaxY * span
                                    }
                                    function onContentYChanged() { syncScrollBar() }
                                    function onContentHeightChanged() { syncScrollBar() }
                                    function onHeightChanged() { syncScrollBar() }
                                }

                                contentItem: Rectangle {
                                    implicitWidth: 6
                                    radius: width / 2
                                    color: libraryScrollBar.pressed
                                           ? theme.accent
                                           : (libraryScrollBar.hovered
                                              ? theme.accent
                                              : Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                        theme.foreground.b, 0.35))
                                    opacity: libraryScrollBar.active ? 1 : 0.55
                                    Behavior on color { ColorAnimation { duration: 100 } }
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

                // 3. Current Playback Queue Pane
                Rectangle {
                    id: queuePane
                    objectName: "queuePane"
                    SplitView.preferredWidth: 276
                    SplitView.minimumWidth: 200
                    SplitView.fillHeight: true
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
                                    objectName: "queueTitle"
                                    Layout.fillWidth: true
                                    text: qsTr("Playback")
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
                                id: clearQueueButton
                                objectName: "clearQueueButton"
                                hoverEnabled: true
                                text: qsTr("Clear")
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                enabled: backend.queueCount > 0
                                implicitWidth: 42
                                implicitHeight: 38
                                padding: 0
                                horizontalPadding: 0
                                leftPadding: 0
                                rightPadding: 0
                                verticalPadding: 0
                                topInset: 0
                                bottomInset: 0
                                ToolTip.text: text
                                ToolTip.visible: hovered
                                ToolTip.delay: 500
                                contentItem: MediaIcon {
                                    kind: "clear"
                                    color: backend.queueCount > 0
                                           ? (clearQueueButton.hovered ? theme.accent : theme.foreground)
                                           : win.mutedColor
                                    strokeWidth: 1.8
                                }
                                onClicked: win.executeCommand("queue.clear")
                            }

                            Button {
                                objectName: "helpButton"
                                text: "?"
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                onClicked: win.executeCommand("help.toggle")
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
                                anchors.top: parent.top
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.topMargin: 8
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                height: Math.max(70, parent.height * 2 / 3 - 16)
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
                                    required property url coverArtUrl

                                    readonly property bool isSelectedRow: ListView.isCurrentItem && win.activePane === 2

                                    width: ListView.view.width
                                    height: 46
                                    radius: Math.min(4, theme.radius)
                                    color: current
                                           ? theme.colors.selection
                                           : (isSelectedRow
                                              ? win.subtleHover
                                              : (queueHover.hovered ? win.subtleHover : "transparent"))
                                    border.color: win.queueFlash[index] !== undefined
                                                  ? win.queueFlash[index] : "transparent"
                                    border.width: win.queueFlash[index] !== undefined ? 2 : 0

                                    HoverHandler { id: queueHover }

                                    MouseArea {
                                        id: queueRowMouse
                                        objectName: "queueRowMouse_" + queueDelegate.index
                                        anchors.fill: parent
                                        preventStealing: true
                                        property real pressX: 0
                                        property real pressY: 0
                                        property bool didDrag: false
                                        onPressed: function(mouse) {
                                            pressX = mouse.x
                                            pressY = mouse.y
                                            didDrag = false
                                            win.activePane = 2
                                        }
                                        onPositionChanged: function(mouse) {
                                            if (pressed && !didDrag
                                                    && Math.hypot(mouse.x - pressX, mouse.y - pressY) >= 10) {
                                                didDrag = true
                                                win.draggingQueueRow = true
                                                win.draggingQueueRowIndex = queueDelegate.index
                                                    win.draggingQueueRowTitle = queueDelegate.title
                                            }
                                            if (pressed && didDrag) {
                                                const point = queueRowMouse.mapToItem(appContent, mouse.x, mouse.y)
                                                win.queueDragPosition = Qt.point(point.x, point.y)
                                            }
                                        }
                                        onClicked: {
                                            if (!didDrag) {
                                                win.activePane = 2
                                                queueList.currentIndex = queueDelegate.index
                                            }
                                            didDrag = false
                                        }
                                        onDoubleClicked: {
                                            win.activePane = 2
                                            backend.playQueueRow(queueDelegate.index)
                                        }
                                        onReleased: function(mouse) {
                                            if (win.draggingQueueRow
                                                    && win.draggingQueueRowIndex === queueDelegate.index) {
                                                const point = queueRowMouse.mapToItem(queueDropArea, mouse.x, mouse.y)
                                                if (point.x >= 0 && point.y >= 0
                                                        && point.x < queueDropArea.width && point.y < queueDropArea.height) {
                                                    const destination = win.queueReorderDestination(queueDelegate.index)
                                                    if (destination !== queueDelegate.index)
                                                        backend.moveQueueRow(queueDelegate.index, destination)
                                                }
                                                win.draggingQueueRow = false
                                                win.draggingQueueRowIndex = -1
                                                win.draggingQueueRowTitle = ""
                                            }
                                        }
                                        onCanceled: {
                                            win.draggingQueueRow = false
                                            win.draggingQueueRowIndex = -1
                                            win.draggingQueueRowTitle = ""
                                            didDrag = false
                                        }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 8
                                        spacing: 6

                                        Item {
                                            Layout.preferredWidth: 34
                                            Layout.preferredHeight: 34

                                            Rectangle {
                                                anchors.fill: parent
                                                radius: Math.min(5, theme.radius)
                                                color: theme.colors.selection
                                            }

                                            Image {
                                                id: queueAlbumCover
                                                objectName: "queueAlbumCover_" + queueDelegate.index
                                                anchors.fill: parent
                                                source: queueDelegate.coverArtUrl
                                                fillMode: Image.PreserveAspectCrop
                                                asynchronous: true
                                                cache: true
                                                visible: status === Image.Ready
                                            }

                                            Label {
                                                anchors.centerIn: parent
                                                text: "♫"
                                                font.pixelSize: 16
                                                color: win.mutedColor
                                                visible: queueAlbumCover.status !== Image.Ready
                                            }

                                            Rectangle {
                                                anchors.right: parent.right
                                                anchors.bottom: parent.bottom
                                                width: 17
                                                height: 17
                                                radius: 9
                                                color: theme.accent
                                                visible: queueDelegate.current

                                                Label {
                                                    anchors.centerIn: parent
                                                    text: backend.playing ? "▶" : "❚❚"
                                                    font.pixelSize: 8
                                                    color: theme.accentForeground
                                                }
                                            }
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
                                                color: queueDelegate.current ? win.coverAccent : theme.foreground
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

                            Item {
                                id: queueDropArea
                                objectName: "queueDropArea"
                                anchors.fill: queueList
                                readonly property bool containsDraggedTrack: {
                                    if (!win.draggingLibraryTrack && !win.draggingLibraryAlbum && !win.draggingQueueRow)
                                        return false
                                    const dragPosition = win.draggingQueueRow ? win.queueDragPosition : win.libraryDragPosition
                                    const point = mapFromItem(appContent, dragPosition.x, dragPosition.y)
                                    return point.x >= 0 && point.y >= 0 && point.x < width && point.y < height
                                }

                                Rectangle {
                                    anchors.fill: parent
                                    visible: queueDropArea.containsDraggedTrack
                                             && !win.draggingQueueRow
                                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                    border.color: theme.accent
                                    radius: Math.min(8, theme.radius)

                                    Label {
                                        anchors.centerIn: parent
                                        text: win.draggingLibraryTrackPaths.length > 1
                                              ? qsTr("Drop selection to add to queue")
                                              : (win.draggingLibraryAlbum
                                                 ? qsTr("Drop album to insert its tracks")
                                                 : qsTr("Drop track to add to queue"))
                                        color: theme.foreground
                                        font.bold: true
                                    }
                                }

                                Rectangle {
                                    x: 4
                                    y: win.queueInsertionMarkerY()
                                    width: Math.max(0, parent.width - 8)
                                    height: 3
                                    radius: 2
                                    color: theme.accent
                                    visible: win.draggingQueueRow && queueDropArea.containsDraggedTrack
                                }
                            }

                            Rectangle {
                                id: lyricsBox
                                objectName: "lyricsBox"
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                anchors.bottomMargin: 8
                                y: queueList.y + queueList.height + 8
                                height: Math.max(84, parent.height / 3 - 8)
                                radius: Math.min(6, theme.radius)
                                color: theme.background
                                border.color: win.dividerColor

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 4

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("Lyrics")
                                        font.pixelSize: 12
                                        font.bold: true
                                        color: win.mutedColor
                                    }

                                    ListView {
                                        id: lyricsList
                                        objectName: "lyricsList"
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        clip: true
                                        spacing: 4
                                        model: backend.currentLyricsLines
                                        currentIndex: Math.max(0, backend.currentLyricIndex)
                                        onCurrentIndexChanged: {
                                            if (backend.currentLyricIndex >= 0)
                                                positionViewAtIndex(currentIndex, ListView.Center)
                                        }

                                        delegate: Label {
                                            required property int index
                                            required property string modelData
                                            width: lyricsList.width
                                            text: modelData
                                            wrapMode: Text.Wrap
                                            horizontalAlignment: Text.AlignHCenter
                                            color: index === backend.currentLyricIndex ? theme.accent : theme.foreground
                                            font.pixelSize: 12
                                            font.bold: index === backend.currentLyricIndex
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
                id: bottomPlayerBar
                Layout.fillWidth: true
                Layout.preferredHeight: 168
                color: theme.background
                readonly property real sideGroupWidth: Math.max(220, Math.min(280, (width - 450) / 2))

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 16

                    // Current track info
                    RowLayout {
                        objectName: "nowPlayingInfo"
                        Layout.preferredWidth: bottomPlayerBar.sideGroupWidth
                        spacing: 12

                        Rectangle {
                            Layout.preferredWidth: 144
                            Layout.preferredHeight: 144
                            radius: theme.radius
                            color: theme.colors.selection

                            Image {
                                id: nowPlayingCover
                                objectName: "nowPlayingCover"
                                anchors.fill: parent
                                source: backend.currentCoverArtUrl
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                cache: true
                                visible: status === Image.Ready
                            }

                            Label {
                                anchors.centerIn: parent
                                text: "♫"
                                font.pixelSize: 30
                                color: win.mutedColor
                                visible: nowPlayingCover.status !== Image.Ready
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
                                objectName: "nowPlayingArtist"
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignLeft
                                text: backend.hasCurrentTrack ? backend.currentArtist : qsTr("Select a track to play")
                                font.pixelSize: 12
                                color: win.mutedColor
                                elide: Text.ElideRight
                                visible: text.length > 0
                            }

                            Label {
                                objectName: "nowPlayingAlbum"
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignLeft
                                text: backend.currentAlbum
                                font.pixelSize: 12
                                color: win.mutedColor
                                elide: Text.ElideRight
                                visible: backend.hasCurrentTrack && text.length > 0
                            }
                        }
                    }

                    // Transport controls & seek bar
                    ColumnLayout {
                        objectName: "transportControls"
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            id: transportRow
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 8

                            // Equal side cells put the play button exactly on the
                            // window's center line, whatever width the labels take.
                            readonly property real sideWidth: Math.max(leftControls.implicitWidth,
                                                                        rightControls.implicitWidth)
                            readonly property real controlHeight: Math.max(leftControls.implicitHeight,
                                                                           Math.max(playPauseButton.implicitHeight,
                                                                                    rightControls.implicitHeight))

                            Item {
                                Layout.preferredWidth: transportRow.sideWidth
                                Layout.preferredHeight: transportRow.controlHeight

                                Row {
                                    id: leftControls
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: 8

                                    Button {
                                        id: shuffleButton
                                        objectName: "shuffleButton"
                                        hoverEnabled: true
                                        text: qsTr("Shuffle")
                                        flat: !backend.shuffle
                                        highlighted: backend.shuffle
                                        Material.accent: win.coverAccent
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        implicitWidth: 46
                                        implicitHeight: 42
                                        padding: 0
                                        horizontalPadding: 0
                                        leftPadding: 0
                                        rightPadding: 0
                                        verticalPadding: 0
                                        topInset: 0
                                        bottomInset: 0
                                        ToolTip.text: text
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 500
                                        contentItem: MediaIcon {
                                            kind: "shuffle"
                                            color: backend.shuffle
                                                   ? theme.accentForeground
                                                   : (shuffleButton.hovered ? win.coverAccent : theme.foreground)
                                            strokeWidth: 1.9
                                        }
                                        onClicked: win.executeCommand("shuffle.toggle")
                                    }

                                    Button {
                                        id: prevButton
                                        objectName: "prevButton"
                                        hoverEnabled: true
                                        text: qsTr("Previous")
                                        flat: true
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        enabled: backend.queueCount > 0
                                        scale: win.previousKeyFeedbackScale * (hovered ? 1.04 : 1)
                                        implicitWidth: 46
                                        implicitHeight: 42
                                        padding: 0
                                        horizontalPadding: 0
                                        leftPadding: 0
                                        rightPadding: 0
                                        verticalPadding: 0
                                        topInset: 0
                                        bottomInset: 0
                                        ToolTip.text: text
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 500
                                        contentItem: MediaIcon {
                                            kind: "prev"
                                            color: backend.queueCount > 0
                                                   ? (prevButton.hovered ? win.coverAccent : theme.foreground)
                                                   : win.mutedColor
                                        }
                                        onClicked: win.executeCommand("track.previous")
                                    }
                                }
                            }

                            Button {
                                id: playPauseButton
                                objectName: "playPauseButton"
                                hoverEnabled: true
                                text: backend.playing ? qsTr("Pause") : qsTr("Play")
                                highlighted: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                implicitWidth: 54
                                implicitHeight: 44
                                padding: 0
                                horizontalPadding: 0
                                leftPadding: 0
                                rightPadding: 0
                                verticalPadding: 0
                                topInset: 0
                                bottomInset: 0
                                ToolTip.text: text
                                ToolTip.visible: hovered
                                ToolTip.delay: 500
                                onClicked: win.executeCommand("playback.toggle")

                                background: Rectangle {
                                    radius: Math.min(theme.radius, height / 2)
                                    color: playPauseButton.pressed || win.playPauseKeyPressed
                                           ? Qt.darker(win.coverAccent, 1.15)
                                           : (playPauseButton.hovered
                                              ? Qt.lighter(win.coverAccent, 1.18)
                                              : win.coverAccent)
                                    Behavior on color { ColorAnimation { duration: 90 } }
                                }
                                scale: win.playPauseKeyFeedbackScale * (playPauseButton.hovered ? 1.04 : 1)
                                Behavior on scale {
                                    NumberAnimation { duration: 90; easing.type: Easing.OutCubic }
                                }

                                contentItem: MediaIcon {
                                    kind: backend.playing ? "pause" : "play"
                                    color: theme.accentForeground
                                    strokeWidth: 2
                                }
                            }

                            Item {
                                Layout.preferredWidth: transportRow.sideWidth
                                Layout.preferredHeight: transportRow.controlHeight

                                Row {
                                    id: rightControls
                                    anchors.left: parent.left
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: 8

                                    Button {
                                        id: nextButton
                                        objectName: "nextButton"
                                        hoverEnabled: true
                                        text: qsTr("Next")
                                        flat: true
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        enabled: backend.queueCount > 0
                                        scale: win.nextKeyFeedbackScale * (hovered ? 1.04 : 1)
                                        implicitWidth: 46
                                        implicitHeight: 42
                                        padding: 0
                                        horizontalPadding: 0
                                        leftPadding: 0
                                        rightPadding: 0
                                        verticalPadding: 0
                                        topInset: 0
                                        bottomInset: 0
                                        ToolTip.text: text
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 500
                                        contentItem: MediaIcon {
                                            kind: "next"
                                            color: backend.queueCount > 0
                                                   ? (nextButton.hovered ? win.coverAccent : theme.foreground)
                                                   : win.mutedColor
                                        }
                                        onClicked: win.executeCommand("track.next")
                                    }

                                    Button {
                                        id: repeatButton
                                        objectName: "repeatButton"
                                        hoverEnabled: true
                                        text: backend.repeatMode === 2
                                              ? qsTr("Repeat 1")
                                              : (backend.repeatMode === 1 ? qsTr("Repeat All") : qsTr("Repeat"))
                                        flat: backend.repeatMode === 0
                                        highlighted: backend.repeatMode > 0
                                        Material.accent: win.coverAccent
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        implicitWidth: 46
                                        implicitHeight: 42
                                        padding: 0
                                        horizontalPadding: 0
                                        leftPadding: 0
                                        rightPadding: 0
                                        verticalPadding: 0
                                        topInset: 0
                                        bottomInset: 0
                                        ToolTip.text: text
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 500
                                        contentItem: MediaIcon {
                                            kind: backend.repeatMode === 2 ? "repeatOne" : "repeat"
                                            color: backend.repeatMode > 0
                                                   ? theme.accentForeground
                                                   : (repeatButton.hovered ? win.coverAccent : theme.foreground)
                                            strokeWidth: 1.9
                                        }
                                        onClicked: win.executeCommand("repeat.cycle")
                                    }
                                }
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
                                Material.accent: win.coverAccent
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
                        Layout.preferredWidth: bottomPlayerBar.sideGroupWidth
                        Layout.minimumWidth: 220
                        Layout.preferredHeight: 144
                        Layout.alignment: Qt.AlignVCenter
                        Layout.topMargin: 12
                        Layout.bottomMargin: 12
                        spacing: 10

                        Item { Layout.fillWidth: true }

                        Item {
                            id: volumeControlStack
                            objectName: "volumeControlStack"
                            Layout.preferredWidth: 42
                            Layout.preferredHeight: 144

                            // The wheel works anywhere on the VOL/slider/mute column.
                            WheelHandler {
                                // Wayland reports every pointer as TouchPad
                                // (QTBUG-112394), so accept all device types.
                                acceptedDevices: PointerDevice.AllDevices
                                onWheel: function(event) {
                                    // A wheel notch arrives as angleDelta=±120 with a
                                    // tiny pixelDelta (15); touchpad scroll is pixel
                                    // deltas only. Prefer the notch count when present.
                                    const notches = Math.abs(event.angleDelta.y) >= 40
                                                    ? event.angleDelta.y / 120
                                                    : event.pixelDelta.y / 15
                                    if (notches === 0) {
                                        event.accepted = false
                                        return
                                    }
                                    const next = Math.max(0, Math.min(1, volumeSlider.value + notches * 0.05))
                                    if (next !== volumeSlider.value) {
                                        volumeSlider.value = next
                                        backend.volume = next
                                        if (next > 0 && backend.muted)
                                            backend.toggleMute()
                                    }
                                    event.accepted = true
                                }
                            }

                            Label {
                                id: volumeLabel
                                objectName: "volumeLabel"
                                anchors.top: parent.top
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: parent.width
                                height: 16
                                text: "VOL"
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 10
                                font.bold: true
                                color: win.mutedColor
                            }

                            Label {
                                id: volumePercentLabel
                                objectName: "volumePercentLabel"
                                anchors.top: volumeLabel.bottom
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: parent.width
                                height: 14
                                text: Math.round(volumeSlider.value * 100) + "%"
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 9
                                color: win.mutedColor
                            }

                            Slider {
                                id: volumeSlider
                                objectName: "volumeSlider"
                                Material.accent: win.coverAccent
                                anchors.top: volumePercentLabel.bottom
                                anchors.bottom: muteButton.top
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 28
                                orientation: Qt.Vertical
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
                                id: muteButton
                                objectName: "muteButton"
                                anchors.bottom: parent.bottom
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 34
                                height: 24
                                text: ""
                                flat: true
                                Material.roundedScale: theme.radius
                                focusPolicy: Qt.NoFocus
                                onClicked: win.executeCommand("volume.mute")

                                contentItem: Canvas {
                                    id: muteGlyph
                                    objectName: "muteGlyph"
                                    // Volume all the way down reads as muted too.
                                    readonly property bool mutedLook: backend.muted || backend.volume < 0.01
                                    anchors.fill: parent
                                    onPaint: {
                                        const ctx = getContext("2d")
                                        ctx.reset()
                                        ctx.save()
                                        ctx.translate(width / 2, height / 2)
                                        const scale = Math.min(width, height) / 24
                                        ctx.scale(scale, scale)
                                        ctx.fillStyle = theme.foreground
                                        ctx.strokeStyle = theme.foreground
                                        ctx.lineWidth = 2
                                        ctx.lineCap = "round"
                                        ctx.lineJoin = "round"

                                        ctx.beginPath()
                                        ctx.moveTo(-10, -3)
                                        ctx.lineTo(-6, -3)
                                        ctx.lineTo(-1, -7)
                                        ctx.lineTo(-1, 7)
                                        ctx.lineTo(-6, 3)
                                        ctx.lineTo(-10, 3)
                                        ctx.closePath()
                                        ctx.fill()

                                        if (mutedLook) {
                                            ctx.beginPath()
                                            ctx.moveTo(4, -4)
                                            ctx.lineTo(10, 4)
                                            ctx.moveTo(10, -4)
                                            ctx.lineTo(4, 4)
                                            ctx.stroke()
                                        } else {
                                            ctx.beginPath()
                                            ctx.arc(-1, 0, 8, -0.85, 0.85)
                                            ctx.stroke()
                                            ctx.beginPath()
                                            ctx.arc(-1, 0, 5, -0.7, 0.7)
                                            ctx.stroke()
                                        }
                                        ctx.restore()
                                    }

                                    Connections {
                                        target: backend
                                        function onVolumeChanged() { muteGlyph.requestPaint() }
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: false
                            Layout.preferredWidth: 132
                            Layout.preferredHeight: 144
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: "dB"
                                font.pixelSize: 10
                                color: win.mutedColor
                                horizontalAlignment: Text.AlignRight
                            }

                            Item {
                                id: spectrumView
                                objectName: "spectrumView"
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                Row {
                                    anchors.fill: parent
                                    anchors.leftMargin: 2
                                    anchors.rightMargin: 2
                                    anchors.bottomMargin: 0
                                    spacing: 2

                                    Repeater {
                                        model: backend.visualizerLevels.length
                                        delegate: Item {
                                            required property int index
                                            width: (spectrumView.width - 4 - 2 * (backend.visualizerLevels.length - 1))
                                                   / Math.max(1, backend.visualizerLevels.length)
                                            height: spectrumView.height

                                            Rectangle {
                                                objectName: "spectrumBar_" + index
                                                anchors.bottom: parent.bottom
                                                width: parent.width
                                                height: Math.max(2, parent.height * backend.visualizerLevels[index])
                                                radius: Math.min(3, theme.radius)
                                                color: win.coverAccent
                                                Behavior on height { NumberAnimation { duration: 90 } }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                    }
                }
            }
        }

        Rectangle {
            id: libraryDragGhost
            width: Math.min(300, appContent.width - 32)
            height: 42
            x: (win.draggingQueueRow ? win.queueDragPosition.x : win.libraryDragPosition.x) - width / 2
            y: (win.draggingQueueRow ? win.queueDragPosition.y : win.libraryDragPosition.y) - height / 2
            z: 1000
            visible: win.draggingLibraryTrack || win.draggingLibraryAlbum || win.draggingQueueRow
            radius: Math.min(6, theme.radius)
            color: theme.colors.selection
            border.color: theme.accent

            Label {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                text: win.draggingQueueRow ? win.draggingQueueRowTitle
                     : (win.draggingLibraryTrackPaths.length > 1
                        ? qsTr("%Ln tracks", "", win.draggingLibraryTrackPaths.length)
                        : win.draggingLibraryTrackTitle)
                color: theme.foreground
                font.pixelSize: 13
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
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
                    { keys: "C / X", action: qsTr("Next or previous track") },
                    { keys: "V", action: qsTr("Cycle repeat") },
                    { keys: "Z", action: qsTr("Toggle shuffle") },
                    { keys: "M", action: qsTr("Mute or unmute") },
                    { keys: "1 / 2 / 3", action: qsTr("Focus folders, library, or queue") },
                    { keys: "WASD", action: qsTr("Move around folders") },
                    { keys: "E", action: qsTr("Load the folder under the cursor") },
                    { keys: "Ctrl / Shift + click", action: qsTr("Select several library tracks") },
                    { keys: "Shift+Up / Down", action: qsTr("Extend library selection") },
                    { keys: "Up / Down", action: qsTr("Move library selection") },
                    { keys: "Left / Right", action: qsTr("Library: remove from queue / add to queue") },
                    { keys: "PageUp / PageDown", action: qsTr("Library: jump to album start/end") },
                    { keys: "Home / End", action: qsTr("Library: first/last track") },
                    { keys: "Return", action: qsTr("Play selected folder, track, or queue item") },
                    { keys: "Numpad 5 / 2", action: qsTr("Queue: hold to move the selection up/down") },
                    { keys: "Numpad 8/4/6", action: qsTr("Mute; 4/6 reorder the queue") },
                    { keys: "Numpad Enter", action: qsTr("Play queue item") },
                    { keys: "Numpad + / -", action: qsTr("Add/remove library track to queue") },
                    { keys: "Numpad 1/3, 7/9", action: qsTr("Page by 10 rows; lower/raise volume") },
                    { keys: "Shift+Numpad 1/3", action: qsTr("Seek backward/forward 5 seconds") },
                    { keys: "Delete", action: qsTr("Remove selected item from queue") },
                    { keys: "Shift+C", action: qsTr("Clear queue") },
                    { keys: "º / Ctrl+F", action: qsTr("Search library") },
                    { keys: "O", action: qsTr("Add music folder") },
                    { keys: "R", action: qsTr("Rescan library") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Ctrl+Q", action: qsTr("Quit") }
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
