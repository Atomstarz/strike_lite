#!/bin/sh
# Запуск из tar.gz: не требует root. Если рядом есть папка lib/ — подключаем её (для случая, когда .so кладутся рядом).
HERE="$(dirname "$(readlink -f "$0")")"
[ -d "$HERE/lib" ] && export LD_LIBRARY_PATH="$HERE/lib:${LD_LIBRARY_PATH:-}"
cd "$HERE"
exec "$HERE/strike-lite" "$@"
