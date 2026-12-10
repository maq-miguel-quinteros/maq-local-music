#!/usr/bin/env bash
# Build and install maq-local-music for the current user.
#
#   curl -fsSL https://raw.githubusercontent.com/maq-miguel-quinteros/maq-local-music/main/install.sh | bash
#
# Re-run the same command to update. Use --uninstall to remove the installed
# files (your music, queue and app data stay where they are).

set -euo pipefail

repo="${REPO:-maq-miguel-quinteros/maq-local-music}"
ref="${REF:-main}"
prefix="${PREFIX:-$HOME/.local}"
app="maq-local-music"

usage() {
    cat <<EOF
Usage: install.sh [--uninstall]

Environment:
  REF      Git ref to install (default: main)
  PREFIX   Install prefix (default: ~/.local)
  REPO     GitHub repository (default: $repo)

Examples:
  curl -fsSL https://raw.githubusercontent.com/$repo/main/install.sh | bash
  REF=v0.1.0 curl -fsSL https://raw.githubusercontent.com/$repo/main/install.sh | bash
  curl -fsSL https://raw.githubusercontent.com/$repo/main/install.sh | bash -s -- --uninstall
EOF
}

uninstall() {
    rm -f \
        "$prefix/bin/$app" \
        "$prefix/share/applications/$app.desktop" \
        "$prefix/share/icons/hicolor/scalable/apps/$app.svg"
    rm -f "$prefix/share/licenses/$app/LICENSE"
    rmdir "$prefix/share/licenses/$app" 2>/dev/null || true

    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$prefix/share/applications" >/dev/null 2>&1 || true
    fi

    echo "Removed $app from $prefix."
    echo "Your music, queue and app data were left untouched."
}

case "${1:-}" in
    --uninstall|-u)
        uninstall
        exit 0
        ;;
    --help|-h)
        usage
        exit 0
        ;;
    "")
        ;;
    *)
        echo "Unknown option: $1" >&2
        usage >&2
        exit 2
        ;;
esac

missing=()
for cmd in cmake curl tar; do
    command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done
if ! command -v c++ >/dev/null 2>&1 \
    && ! command -v g++ >/dev/null 2>&1 \
    && ! command -v clang++ >/dev/null 2>&1; then
    missing+=("a C++ compiler")
fi
if ! command -v nproc >/dev/null 2>&1; then
    missing+=("nproc")
fi

if [ ${#missing[@]} -gt 0 ]; then
    echo "Missing build dependencies: ${missing[*]}" >&2
    echo "On Omarchy, install them with:" >&2
    echo "  omarchy-pkg-add base-devel cmake qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland ffmpeg" >&2
    exit 1
fi

if command -v pgrep >/dev/null 2>&1 && pgrep -x "$app" >/dev/null 2>&1; then
    echo "$app is running. Close it and run this installer again." >&2
    exit 1
fi

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

echo "Downloading $repo ($ref)..."
if ! curl -fsSL "https://github.com/$repo/archive/$ref.tar.gz" -o "$tmp/source.tar.gz"; then
    echo "Could not download $repo at $ref." >&2
    exit 1
fi
tar -xzf "$tmp/source.tar.gz" -C "$tmp" --strip-components=1

echo "Configuring..."
if ! cmake -S "$tmp" -B "$tmp/build" -DCMAKE_BUILD_TYPE=Release; then
    echo >&2
    echo "CMake could not configure the project. Make sure Qt 6.8+ is installed:" >&2
    echo "  omarchy-pkg-add base-devel cmake qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland ffmpeg" >&2
    exit 1
fi

echo "Building..."
cmake --build "$tmp/build" -j"$(nproc)"

echo "Installing to $prefix..."
cmake --install "$tmp/build" --prefix "$prefix"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$prefix/share/applications" >/dev/null 2>&1 || true
fi

echo
echo "Installed $app."
echo "Open it from the app launcher (Super + Space) or run: $app"
echo "Re-run this installer to update; use --uninstall to remove it."

case ":$PATH:" in
    *":$prefix/bin:"*) ;;
    *)
        echo
        echo "Note: $prefix/bin is not in your PATH, so run the app from the launcher"
        echo "or add it to PATH."
        ;;
esac
