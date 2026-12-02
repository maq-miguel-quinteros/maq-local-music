# Maq Local Music

![Maq Local Music](docs/screenshot.png)

A keyboard-first local music player for Omarchy built with C++ and Qt Quick. Browse your music folders as a tree, search and filter your library, and manage the current playing queue while following your Omarchy theme and language live.

## Features

- **Folder Tree**: Browse local music directories recursively, expand/collapse subfolders, filter the library by folder, and play or enqueue entire folders.
- **Library**: Fast asynchronous discovery with background `ffprobe` metadata indexing and instant search across title, artist, album, and path.
- **Playing Queue**: Play, pause, seek, shuffle, cycle repeat (Off / All / One), reorder tracks, remove items, and restore your queue across launches.
- **Omarchy Native**: Follows the active Omarchy theme (light or dark), Hyprland window rounding, and desktop language live, and opens folders via `xdg-desktop-portal`.

## Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Space` | Play or pause |
| `N` / `P` | Next or previous track |
| `S` / `L` | Toggle shuffle / cycle repeat |
| `M` | Mute or unmute |
| `1` / `2` / `3` | Focus folders, library, or queue |
| `Up` / `Down` | Move selection |
| `Left` / `Right` | Collapse or expand folder |
| `Return` | Play selected folder, track, or queue item |
| `A` | Append selected track or folder to queue |
| `Delete` | Remove selected item from queue |
| `Shift+C` | Clear queue |
| `/` or `Ctrl+F` | Search library |
| `O` or `Ctrl+O` | Add music folder |
| `R` or `F5` | Rescan library |
| `?` or `F1` | Show or hide the shortcuts |
| `Q` or `Ctrl+Q` | Quit |

## Build and Test

```bash
./bin/build
./bin/test
cmake --install build --prefix ~/.local
```
