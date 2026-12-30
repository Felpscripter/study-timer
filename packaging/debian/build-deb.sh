#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
VERSION=$(sed -n 's/^Version: //p' "$ROOT/packaging/debian/control")
BUILD="$ROOT/build-debian/build"
STAGE="$ROOT/build-debian/stage"
rm -rf "$ROOT/build-debian"
mkdir -p "$BUILD" "$STAGE/DEBIAN" "$ROOT/dist"
cmake -S "$ROOT/apps/linux" -B "$BUILD" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$BUILD"
DESTDIR="$STAGE" cmake --install "$BUILD"
install -Dm644 "$ROOT/apps/linux/resources/study-timer.png" \
    "$STAGE/usr/share/icons/hicolor/512x512/apps/study-timer.png"
install -Dm644 "$ROOT/packaging/debian/copyright" \
    "$STAGE/usr/share/doc/study-timer/copyright"
install -Dm644 "$ROOT/LICENSE" \
    "$STAGE/usr/share/doc/study-timer/LICENSE"
cp "$ROOT/packaging/debian/control" "$STAGE/DEBIAN/control"
chmod 755 "$STAGE/usr/bin/study-timer"
install -Dm644 "$ROOT/apps/linux/resources/study-timer.svg" \
    "$STAGE/usr/share/icons/hicolor/scalable/apps/study-timer.svg"
strip "$STAGE/usr/bin/study-timer"
find "$STAGE" -type d -exec chmod 0755 {} +
find "$STAGE" -type d -exec chmod g-s {} +
dpkg-deb --root-owner-group --build "$STAGE" \
    "$ROOT/dist/study-timer_${VERSION}_amd64.deb"
