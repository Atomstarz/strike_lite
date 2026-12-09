#!/usr/bin/env bash
# Сборка .deb (Debian, Ubuntu, Mint...): ставится в /opt/strike-lite, команда /usr/bin/strike-lite,
# пункт «Strike Lite» в меню приложений и иконка (системные, для всех пользователей).
# Использование: bash scripts/make_deb.sh <версия> <папка с strike-lite, assets/, icon.png> <папка результата>
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="$1"; SRC="$2"; OUT="$3"
MAINT="${STRIKE_MAINTAINER:-Strike Lite Team <noreply@example.com>}"
ROOT="$(mktemp -d)"; trap 'rm -rf "$ROOT"' EXIT
D="$ROOT/strike-lite_${VERSION}_amd64"
mkdir -p "$D/DEBIAN" "$D/opt/strike-lite" "$D/usr/bin" \
         "$D/usr/share/applications" \
         "$D/usr/share/icons/hicolor/256x256/apps" \
         "$D/usr/share/pixmaps"
cp "$SRC/strike-lite" "$D/opt/strike-lite/"
cp -r "$SRC/assets" "$D/opt/strike-lite/"
cp "$SRC/icon.png" "$D/opt/strike-lite/"
ln -s /opt/strike-lite/strike-lite "$D/usr/bin/strike-lite"
tr -d '\r' < packaging/linux/strike-lite.desktop > "$D/usr/share/applications/strike-lite.desktop"
cp "$SRC/icon.png" "$D/usr/share/icons/hicolor/256x256/apps/strike-lite.png"
cp "$SRC/icon.png" "$D/usr/share/pixmaps/strike-lite.png"
find "$D" -type d -exec chmod 0755 {} +
find "$D" -type f -exec chmod 0644 {} +
chmod 0755 "$D/opt/strike-lite/strike-lite"
SIZE="$(du -sk "$D" | cut -f1)"
cat > "$D/DEBIAN/control" <<CTRL
Package: strike-lite
Version: ${VERSION}
Section: games
Priority: optional
Architecture: amd64
Installed-Size: ${SIZE}
Depends: libc6 (>= 2.31), libx11-6, libgl1, libasound2 | libasound2t64
Maintainer: ${MAINT}
Description: Strike Lite - tactical 5v5 shooter against bots
 Bomb defusal, push and base defense modes, economy and shop,
 CS-style movement. Settings are stored in ~/.config/StrikeLite.
CTRL
for s in postinst postrm; do
cat > "$D/DEBIAN/$s" <<'SH'
#!/bin/sh
set -e
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q /usr/share/applications || true
command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
command -v update-menus >/dev/null 2>&1 && update-menus || true
exit 0
SH
chmod 0755 "$D/DEBIAN/$s"
done
mkdir -p "$OUT"
dpkg-deb --build --root-owner-group "$D" "$OUT/StrikeLite-${VERSION}-amd64.deb" >/dev/null
echo "Собран: $OUT/StrikeLite-${VERSION}-amd64.deb"