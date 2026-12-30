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
  --target-os=mingw32
  --arch=x86_64
  --enable-cross-compile
  --cross-prefix=x86_64-w64-mingw32-
  --cc=x86_64-w64-mingw32-gcc
  --ar=x86_64-w64-mingw32-ar
  --ranlib=x86_64-w64-mingw32-ranlib
  --nm=x86_64-w64-mingw32-nm
  --disable-x86asm
  --disable-gpl
  --disable-nonfree
  --disable-autodetect
  --disable-network
  --disable-doc
  --disable-ffplay
  --disable-debug
  --enable-static
  --disable-shared
  --pkg-config-flags=--static
  --extra-ldflags=-static
)

curl -fL --retry 3 -o "$archive" https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
echo "$sha256  $archive" | sha256sum --check
tar -xf "$archive" -C "$build_root"
cd "$source_dir"
./configure "${configure_args[@]}"
make -j"${FFMPEG_JOBS:-2}"
make install DESTDIR="$dist"

license_dir="$dist/usr/share/licenses/ffmpeg"
mkdir -p "$license_dir"
cp "$archive" "$license_dir/ffmpeg-9.1.tar.xz"
cp COPYING.LGPLv2.1 LICENSE.md "$license_dir/"
cp "$root/packaging/ffmpeg/build-mingw.sh" "$license_dir/"
{
  echo "FFmpeg 9.1; unmodified upstream source."
  echo "Source: https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz"
  echo "SHA-256: $sha256"
  echo "License target: LGPL 2.1 or later."
  printf 'Configure: ./configure'
  printf ' %q' "${configure_args[@]}"
  printf '\n'
} > "$license_dir/FFmpeg-BUILD-INFO.txt"

"$dist/usr/bin/ffmpeg.exe" -buildconf > "$license_dir/FFmpeg-CONFIG.txt"
if grep -Eq -- '--enable-(gpl|nonfree)' "$license_dir/FFmpeg-CONFIG.txt"; then
  echo "Refusing to package FFmpeg with GPL or nonfree options enabled" >&2
  exit 1
fi
"$dist/usr/bin/ffmpeg.exe" -version
"$dist/usr/bin/ffprobe.exe" -version
for tool in ffmpeg.exe ffprobe.exe; do
  if x86_64-w64-mingw32-objdump -p "$dist/usr/bin/$tool" \
    | grep -Ei 'DLL Name: (libgcc|libwinpthread|libstdc\+\+)'; then
    echo "Unexpected MinGW runtime dependency in $tool" >&2
    exit 1
  fi
done
