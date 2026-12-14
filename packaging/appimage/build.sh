#!/usr/bin/env bash
set -euo pipefail

src=$(realpath "$1")
out=$(realpath "$2")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
appdir="$work/AppDir"
cmake -S "$src" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr -DGRC_INSTALL_SYSTEM_INTEGRATION=OFF -DBUILD_TESTING=ON
cmake --build build --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
ctest --test-dir build --output-on-failure
DESTDIR="$appdir" cmake --install build
install -Dm644 "$src/LICENSE" "$appdir/usr/share/licenses/GigabyteRGBController/LICENSE"

for tool in linuxdeploy linuxdeploy-plugin-qt; do
    curl -fL --retry 3 "https://github.com/linuxdeploy/$tool/releases/download/continuous/$tool-x86_64.AppImage" -o "$tool-x86_64.AppImage"
    chmod +x "$tool-x86_64.AppImage"
done
export APPIMAGE_EXTRACT_AND_RUN=1
export QMAKE=/usr/bin/qmake6
export QML_SOURCES_PATHS="$src/qml"
# linuxdeploy otherwise includes only XCB. Ship each platform needed by the GUI
# and by the hardware-free screenshot command.
export EXTRA_PLATFORM_PLUGINS='libqoffscreen.so;libqwayland-generic.so;libqwayland-egl.so'
export PATH="$work:$PATH"
version=$(sed -nE 's/^ *VERSION ([0-9]+\.[0-9]+\.[0-9]+)$/\1/p' "$src/CMakeLists.txt")
export LDAI_OUTPUT="GigabyteRGBController-$version-x86_64.AppImage"
export LDAI_RUNTIME_FILE="$work/runtime-x86_64"
curl -fL --retry 3 https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64 \
    -o "$LDAI_RUNTIME_FILE"
rsvg-convert -w 256 -h 256 "$src/icons/GigabyteRGBController.svg" -o "$appdir/GigabyteRGBController.png"
ln -sf GigabyteRGBController.png "$appdir/.DirIcon"
./linuxdeploy-x86_64.AppImage --appdir "$appdir" --plugin qt --output appimage
install -m 755 "$LDAI_OUTPUT" "$out/$LDAI_OUTPUT"

# System integration is staged independently under /usr/local, which is also
# where the documented launcher points to the installed AppImage.
cmake -S "$src" -B integration -G Ninja -DBUILD_TESTING=OFF \
    -DCMAKE_INSTALL_PREFIX=/usr/local
DESTDIR="$work/system-integration" cmake --install integration --component system-integration
tar -C "$work/system-integration" -czf "$out/GigabyteRGBController-$version-system-integration.tar.gz" usr
