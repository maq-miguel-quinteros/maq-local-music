#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
build_root="${1:-$root/build/ffmpeg}"
mkdir -p "$build_root"
build_root="$(cd "$build_root" && pwd)"
archive="$build_root/ffmpeg-9.1.tar.xz"
source_dir="$build_root/ffmpeg-9.1"
dist="$build_root/dist"
sha256="1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433"
configure_args=(
  --prefix=/usr
  --disable-gpl
  --disable-nonfree
  --disable-autodetect
  --disable-network
  --disable-doc
  --disable-ffplay
  --disable-debug
  --disable-x86asm
  --enable-static
  --disable-shared
  --pkg-config-flags=--static
)

curl -fL --retry 3 -o "$archive" https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
# sha256sum on Linux; shasum -a 256 on macOS
if command -v sha256sum >/dev/null 2>&1; then
  echo "$sha256  $archive" | sha256sum --check
else
  echo "$sha256  $archive" | shasum -a 256 --check
fi
tar -xf "$archive" -C "$build_root"
cd "$source_dir"
./configure "${configure_args[@]}"
make -j"${FFMPEG_JOBS:-2}"
make install DESTDIR="$dist"

license_dir="$dist/usr/share/licenses/ffmpeg"
mkdir -p "$license_dir"
cp "$archive" "$license_dir/ffmpeg-9.1.tar.xz"
cp COPYING.LGPLv2.1 LICENSE.md "$license_dir/"
cp "$root/packaging/ffmpeg/build-unix.sh" "$license_dir/"
{
  echo "FFmpeg 9.1; unmodified upstream source."
  echo "Source: https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz"
  echo "SHA-256: $sha256"
  echo "License target: LGPL 2.1 or later."
  printf 'Configure: ./configure'
  printf ' %q' "${configure_args[@]}"
  printf '\n'
} > "$license_dir/FFmpeg-BUILD-INFO.txt"

"$dist/usr/bin/ffmpeg" -buildconf > "$license_dir/FFmpeg-CONFIG.txt"
if grep -Eq -- '--enable-(gpl|nonfree)' "$license_dir/FFmpeg-CONFIG.txt"; then
  echo "Refusing to package FFmpeg with GPL or nonfree options enabled" >&2
  exit 1
fi
"$dist/usr/bin/ffmpeg" -version
"$dist/usr/bin/ffprobe" -version
if [[ "$(uname -s)" == Darwin ]]; then
  for tool in ffmpeg ffprobe; do
    if otool -L "$dist/usr/bin/$tool" | sed '1d' \
      | grep -Ev '^[[:space:]]*(/usr/lib/|/System/Library/)'; then
      echo "Unexpected non-system dynamic library in $tool" >&2
      exit 1
    fi
  done
fi
