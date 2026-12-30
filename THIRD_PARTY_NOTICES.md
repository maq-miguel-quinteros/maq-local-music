# Third-party notices

This file lists the third-party components included in the Windows and macOS
distribution bundles of maq-local-music. The Linux tarball does not bundle Qt
or FFmpeg; Linux users obtain those through their distribution's package manager.

---

## Qt 6.10.2

The Windows and macOS bundles include Qt 6.10.2 and the Qt Multimedia module,
distributed under the **GNU Lesser General Public License version 3 (LGPLv3)**.

- License text: https://www.gnu.org/licenses/lgpl-3.0.txt
- Qt licensing overview: https://www.qt.io/licensing/
- LGPL obligations for application developers: https://www.qt.io/licensing/open-source-lgpl-obligations
- Qt 6.10.2 source code: https://download.qt.io/official_releases/qt/6.10/6.10.2/single/

Qt is linked dynamically in these bundles. Under LGPLv3 you are free to obtain
Qt's source code, modify it, and re-link the application against your modified
version. The Qt Company makes the complete corresponding source code available
at the URL above.

The modules included are: Qt Core, Qt GUI, Qt Widgets, Qt Network, Qt QML,
Qt Quick, Qt Quick Controls 2, Qt Multimedia, and Qt Concurrent.

---

## FFmpeg 9.1 (ffmpeg / ffprobe)

The Windows and macOS bundles contain `ffmpeg` and `ffprobe` executables built
by this project from the **unmodified** upstream FFmpeg 9.1 source archive.

- Source archive: https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
- SHA-256: `1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433`
- License: **GNU Lesser General Public License version 2.1 or later (LGPLv2.1+)**
- License text: https://www.gnu.org/licenses/old-licenses/lgpl-2.1.txt
- FFmpeg licensing page: https://ffmpeg.org/legal.html

### Build configuration

The executables were compiled with GPL, nonfree, network support, and
external-library autodetection **explicitly disabled**. No GPL or nonfree
components are enabled. The app invokes `ffmpeg` and `ffprobe` as separate
child processes and does not link against any FFmpeg library at build time.

### Corresponding source and license texts in the bundle

Each Windows ZIP and macOS DMG includes, under `third-party/ffmpeg/`:

| File | Contents |
|---|---|
| `ffmpeg-9.1.tar.xz` | Complete unmodified upstream source archive |
| `COPYING.LGPLv2.1` | LGPLv2.1 license text (from the FFmpeg source) |
| `LICENSE.md` | FFmpeg's own licensing overview |
| `FFmpeg-BUILD-INFO.txt` | Exact configure invocation and SHA-256 |
| `FFmpeg-CONFIG.txt` | Build configuration report (`ffmpeg -buildconf`) |
| `build-unix.sh` | The script used to compile this build |

---

## No other bundled third-party components

maq-local-music does not bundle any fonts, images, or other libraries beyond
Qt and FFmpeg. The application SVG icon is an original work and is not derived
from any third-party asset.
