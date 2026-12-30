# Third-party notices

## Qt

The desktop bundles include Qt 6 and Qt Multimedia under the applicable Qt
distribution terms. Qt licensing information and source are available from
https://www.qt.io.

## FFmpeg and FFprobe

The Windows and macOS bundles contain `ffmpeg` and `ffprobe` built by this
project from the unmodified FFmpeg 9.1 source archive:

- Source: https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
- SHA-256: `1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433`
- License: GNU LGPL version 2.1 or later. The builds explicitly disable GPL,
  nonfree, network, and external-library autodetection options.
- Corresponding source archive, license texts, exact configure report and the
  build script are included in each Windows ZIP and macOS DMG under
  `third-party/ffmpeg`.

FFmpeg source includes optional components under other licenses; the packaged
executables are built without enabling GPL or nonfree components and without
external libraries. The app invokes these tools as separate processes and does
not link to FFmpeg libraries. Review `LICENSE.md`, `COPYING.LGPLv2.1` and
`FFmpeg-BUILD-INFO.txt` alongside the source archive in the bundle.

## Other notices

The Linux CI tarball does not bundle FFmpeg; Linux users obtain multimedia
packages through their distribution.
