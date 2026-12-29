#!/usr/bin/env bash
# Builds StudyTimer-x86_64.AppImage (runs on any Linux distro).
# Requirements: cmake, a C++ compiler, Qt 6 dev packages, curl.
# Usage: ./packaging/appimage/build-appimage.sh [output-dir]
set -euo pipefail
umask 022 # AppImage contents must be readable by other users

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:-$ROOT/dist}"
WORK="$ROOT/build-appimage"
APPDIR="$WORK/AppDir"
TOOLS="$WORK/tools"
mkdir -p "$OUT" "$TOOLS"

# 1. Build and install into the AppDir
cmake -S "$ROOT/app" -B "$WORK/build" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$WORK/build" -j"$(nproc)"
rm -rf "$APPDIR"
DESTDIR="$APPDIR" cmake --install "$WORK/build"

# linuxdeploy expects the desktop file and icon at the AppDir root too
cp "$APPDIR/usr/share/applications/study-timer.desktop" "$APPDIR/"
python3 - "$APPDIR/study-timer.png" <<'PYEOF'
import sys
from PIL import Image, ImageDraw
img = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.rounded_rectangle([0, 0, 511, 511], radius=112, fill=(10, 10, 10, 255))
d.rounded_rectangle([196, 56, 316, 96], radius=20, fill=(237, 237, 237, 255))
d.ellipse([96, 128, 416, 448], outline=(237, 237, 237, 255), width=36)
d.line([256, 288, 340, 204], fill=(237, 237, 237, 255), width=32)
d.ellipse([230, 262, 282, 314], fill=(237, 237, 237, 255))
img.save(sys.argv[1])
PYEOF

# 2. Fetch linuxdeploy + Qt plugin (AppImages, run via extract-and-run
#    so no FUSE is needed on the build machine)
fetch() {
  local url="$1" file="$2"
  if [ ! -x "$TOOLS/$file" ]; then
    curl -fL "$url" -o "$TOOLS/$file"
    chmod +x "$TOOLS/$file"
  fi
}
fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
      "linuxdeploy-x86_64.AppImage"
fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage" \
      "linuxdeploy-plugin-qt-x86_64.AppImage"

chmod -R a+rX "$APPDIR"

# 3. Bundle Qt and produce the AppImage
export APPIMAGE_EXTRACT_AND_RUN=1
export QMAKE="${QMAKE:-$(command -v qmake6 || command -v qmake || true)}"
export EXTRA_PLATFORM_PLUGINS="libqwayland-generic.so"
export OUTPUT="$OUT/StudyTimer-x86_64.AppImage"
"$TOOLS/linuxdeploy-x86_64.AppImage" \
  --appdir "$APPDIR" \
  --executable "$APPDIR/usr/bin/study-timer" \
  --desktop-file "$APPDIR/study-timer.desktop" \
  --icon-file "$APPDIR/study-timer.png" \
  --plugin qt \
  --output appimage

echo "Done: $OUTPUT"
