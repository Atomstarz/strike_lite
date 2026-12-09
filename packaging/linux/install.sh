#!/usr/bin/env bash
# Установка БЕЗ root: работает и из tar.gz, и прямо из папки исходников (bash packaging/linux/install.sh).
set -euo pipefail
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/strike-lite"
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICONS="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/256x256/apps"
DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"

if [ -f "$HERE/strike-lite" ]; then
  BIN_SRC="$HERE/strike-lite"
  ASSETS_SRC="$HERE/assets"
  ICON_SRC="$HERE/icon.png"
else
  REPO="$(cd "$HERE/../.." && pwd)"
  if [ -f "$REPO/build-linux/game" ]; then BIN_SRC="$REPO/build-linux/game"
  elif [ -f "$REPO/build/game" ]; then BIN_SRC="$REPO/build/game"
  else
    echo "Бинарник не найден. Сначала соберите проект:"
    echo "  cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release && cmake --build build-linux -j"
    exit 1
  fi
  ASSETS_SRC="$REPO/assets"
  ICON_SRC="$REPO/resources/icon.png"
fi

mkdir -p "$DEST" "$HOME/.local/bin" "$APPS" "$ICONS"
cp -f "$BIN_SRC" "$DEST/strike-lite"
rm -rf "$DEST/assets"
cp -r "$ASSETS_SRC" "$DEST/assets"
cp -f "$ICON_SRC" "$DEST/icon.png"
cp -f "$ICON_SRC" "$ICONS/strike-lite.png"
chmod 0755 "$DEST/strike-lite"
ln -sf "$DEST/strike-lite" "$HOME/.local/bin/strike-lite"

cat > "$APPS/strike-lite.desktop" <<DESKTOP
[Desktop Entry]
Version=1.0
Type=Application
Name=Strike Lite
GenericName=Tactical shooter
Comment=Tactical 5v5 shooter against bots
Exec="$DEST/strike-lite"
Path=$DEST
Icon=$DEST/icon.png
Terminal=false
Categories=Game;ActionGame;
Keywords=shooter;fps;cs;
StartupWMClass=Strike Lite
DESKTOP
chmod 0644 "$APPS/strike-lite.desktop"

if [ -d "$DESKTOP_DIR" ]; then
  cp -f "$APPS/strike-lite.desktop" "$DESKTOP_DIR/strike-lite.desktop"
  chmod 0755 "$DESKTOP_DIR/strike-lite.desktop"
  gio set "$DESKTOP_DIR/strike-lite.desktop" metadata::trusted true 2>/dev/null || true
fi

command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$APPS" || true
command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -q -t -f "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor" || true

echo "Strike Lite установлена в $DEST"
echo "Ищите «Strike Lite» в меню приложений (раздел «Игры») и на рабочем столе."
echo "Если на рабочем столе серый значок: правый клик -> «Разрешить запуск» (GNOME) / «Доверять» (KDE)."