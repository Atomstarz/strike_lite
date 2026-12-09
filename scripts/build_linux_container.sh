#!/usr/bin/env bash
# Сборка Linux-релиза в контейнере Ubuntu 22.04 (glibc 2.35): такой бинарник запустится и на более новых дистрибутивах.
# Сборка на свежем Ubuntu/Arch даёт бинарник, требующий свежую glibc, и на старых системах он не запустится.
# Нужен docker или podman.
set -euo pipefail
cd "$(dirname "$0")/.."
RT="$(command -v podman || command -v docker || true)"
[ -n "$RT" ] || { echo "Установите docker или podman"; exit 1; }
"$RT" run --rm -v "$PWD":/src -w /src ubuntu:22.04 bash -c '
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq && apt-get install -y -qq build-essential cmake git wget file \
    libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev libasound2-dev >/dev/null
  mkdir -p tools
  [ -x tools/appimagetool-x86_64.AppImage ] || { wget -q -O tools/appimagetool-x86_64.AppImage \
    https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage && chmod +x tools/appimagetool-x86_64.AppImage; }
  git config --global --add safe.directory /src
  scripts/build_release.sh linux'
