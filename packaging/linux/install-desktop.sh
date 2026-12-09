#!/usr/bin/env bash
# Создаёт ярлык в меню приложений и на рабочем столе. Удаление: ./install-desktop.sh --remove
# Работает без root: пишет только в ~/.local/share/applications и на рабочий стол пользователя.
set -e
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
ENTRY="$APPS/strike-lite.desktop"

refresh() { command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$APPS" 2>/dev/null || true; }

if [ "${1:-}" = "--remove" ]; then
  rm -f "$ENTRY" "$DESKTOP_DIR/strike-lite.desktop"; refresh
  echo "Ярлыки удалены."; exit 0
fi

mkdir -p "$APPS"
cat > "$ENTRY" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Strike Lite
Comment=Tactical 5v5 shooter against bots
Exec="$HERE/run.sh"
Path=$HERE
Icon=$HERE/icon.png
Terminal=false
Categories=Game;ActionGame;
DESKTOP
chmod +x "$ENTRY"
if [ -d "$DESKTOP_DIR" ]; then
  cp "$ENTRY" "$DESKTOP_DIR/strike-lite.desktop"
  chmod +x "$DESKTOP_DIR/strike-lite.desktop"
  # GNOME: пометить ярлык на рабочем столе доверенным (иначе будет серый значок «Разрешить запуск»)
  gio set "$DESKTOP_DIR/strike-lite.desktop" metadata::trusted true 2>/dev/null || true
fi
refresh
echo "Готово: Strike Lite в меню приложений (и на рабочем столе, если он есть)."
echo "Если на рабочем столе значок серый: правый клик -> «Разрешить запуск» (GNOME) / «Доверять» (KDE и др.)."
