# maq-local-music

![maq-local-music](docs/screenshot.png)

A local music player for Omarchy. It is built around the metadata stored in your
own audio files: title, artist, album, album artist, year, track number,
duration, bitrate, embedded cover art and lyrics are read from the files and
their folders.

**It does not connect to the internet.** There are no online searches, no lyrics
lookups, no cover downloads and no telemetry. Everything it shows comes from your
local library, its files and its metadata.

> **AI-generated code:** the source code in this repository was generated with
> AI assistance. It is published as-is, together with its tests and build
> instructions, so you can inspect, build and modify it.

## Install

On Omarchy (or Arch Linux):

```bash
curl -fsSL https://raw.githubusercontent.com/maq-miguel-quinteros/maq-local-music/main/install.sh | bash
```

The installer downloads the current source from GitHub, builds it, and installs
it for your user under `~/.local` (no `sudo`). It does not touch your music or
your configuration.

The first time, make sure the build dependencies are installed:

```bash
omarchy-pkg-add base-devel cmake qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland ffmpeg
```

After installing, open **maq-local-music** from the app launcher (`Super +
Space`), or run `maq-local-music`.

### Update

Run the same command again. It downloads the latest `main`, rebuilds and
replaces the installed copy:

```bash
curl -fsSL https://raw.githubusercontent.com/maq-miguel-quinteros/maq-local-music/main/install.sh | bash
```

Close the app before updating.

### Uninstall

```bash
curl -fsSL https://raw.githubusercontent.com/maq-miguel-quinteros/maq-local-music/main/install.sh | bash -s -- --uninstall
```

This removes the program, the launcher entry and the icon. Your music, play
queue and app data are left untouched.

## Build from source

```bash
./bin/build
./bin/test
cmake --install build --prefix ~/.local
```

Requirements: CMake 3.21+, a C++17 compiler, and Qt 6.8+ with Core, Gui,
Widgets, Network, Qml, Quick, QuickControls2, Multimedia, Concurrent and Test.
Linux builds use Qt DBus for the xdg-desktop-portal folder chooser; Windows
and macOS builds use Qt's native folder dialog and do not include the portal
integration. On Linux, configure with `-DMAQ_USE_XDG_DESKTOP_PORTAL=OFF` to
use Qt's native folder dialog instead.
The `Desktop builds` workflow checks compilation on all three desktop systems.
Windows ZIP and macOS DMG bundles include FFmpeg/FFprobe binaries; Linux CI
produces a staged tarball and an AppImage (with Qt and FFmpeg/FFprobe bundled).
Bundles are uploaded as workflow artifacts and are not GitHub releases. The app
first resolves `ffprobe` and `ffmpeg` beside the executable or inside the macOS
app resources, then falls back to `PATH`.
The Windows/macOS/Linux bundled FFmpeg tools are built from the pinned FFmpeg
9.1 source without GPL/nonfree options or external libraries; the matching
source archive, license texts, and build configuration ship inside those
bundles.
Without `ffprobe`, the app still discovers and plays files using their
filenames and nearby folder artwork, and shows a notice that tags are
unavailable. Without `ffmpeg`, embedded cover extraction is disabled while
nearby artwork still works.
Persistent state and artwork cache use Qt's `AppDataLocation`; the initial
music folder uses Qt's `MusicLocation`. On Omarchy:

```bash
omarchy-pkg-add base-devel cmake qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland ffmpeg
```

## Features

- **Folder Tree**: Browse local music directories recursively, expand/collapse subfolders, filter the library by folder, and play or enqueue entire folders.
- **Library**: Fast asynchronous discovery with background `ffprobe` metadata indexing and instant search across title, artist, album, and path. Select several tracks or whole albums (click an album header) with `Ctrl`/`Shift`+click or `Shift`+arrow keys, then drag the selection to the queue or press `A` to append it.
- **Album headers**: Tracks are grouped by album with cover art, artist, title, year, total duration, average bitrate, file count, codecs and size.
- **Playing Queue**: Play, pause, seek, shuffle, cycle repeat (Off / All / One), reorder tracks, remove items, and restore your queue across launches.
- **Lyrics**: Reads lyrics from track metadata. Timed LRC lyrics follow the current line during playback; plain lyrics are shown without highlighting; tracks without lyrics show `sin letra en los metadatos`.
- **Player bar**: Album cover, transport controls, vertical volume with mute toggle, and a 12-band spectrum visualizer driven by the decoded audio.
- **Desktop integration**: On Linux, follows the Omarchy theme (light or dark), Hyprland window rounding and desktop language live, and opens folders via `xdg-desktop-portal`. Other platforms use the built-in neutral theme and Qt's native folder dialog.

## Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Space` | Play or pause |
| `C` / `X` | Next or previous track |
| `Z` | Toggle shuffle |
| `V` | Cycle repeat |
| `M` | Mute or unmute |
| `1` / `2` / `3` | Focus folders, library, or queue |
| `Up` / `Down` | Move selection |
| `Left` / `Right` | Collapse or expand folder |
| `Return` | Play selected folder, track, or queue item |
| `A` | Append selected track(s) or folder to queue |
| `Delete` | Remove selected item from queue |
| `Shift+C` | Clear queue |
| `º` or `Ctrl+F` | Search library |
| `O` or `Ctrl+O` | Add music folder |
| `R` or `F5` | Rescan library |
| `?` or `F1` | Show or hide the shortcuts |
| `Ctrl+Q` | Quit |

In the queue pane, hold **Numpad 5** to move the selection up or **Numpad 2**
to move it down. Numpad 4/6 reorder the selected item; 1/3 page by 10 rows;
Numpad Enter plays it. Shift+Numpad 1/3 seeks backward/forward by 5 seconds.

## Support

maq-local-music is free and open source. If it is useful to you, you can
support its development with a donation:

[![Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/maq_miguel_quinteros)

## License

MIT. See [LICENSE](LICENSE).
