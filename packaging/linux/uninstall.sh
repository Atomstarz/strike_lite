#!/usr/bin/env bash
# Удаляет игру, установленную через install.sh, и её ярлыки. Настройки (~/.config/StrikeLite) остаются.
set -euo pipefail
DEST="${XDG_DATA_HOME:-$HOME/.local/share}/strike-lite"
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICONS="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/256x256/apps"
DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
[ -x "$DEST/strike-lite" ] && "$DEST/strike-lite" --remove-shortcuts || true
rm -rf "$DEST" "$HOME/.local/bin/strike-lite" \
       "$APPS/strike-lite.desktop" "$ICONS/strike-lite.png" "$DESKTOP_DIR/strike-lite.desktop"
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q "$APPS" || true
echo "Strike Lite удалена. Настройки и логи: ~/.config/StrikeLite и ~/.local/share/StrikeLite."