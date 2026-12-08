#!/usr/bin/env bash
# Build Genesis Studio in Release mode.
#
#   ./build.sh            build into build-release/
#   ./build.sh --install  build, then install for the current user (~/.local), so Genesis Studio
#                         shows up in the app launcher
#   ./build.sh --test     build with tests and run them
#
# Set PREFIX to install somewhere else, e.g. PREFIX=/usr/local ./build.sh --install
set -euo pipefail

cd "$(dirname "$0")"

BUILD_DIR=${BUILD_DIR:-build-release}
PREFIX=${PREFIX:-$HOME/.local}
INSTALL=0
TEST=0

for arg in "$@"; do
    case "$arg" in
        --install) INSTALL=1 ;;
        --test) TEST=1 ;;
        -h|--help) sed -n '2,9p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "Unknown option: $arg" >&2; exit 2 ;;
    esac
done

generator=()
command -v ninja >/dev/null && generator=(-G Ninja)

cmake -S . -B "$BUILD_DIR" "${generator[@]}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DDIRECTOR_BUILD_TESTS=$([ "$TEST" = 1 ] && echo ON || echo OFF)
cmake --build "$BUILD_DIR" --parallel

if [ "$TEST" = 1 ]; then
    ctest --test-dir "$BUILD_DIR" --output-on-failure
fi

if [ "$INSTALL" = 1 ]; then
    cmake --install "$BUILD_DIR"

    if [ "$(uname)" = Linux ]; then
        # Launchers may not have $PREFIX/bin on PATH, so point the menu entry at the binary itself.
        desktop="$PREFIX/share/applications/io.github.cd_4.Director.desktop"
        if [ -f "$desktop" ]; then
            sed -i "s|^Exec=GenesisStudio|Exec=$PREFIX/bin/GenesisStudio|" "$desktop"
        fi
        command -v update-desktop-database >/dev/null &&
            update-desktop-database "$PREFIX/share/applications" 2>/dev/null || true
        command -v gtk-update-icon-cache >/dev/null &&
            gtk-update-icon-cache -q -t "$PREFIX/share/icons/hicolor" 2>/dev/null || true
    fi
    echo "Installed to $PREFIX"
else
    echo "Built $BUILD_DIR/GenesisStudio. Run ./build.sh --install to add it to your app launcher."
fi

if ! command -v ffmpeg >/dev/null || ! command -v ffprobe >/dev/null; then
    echo "Note: Genesis Studio needs ffmpeg and ffprobe at runtime. They were not found on PATH." >&2
fi
