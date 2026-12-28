#!/bin/sh
set -eu

OUT="$1"
BIN="$2"
ARCH="$3"
PACKAGE="$4"
VERSION="$5"
MAINTAINER="$6"
DESCRIPTION="$7"
HOMEPAGE="$8"
DEPENDS="$9"

WORK="${OUT}.tmp"
rm -rf "$WORK"
trap 'rm -rf "$WORK"' EXIT INT TERM HUP

ROOT="$WORK/root"
BIN_DST="$ROOT/data/data/com.termux/files/usr/bin/daijin"

mkdir -p "$ROOT/DEBIAN" "$(dirname "$BIN_DST")"
cp "$BIN" "$BIN_DST"
chmod 0755 "$BIN_DST"

SIZE="$(du -sk "$ROOT" | awk '{print $1}')"

cat > "$ROOT/DEBIAN/control" <<CONTROL
Package: $PACKAGE
Architecture: $ARCH
Installed-Size: $SIZE
Maintainer: $MAINTAINER
Version: $VERSION
Homepage: $HOMEPAGE
Depends: $DEPENDS
Description: $DESCRIPTION
CONTROL
chmod 0644 "$ROOT/DEBIAN/control"

rm -f "$OUT"
dpkg-deb --build "$ROOT" "$OUT" >/dev/null
