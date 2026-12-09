#!/usr/bin/env bash
# Релизная сборка и упаковка. Запускать из любой папки: bash scripts/build_release.sh [linux|windows|all]
set -euo pipefail
cd "$(dirname "$0")/.."
TARGET="${1:-linux}"
VERSION="$(sed -n 's/^project(StrikeLite VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
[ -n "$VERSION" ] || { echo "Не удалось прочитать версию из CMakeLists.txt"; exit 1; }
DIST="$PWD/dist"; STAGE="$PWD/dist/_stage"
JOBS="$(nproc 2>/dev/null || echo 4)"
rm -rf "$STAGE"; mkdir -p "$DIST" "$STAGE"
echo "== Strike Lite $VERSION, цель: $TARGET =="

build_linux() {
  cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DBUILD_MOVEMENT_TEST=ON
  cmake --build build-linux -j"$JOBS" --target game movement_test
  local test_out
  test_out="$(./build-linux/movement_test)"
  grep -q "ОДИНАКОВО" <<< "$test_out" || { echo "Тест движения НЕ прошёл"; exit 1; }

  # --- tar.gz (портативный, без root) ---
  local name="StrikeLite-$VERSION-linux-x86_64"; local dir="$STAGE/$name/StrikeLite"
  mkdir -p "$dir"
  cp build-linux/game "$dir/strike-lite"; strip "$dir/strike-lite"
  cp -r assets "$dir/assets"; cp resources/icon.png "$dir/icon.png"
  cp packaging/linux/run.sh packaging/linux/install.sh packaging/linux/uninstall.sh "$dir/"
  cp README.md "$dir/README.md"
  chmod 0755 "$dir/strike-lite" "$dir/run.sh" "$dir/install.sh" "$dir/uninstall.sh"
  (cd "$STAGE/$name" && tar czf "$DIST/$name.tar.gz" StrikeLite)

  # --- .deb (Debian/Ubuntu/Mint): системная установка, пункт в меню приложений ---
  if command -v dpkg-deb >/dev/null 2>&1; then bash scripts/make_deb.sh "$VERSION" "$dir" "$DIST"
  else echo "!! dpkg-deb не найден — .deb пропущен"; fi

  # --- AppImage ---
  local tool; tool="$(command -v appimagetool || true)"
  [ -z "$tool" ] && [ -x tools/appimagetool-x86_64.AppImage ] && tool="$PWD/tools/appimagetool-x86_64.AppImage"
  if [ -z "$tool" ]; then
    echo "!! appimagetool не найден — AppImage пропущен. Скачайте: https://github.com/AppImage/appimagetool/releases (положите в tools/)"
    return
  fi
  local app="$STAGE/AppDir"
  mkdir -p "$app/usr/bin"
  cp "$dir/strike-lite" "$app/usr/bin/"; cp -r assets "$app/usr/bin/assets"; cp resources/icon.png "$app/usr/bin/icon.png"
  cp packaging/linux/AppRun "$app/AppRun"; chmod 0755 "$app/AppRun"
  tr -d '\r' < packaging/linux/strike-lite.desktop > "$app/strike-lite.desktop"
  cp resources/icon.png "$app/strike-lite.png"
  ln -sf strike-lite.png "$app/.DirIcon"
  ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$tool" "$app" "$DIST/StrikeLite-$VERSION-x86_64.AppImage"
}

build_windows() {
  cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw.cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_MOVEMENT_TEST=OFF
  cmake --build build-win -j"$JOBS" --target game
  local base="$STAGE/win/StrikeLite"
  mkdir -p "$base"
  x86_64-w64-mingw32-strip -s build-win/game.exe -o "$base/StrikeLite.exe"
  cp -r assets "$base/assets"; cp resources/icon.png "$base/icon.png"; cp packaging/windows/README.txt "$base/README.txt"

  if command -v makensis >/dev/null 2>&1; then
    makensis -V2 -DVERSION="$VERSION" -DSTAGE="$base" -DICON="$PWD/resources/icon.ico" \
      -DOUTFILE="$DIST/StrikeLite-$VERSION-windows-x64-setup.exe" packaging/windows/installer.nsi
  else
    echo "!! makensis не найден — установщик пропущен (sudo apt install nsis)"
  fi
  echo "Портативный режим: настройки и логи лежат в папке data рядом с StrikeLite.exe." > "$base/portable.txt"
  cp packaging/windows/Create-Shortcuts.bat "$base/"
  (cd "$STAGE/win" && zip -qr "$DIST/StrikeLite-$VERSION-windows-x64-portable.zip" StrikeLite)
}

case "$TARGET" in
  linux)   build_linux ;;
  windows) build_windows ;;
  all)     build_linux; build_windows ;;
  *) echo "Использование: $0 [linux|windows|all]"; exit 1 ;;
esac

rm -rf "$STAGE"
(cd "$DIST" && sha256sum StrikeLite-* > SHA256SUMS.txt)
echo; echo "== Готово. Артефакты в $DIST =="; ls -lh "$DIST"; cat "$DIST/SHA256SUMS.txt"