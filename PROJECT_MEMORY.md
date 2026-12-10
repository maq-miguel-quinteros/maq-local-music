# Project memory

Last updated: 2026-12-10

## Project

Maq Local Music is a keyboard-first local music player for Omarchy, built with C++ and Qt Quick. The main UI is in `src/Main.qml`; playback, scanning and library state live in the C++ backend and models under `src/`.

## Current work

The active change is an expanded library table and drag interactions:

- On startup the three split panes are set to 25% folders, 50% library, and 25% queue. The user can still resize the split handles.
- Installed for this user with `cmake --install build --prefix ~/.local`. The launcher entry is `~/.local/share/applications/maq-local-music.desktop`, named exactly `maq-local-music`, with icon `maq-local-music`; the installed app was launched using `gtk-launch maq-local-music`.

- The folder pane starts with a generic app icon and the literal product name `maq-local-music` above the Folders heading.
- The library header no longer shows Play All or Enqueue buttons; their unused translation entries were removed.
- Double-clicking an album header replaces the queue and starts the album. Dragging a header onto the queue inserts the complete album at the release position; the current queue track remains selected.
- Queue rows show their album cover beside the title; the current row has a small play/pause state badge over the cover.
- Tracks can be dragged within the queue to reorder them. The playing track stays selected as rows move. Library track and album drops insert at the pointer's position in the queue.
- The bottom third of the playback queue pane shows lyrics from track metadata. LRC timestamps highlight and follow the current line during playback; plain lyrics remain readable without timed highlighting. Tracks without lyrics show `sin letra en los metadatos`.
- The lower player bar places cover/info on the left, the transport group at the window's horizontal center, and volume/spectrum on the right. Side groups use equal widths to keep the transport centered. The current cover is 144×144; a vertical slider has `VOL` above and a mute toggle below, with all three centered on one axis. The 12-band FFT visualizer uses the same 12 px top/bottom margins as the cover. The mute icon is drawn with QML Canvas rather than an emoji font. Unmuting restores the unchanged slider level. `QAudioBufferOutput` supplies decoded samples; the Qt audio engine maps band levels to dB and eases the bar movement. The help button is in the queue header at the upper-right of the app.
- Transport and queue actions use drawn icons from `src/MediaIcon.qml` (play, pause, previous, next, shuffle, repeat, repeat-one, clear) instead of words or emoji. Each has a tooltip with its translated name. Shuffle and repeat show their active state with the accent background; disabled previous/next are muted.
- The queue header is titled `Playback` (`Reproducción` in Spanish); the clear action is the trash icon, still named `clearQueueButton` for tests and shortcuts.
- The app icon in `share/maq-local-music.svg` is a dark rounded square with a vinyl record and an accent music note, installed as the `maq-local-music` launcher icon.
- The app follows Omarchy live: colors and light/dark mode come from `~/.local/state/omarchy/current/theme/colors.toml`, corners from Hyprland's `decoration:rounding` (updated on `configreloaded`), and interface language from `~/.config/omarchy/language` with English as fallback.
- The library table shows track number, artist, title, album, year and duration.
- Tracks are grouped under one album header. The header shows cover art, album artist/title/year, total duration, duration-weighted average audio bitrate, file count, detected codecs and combined size.
- Album groups keep the library's incoming album order; tracks inside each album are sorted by track number. Metadata refreshes preserve that album order.
- Cover art is read from standard image names in the album folder, with embedded audio artwork extracted to the app data cache through `ffmpeg` when available.
- Track artist and album artist are kept separately so multi-artist albums group under their album artist.
- The five information columns can be reordered by dragging their header. The chosen order is saved in the app's existing JSON state as `libraryColumnOrder`.
- Each information column has a drag handle on its right edge. Widths are clamped to 56–500 px, persisted as `libraryColumnWidths`, and the remaining automatic columns share the available space.
- A track can be dragged from the library and dropped over the current queue. The app uses a pointer-tracking drag ghost and checks the queue area on release; this avoids relying on QML `DropArea` events for a source inside the clipped `ListView`.
- The drop enqueues by file path through `Backend::enqueueTrackPath`, so the track lookup does not depend on a row index changing during a scan or filter update.
- Year is parsed from audio tags by the scanner and included in the saved track cache. Old cache entries without a `year` key are marked for metadata refresh.
- New UI strings are present in the English, Spanish, Danish and Arabic catalogs.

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
- `windowLoadsAndAnswersTheKeyboard` checks pane ratios, transport centering, enlarged cover, `VOL` top-edge alignment, vertical volume control, same-axis label/slider/mute glyph alignment, mute round-trip without volume loss, spectrum bar width and exact baseline alignment with the cover, and top-positioned help button.
- A headless screenshot of a temporary two-track MP3 album with embedded cover art displayed the cover and album summary correctly.
- `./bin/test` passed: 1 test target, 0 failures. It must run outside the restricted environment because two Hyprland integration tests create local sockets.
- `windowLoadsAndAnswersTheKeyboard` now also checks that every transport and queue action's `contentItem` is a `MediaIcon` of the expected kind, that the play icon switches between play and pause, and that the queue title reads `Playback`.
- The release build was installed with `cmake --install build --prefix ~/.local`; the icon cache and desktop database were refreshed, and the app was relaunched with `gtk-launch maq-local-music`.
- The installed binary also started cleanly with `QT_QPA_PLATFORM=offscreen` for six seconds, with no QML warnings.
- The app was closed before the latest build and relaunched afterward; it was left open for the user.
- The published install flow was tested end to end: the `--uninstall` one-liner removed the binary, desktop entry and icon; the plain one-liner rebuilt from GitHub and installed under `~/.local`; `gtk-launch maq-local-music` started the installed app.
- GitHub Actions `Test` is green on `main`, and the `v0.1.1` `Release` workflow built, tested and published `maq-local-music-v0.1.1-x86_64.tar.gz`.

## Files changed

`src/Main.qml`, `src/MediaIcon.qml`, `src/main.cpp`, `src/audioengine.h`, `src/backend.cpp`, `src/backend.h`, `src/models.cpp`, `src/models.h`, `src/qtaudioengine.cpp`, `src/qtaudioengine.h`, `src/scanner.cpp`, `src/scanner.h`, `src/track.h`, `src/resources.qrc`, `src/i18n/{en,es,da,ar}.json`, `share/maq-local-music.svg`, `share/maq-local-music.desktop`, `tests/maq-local-music_tests.cpp`, `CMakeLists.txt`, `README.md`, `install.sh`, `.github/workflows/test.yml`, `.github/workflows/release.yml` and `PROJECT_MEMORY.md`.

The working tree was committed and pushed to `main` in the published repository. Continue from `main`; do not reset or overwrite the installed user state.

## Resume instructions

1. Read this file and inspect `git status` before making more edits.
2. Continue from the existing working tree; the drag tests are in `windowLoadsAndAnswersTheKeyboard` in `tests/maq-local-music_tests.cpp`.
3. Rebuild with `./bin/build`; run the targeted test methods `scannerParsesFallbackAndFfprobeMetadata`, `libraryModelGroupsAndSummarizesAlbums`, and `windowLoadsAndAnswersTheKeyboard` to validate the album header, column reorder/resize, and library-to-queue drag. Run `./bin/test` for the full suite.
