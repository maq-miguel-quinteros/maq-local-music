# Project memory

Last updated: 2026-12-19

## Project

maq-local-music is a keyboard-first local music player for Omarchy, built with C++ and Qt Quick. The main UI is in `src/Main.qml`; playback, scanning and library state live in the C++ backend and models under `src/`.

## Current work

The current build has an expanded library table, whole-album grouping, fast wheel navigation and hover-highlighted controls:

- On startup the three split panes are set to 25% folders, 50% library, and 25% queue. The user can still resize the split handles.
- Installed for this user with `cmake --install build --prefix ~/.local`. The launcher entry is `~/.local/share/applications/maq-local-music.desktop`, named exactly `maq-local-music`, with icon `maq-local-music`; the installed app was launched using `gtk-launch maq-local-music`.

- The folder pane starts with a generic app icon and the literal product name `maq-local-music` above the Folders heading.
- The library header no longer shows Play All or Enqueue buttons; their unused translation entries were removed.
- Double-clicking an album header replaces the queue and starts the album. Dragging a header onto the queue inserts the complete album at the release position; the current queue track remains selected.
- Queue rows show their album cover beside the title; the current row has a small play/pause state badge over the cover.
- Tracks can be dragged within the queue to reorder them. The playing track stays selected as rows move. Library track and album drops insert at the pointer's position in the queue.
- The bottom third of the playback queue pane shows lyrics from track metadata. LRC timestamps highlight and follow the current line during playback; plain lyrics remain readable without timed highlighting. Tracks without lyrics show `sin letra en los metadatos`.
- The mouse wheel anywhere on the VOL/slider/mute column (`volumeControlStack` WheelHandler) steps the volume 5% per notch (touchpad pixel delta scaled). At volume < 0.01 the mute glyph takes the muted look via `muteGlyph.mutedLook` (`backend.muted || volume < 0.01`); scrolling back up above it restores the normal glyph, and wheeling up while muted unmutes.
- The lower player bar places cover/info on the left, the transport group at the window's horizontal center, and volume/spectrum on the right. Side groups use equal widths to keep the transport centered. The current cover is 144×144; a vertical slider has `VOL` and a live percentage label above and a mute toggle below, with all elements centered on one axis. The 12-band FFT visualizer uses the same 12 px top/bottom margins as the cover. The mute icon is drawn with QML Canvas rather than an emoji font. Unmuting restores the unchanged slider level. `QAudioBufferOutput` supplies decoded samples; the Qt audio engine maps band levels to dB and eases the bar movement. The help button is in the queue header at the upper-right of the app.
- Transport and queue actions use drawn icons from `src/MediaIcon.qml` (play, pause, previous, next, shuffle, repeat, repeat-one, clear) instead of words or emoji. Each has a tooltip with its translated name. Shuffle and repeat show their active state with the accent background; disabled previous/next are muted. Hovering an icon button turns its glyph to the theme accent; the highlighted play button brightens its background and scales slightly, and the queue clear icon follows the same accent hover. Every one of these buttons sets `hoverEnabled: true` explicitly: Qt Quick Controls leaves hover events off by default, so a binding to `hovered` alone never fired.
- The library ListView has a vertical scrollbar (`libraryScrollBar`) anchored to the viewport's right edge, so it stays visible when the table is scrolled horizontally. It is always present and never fades out: `opacity` stays at 0.55 at rest and 1 while hovered/pressed (`ScrollBar.active` is only true during interaction, so binding opacity to it alone made the bar invisible at rest). Its thumb then spans the full height when the tracks fit, is thin, and turns accent-coloured on hover or drag. A `WheelHandler` on the library overrides Qt's slow default step: about 140 px per mouse notch (angleDelta ±120 preferred over the tiny pixelDelta=15 real wheels emit; touchpad pixel deltas fall back to ×1.8) and a 90 ms `Behavior on contentY` for smooth steps, clamped to the list bounds. Both wheel handlers (library and volume) set `acceptedDevices: PointerDevice.AllDevices` — under Wayland Qt cannot distinguish mice from touchpads and reports every pointer as TouchPad (QTBUG-112394/112432), so handlers limited to `Mouse` silently drop all wheel events; under XWayland they arrive as Mouse and work either way.
- The library ListView has variable-height delegates (album header rows are 162 px, track rows 42 px, spacing 2 px — all shared with `LibraryModel`'s `trackStripHeight`/`albumHeaderHeight`/`rowSpacing` constants). A ListView only learns delegate heights for rows it has instantiated, so `contentHeight` starts as an underestimate and the bottom of a long list is unreachable: wheel/scrollbar writes get clamped or bounce back. Fix: `LibraryModel::contentHeightPx` computes the exact pixel height on every `refilter()`, and the view sets `cacheBuffer: Math.max(400, contentHeightPx)` so every delegate exists and `contentHeight` is exact. `boundsBehavior: StopAtBounds` prevents overshoot bounce, and the scrollbar's `onPositionChanged` only writes `contentY` while `pressed` (its own `position` sync otherwise writes back and fights wheel scrolling).
- Icon buttons are 46×42 (play 54×44, clear 42×38) and explicitly zero out Material's `leftPadding`, `rightPadding`, `verticalPadding`, `topInset` and `bottomInset`; otherwise Material sizes the custom content item to 22×14 and the glyph looks tiny. `MediaIcon` draws on a 32-unit grid so its shapes fill the content item.
- The folder pane header shows the real `maq-local-music.svg` app icon at 40×40 (`objectName: "appLogo"`) beside the product name, replacing the old `▦` glyph.
- The queue header is titled `Playback` (`Reproducción` in Spanish); the clear action is the trash icon, still named `clearQueueButton` for tests and shortcuts.
- The app icon in `share/maq-local-music.svg` is a dark rounded square with a vinyl record and an accent music note, installed as the `maq-local-music` launcher icon.
- The app follows Omarchy live: colors and light/dark mode come from `~/.local/state/omarchy/current/theme/colors.toml`, corners from Hyprland's `decoration:rounding` (updated on `configreloaded`), and interface language from `~/.config/omarchy/language` with English as fallback.
- The library table shows track number, artist, title, album, year and duration.
- Tracks are grouped under one album header. Album identity is source folder plus album title, never the track artist, so a compilation whose tracks name different artists still gets exactly one header. When an album's tracks name more than one artist and no shared album artist exists, the header reads `Various artists` (`Varios artistas`, `Forskellige kunstnere`, `فنانون متنوعون`). The header shows cover art, album artist/title/year, total duration, duration-weighted average audio bitrate, file count, detected codecs and combined size.
- Library rows are sorted first by source folder path ascending (case-insensitive), so every folder's music stays together and a compilation's various artists are not scattered across the library. Inside a folder the order is album year oldest to newest (unknown years last), then album groups by their leading track number (albums without numbers use the first file name); each album's tracks then follow track number ascending, and unnumbered tracks come after numbered ones ordered by file name. Whole albums are sorted as units, so two albums in the same folder and year cannot interleave. Artist and album title are not sort keys. The same order applies to All Music and to every folder opened from the tree; metadata refreshes keep it. Album summary metadata is grouped first, so tracks with a missing year stay with their album instead of splitting it.
- Cover art is read from standard image names in the album folder, with embedded audio artwork extracted to the app data cache through `ffmpeg` when available.
- Track artist and album artist are kept separately for display, but album grouping never depends on either one.
- The five information columns can be reordered by dragging their header. The chosen order is saved in the app's existing JSON state as `libraryColumnOrder`.
- Each information column has a drag handle on its right edge. Widths are clamped to 56–500 px, persisted as `libraryColumnWidths`, and the remaining automatic columns share the available space.
- A track can be dragged from the library and dropped over the current queue. The app uses a pointer-tracking drag ghost and checks the queue area on release; this avoids relying on QML `DropArea` events for a source inside the clipped `ListView`.
- The library supports file-manager multi-selection: track rows always select single tracks (`selectLibraryRow`, Ctrl toggles, Shift ranges stay at row level so partial albums work), while the album header block selects whole albums (`selectLibraryAlbum`: plain click = album, Ctrl toggles the album's rows, Shift snaps range ends outward to whole albums). Plain clicks/arrows select one row, `Escape` clears, and any library model change resets it. The highlight is split by granularity: each track row lights only its own 42 px strip (a dedicated Rectangle over the row area, driven by `isSelectedRow`/`isCurrentRow`), while the album header block lights only when `win.libraryAlbumFullySelected(index)` reports every row of its album selected — so clicking the first track no longer lights the header. The first track of an album shares its model row with the header, so the two MouseAreas (`libraryMouse` vs `albumHeaderMouse`) are what decide track vs album granularity. The selection lives in `win.librarySelection` (row index → true) plus `win.librarySelectionAnchor`; paths are resolved through `LibraryModel::pathAtRow`, and album row ranges through `albumFirstRowFor`/`albumLastRowFor` (same `albumGroupKey` as the headers).
- Dragging a selected track carries the whole selection: `win.libraryDragPaths` returns the selected paths in library order into `win.draggingLibraryTrackPaths`, and release over the queue calls `Backend::enqueueTrackPathsAtQueuePosition` (position < 0 appends). Dragging a selected album header does the same; an unselected header still enqueues just its album. `A` enqueues the whole selection the same way; the ghost shows `%Ln tracks` and the drop hint reads `Drop selection to add to queue`.
- The drop enqueues by file path through `Backend::enqueueTrackPath`, so the track lookup does not depend on a row index changing during a scan or filter update.
- Year is parsed from audio tags by the scanner and included in the saved track cache. Old cache entries without a `year` key are marked for metadata refresh.
- New UI strings are present in the English, Spanish, Danish and Arabic catalogs.
- Navigation uses an exclusive per-device scheme (`src/numpadfilter.h` installed on `qApp` routes keypad keys plus top-row 1/2/3): WASD drives the folder pane (auto-switches `activePane` to 0, cursor without commit — Space/E confirm), arrow keys drive the library (auto-switch to pane 1; Right enqueues, Left dequeues), and the numpad drives the queue pane (auto-switch to pane 2; digits move the cursor, `+`/`-` enqueue/dequeue the library cursor, `Enter` activates, `5` moves up like `8`). The old `S` shuffle shortcut was removed (shuffle stays on its transport button) because `S` collided with WASD.
- The library has album-wise page navigation (`PgUp`/`PgDn`/`Home`/`End`, pane 1): PageDown lands on the last track of the current album or the first track of the next album; PageUp mirrors it. `LibraryModel::albumFirstRowFor`/`albumLastRowFor`/`albumHeaderAtRow` resolve the boundaries. Landing rules: jumps to a "first track" anchor the row at the top; jumps to a "last track" reveal the whole album from its header when it fits the viewport (pixel height via `contentHeightPx`-style math), otherwise pin the last track at the bottom row. `Home`/`End` go to the first/last library row.
- Queue add/remove gives color-flash feedback (`win.libraryFlash`/`win.queueFlash` maps + `flashTimer` 1s + a 120ms repeat timer `flushDequeuers`): Right-arrow/`A`/`+` flash green on the library row and the new queue row; Left-arrow/`-` flash red on both and delay the removal ~1s (`pendingDequeues` path→deadline map, `Backend::dequeueTrackPath` removes the first match); enqueuing an already-queued track flashes yellow and does NOT add it (keyboard enqueue no longer creates duplicates), and dequeuing a track that is not queued flashes yellow on the library row only. Drag & drop still inserts at the pointer position and can create duplicates — it does not go through `enqueueLibrarySelection`.
- Queue auto-scroll: a restartable 60ms `queueScrollToEnd` timer fires `positionViewAtEnd()` on `queueModel.onRowsInserted` only for end insertions, after delegates are laid out (fixes stopping one row short).

## Pendientes

- Revisar el scroll desde el teclado de la biblioteca (la animación de `contentY` es un `Behavior` fijo de 90ms compartido con la rueda del mouse; los saltos de página se ven casi instantáneos. Idea pendiente: `NumberAnimation` propio sobre `contentY` solo para saltos de página, sin tocar el Behavior global).
- Revisar cómo se iluminan los temas en la biblioteca al agregar con las teclas (el flash de borde verde/amarillo/rojo es nuevo; validar look & feel y que no choque con el highlight de selección/cursor).
- Sumar funciones al `+` y `-` del teclado numérico y a `Insert`/`Supr` del teclado (hoy `+`/`-` encolan/sacan el tema del cursor de biblioteca; `Insert`/`Supr` están sin asignar — candidatos: encolar/sacar selección completa, mover en cola, eliminar).
- Pensar con qué reemplazar los hotkeys que se deshabilitaron (el `S` de shuffle quedó libre al hacerlo global WASD; hay backup de la lista vieja en la sección "Hotkeys previas" más abajo).

## Distribution

- The project is published at `https://github.com/maq-miguel-quinteros/maq-local-music` on the `main` branch, under the MIT license.
- `install.sh` downloads the source tarball for `REF` (default `main`), builds it in a temporary directory and installs it under `PREFIX` (default `~/.local`). It refuses to overwrite a running app. `--uninstall` removes the binary, desktop entry, icon and license, leaving music, queue and app data untouched.
- The documented install/update one-liner is `curl -fsSL https://raw.githubusercontent.com/maq-miguel-quinteros/maq-local-music/main/install.sh | bash`; running it again updates the installed copy.
- `.github/workflows/release.yml` runs on tags matching `v*`, runs the test suite on Arch, builds a relocatable install tree and publishes `maq-local-music-<tag>-x86_64.tar.gz` as a GitHub release asset.
- The first published release is `v0.1.1`; `v0.1.0` was removed because its tagged `install.sh` predated tag support in `REF`. `v0.1.2` publishes the drawn transport icons, the `Playback` title and the new app icon as `maq-local-music-v0.1.2-x86_64.tar.gz`; its `Release` workflow is green.
- `.github/workflows/test.yml` installs its dependencies directly until the package recipe is published in `omacom/omarchy-pkgs`; then it should read `pkgbuilds/maq-local-music/PKGBUILD` again.
- The README states that the app is built around local file metadata, never connects to the internet, and that its code was generated with AI assistance.
- A future AUR package should keep its `PKGBUILD` in the AUR repository (not in this repository), build from the GitHub release tarball, and depend on `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg`, `qt6-wayland` and `ffmpeg`.

## Verification

- `./bin/build` passed after the latest changes.
- The targeted `windowLoadsAndAnswersTheKeyboard` Qt test synthesizes mouse events for header reordering, library track insertion between queue rows, album double-click and album insertion at the top, and queue row reordering while preserving the current track; it passed.
- The same targeted test now drags a column width handle and verifies that the new width is applied and persisted; it passed.
- `scannerParsesFallbackAndFfprobeMetadata` verifies bitrate, codec, album artist, embedded artwork detection and nearby cover image discovery.
- `libraryModelGroupsAndSummarizesAlbums` verifies album grouping, counts, total duration, average bitrate, formats, file size and cover URL.
- `scannerParsesFallbackAndFfprobeMetadata` checks LRC extraction; `queuePlaybackControlsAndPersistence` checks current-line updates at playback positions and the missing-lyrics message.
- `windowLoadsAndAnswersTheKeyboard` checks pane ratios, transport centering, enlarged cover, `VOL` top-edge alignment, vertical volume control, same-axis label/slider/mute glyph alignment, mute round-trip without volume loss, wheel-driven volume down to the muted glyph look and back, spectrum bar width and exact baseline alignment with the cover, and top-positioned help button. Wheel events are synthesized by sending `QWheelEvent` straight to the `QQuickWindow` (`QCoreApplication::sendEvent`); `QWindowSystemInterface` is not public in this Qt.
- A headless screenshot of a temporary two-track MP3 album with embedded cover art displayed the cover and album summary correctly.
- `libraryKeepsCompilationUnderOneAlbumHeader` verifies that a multi-artist album without album-artist tags produces one header in track-number order, reports `Various artists`, and does not interleave with another album in the same folder and year; `model.tracksForAlbumPath` returns all its tracks.
- `librarySortsByFolderYearAndTrackNumber` puts a compilation folder after an earlier alphabetical folder even when one of its guest artists would sort first, verifies album year oldest first, track number before artist and album title, file-name fallback for missing track numbers, numbered tracks before unnumbered ones, and the same order after filtering to each folder.
- `./bin/test` passed: 1 test target, 0 failures. It must run outside the restricted environment because two Hyprland integration tests create local sockets.
- `windowLoadsAndAnswersTheKeyboard` now also checks that every transport and queue action's `contentItem` is a `MediaIcon` of the expected kind, that the icon fills at least 38×36 px inside its button, that the play icon is at least 50 px wide and switches between play and pause, that the queue title reads `Playback`, and that the header shows the 40×40 app logo. It also loads the library scrollbar without QML warnings and hovers the shuffle button to verify the glyph turns accent-coloured.
- `libraryScrollsWithMouseWheel` fills the library with 40 tracks, sends wheel-down events over `libraryList` and verifies `contentY` grows while the scrollbar content stays visible (opacity > 0).
- `libraryMultiSelectAndDragSelection` drives real mouse/keyboard input through the QML window: Ctrl+click toggles rows, Shift+click/Shift+Up give row-level ranges, the first track's row selects only itself, album-header clicks select/toggle whole albums with Shift snapping to album boundaries, `A` enqueues the selection in library order, non-contiguous selections drag into an emptied queue in order, and Escape falls back to single-row enqueue.
- The release build was installed with `cmake --install build --prefix ~/.local`; the icon cache and desktop database were refreshed, and the app was relaunched with `gtk-launch maq-local-music`.
- The installed binary also started cleanly with `QT_QPA_PLATFORM=offscreen` for six seconds, with no QML warnings.
- The app was closed before the latest build and relaunched afterward; it was left open for the user.
- The published install flow was tested end to end: the `--uninstall` one-liner removed the binary, desktop entry and icon; the plain one-liner rebuilt from GitHub and installed under `~/.local`; `gtk-launch maq-local-music` started the installed app.
- GitHub Actions `Test` is green on `main`, and the `v0.1.1` `Release` workflow built, tested and published `maq-local-music-v0.1.1-x86_64.tar.gz`.

## Files changed

`src/Main.qml`, `src/MediaIcon.qml`, `src/main.cpp`, `src/numpadfilter.h`, `src/audioengine.h`, `src/backend.cpp`, `src/backend.h`, `src/models.cpp`, `src/models.h`, `src/qtaudioengine.cpp`, `src/qtaudioengine.h`, `src/scanner.cpp`, `src/scanner.h`, `src/track.h`, `src/resources.qrc`, `src/i18n/{en,es,da,ar}.json`, `share/maq-local-music.svg`, `share/maq-local-music.desktop`, `tests/maq-local-music_tests.cpp`, `CMakeLists.txt`, `README.md`, `install.sh`, `.github/workflows/test.yml`, `.github/workflows/release.yml` and `PROJECT_MEMORY.md`.

The working tree was committed and pushed to `main` in the published repository. Continue from `main`; do not reset or overwrite the installed user state.

## Resume instructions

1. Read this file and inspect `git status` before making more edits.
2. Continue from the existing working tree; the drag tests are in `windowLoadsAndAnswersTheKeyboard` in `tests/maq-local-music_tests.cpp`.
3. Rebuild with `./bin/build`; run the targeted test methods `scannerParsesFallbackAndFfprobeMetadata`, `libraryModelGroupsAndSummarizesAlbums`, `libraryKeepsCompilationUnderOneAlbumHeader`, `librarySortsByFolderYearAndTrackNumber`, and `windowLoadsAndAnswersTheKeyboard` to validate album grouping, library order, the scrollbar and hover state, column reorder/resize, and library-to-queue drag. Run `./bin/test` for the full suite.

## Hotkeys previas al esquema de navegacion por dispositivo (backup)

Antes del rework vi/numpad (commit ee4e1f4), estas eran todas las hotkeys:

- `?` / `F1` — ayuda; `Q` / `Ctrl+Q` — salir
- `Space` — play/pause (en carpetas: cargar carpeta)
- `N` / `P` — siguiente / anterior tema
- `S` — shuffle (fuera del panel de carpetas); `L` — repeat; `M` — mute
- `/` / `Ctrl+F` — buscar; `O` / `Ctrl+O` — agregar carpeta; `R` / `F5` — rescan
- `1/2/3` — foco carpetas/biblioteca/cola
- `Up/Down` — mover seleccion (cualquier panel); `Left/Right` — contextual
  (carpetas expandir/colapsar, biblioteca encolar/sacar, cola reordenar)
- `WASD` — navegacion de carpetas (cursor sin commit); `E` — confirmar carpeta
- `Shift+Up/Down` — extender seleccion biblioteca; `Ctrl/Shift+click` — multi-select
- `Return` — activar; `Delete` — quitar de cola; `Shift+C` — limpiar cola
- Numpad `8/2/4/6` mover, `5` activar, `+`/`-` encolar/sacar, `1/3`,`7/9` page/home/end
- `Escape` — cerrar ayuda / limpiar busqueda / limpiar seleccion
