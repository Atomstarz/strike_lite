# Сборка, упаковка, тестирование

## Подход
| Задача | Решение | Почему |
|---|---|---|
| Windows | **Кросс-сборка MinGW-w64 с Linux** (основной) / MSVC (запасной, `scripts/build_release.ps1`) | Вы работаете на Linux, Visual Studio не нужна; результат — один статический `.exe` без VC++ Redist |
| Установщик Windows | **NSIS** | Собирается нативно на Linux (`makensis`), бесплатный, тихая установка `/S`, русский язык. Inno Setup на Linux потребовал бы Wine |
| Linux | GCC, динамически к системным libc/X11/GL, статически libstdc++/libgcc | Системные библиотеки есть на любом десктопе; собирайте в контейнере Ubuntu 22.04 — тогда запустится и на более новых системах |
| Linux-пакеты | **.deb + AppImage + tar.gz** | .deb — системная установка с пунктом меню; AppImage — один файл; tar.gz — установка без root (`install.sh`). Во всех случаях игра сама создаёт ярлыки в меню и на рабочем столе при первом запуске (`--install-shortcuts`, `--remove-shortcuts`, `--no-shortcuts`) |

## Слои
`src/Platform/Platform.h` — интерфейс `IPlatform` (пути, краш-хендлер, память, ошибка), общая часть `platform_common.cpp`,
реализации `platform_linux.cpp` / `platform_win.cpp`. Игровой код не содержит `#ifdef`; окно, ввод, звук, GL — raylib.
Пути — `std::filesystem` + UTF-8; `wchar_t` только внутри `platform_win.cpp`.

## Пошагово
### Linux
```bash
scripts/build_linux_container.sh      # чисто, в Ubuntu 22.04 (нужен docker/podman)
# или на своей машине:
scripts/build_release.sh linux
```
Результат: `dist/StrikeLite-<v>-linux-x86_64.tar.gz`, `dist/StrikeLite-<v>-x86_64.AppImage`, `SHA256SUMS.txt`.

### Windows (с Linux)
```bash
sudo apt install mingw-w64 nsis zip
scripts/build_release.sh windows
```
Результат: `...-windows-x64-setup.exe`, `...-windows-x64-portable.zip`.
Быстрая проверка под Wine: `wine build-win/game.exe` (GL через Mesa). Wine **не заменяет** тест на настоящей Windows
(драйверы GPU, SmartScreen, антивирус, DPI, установщик).

### Всё сразу / CI
`scripts/build_release.sh all` или тег `v0.9.0` → GitHub Actions (`.github/workflows/release.yml`) соберёт и опубликует релиз.

## Версия
Одно место: `project(StrikeLite VERSION X.Y.Z)` в `CMakeLists.txt` → `version.h` (меню, лог, `--version`), ресурс Windows
(свойства exe), имена артефактов (скрипты читают версию оттуда же).

## Проверка зависимостей
```bash
ldd build-linux/game                                 # только libc, libm, libX11/GL/asound и т.п.; НЕТ libstdc++/libgcc
readelf -d build-linux/game | grep NEEDED
x86_64-w64-mingw32-objdump -p build-win/game.exe | grep "DLL Name"   # только системные KERNEL32, USER32, OPENGL32, ... (нет libgcc/libstdc++/libwinpthread)
```
На Windows: `dumpbin /dependents StrikeLite.exe` или Dependencies.exe.

## Оптимизация и метрики
Флаги: Linux/MinGW `-O2 -DNDEBUG` + LTO, `-ffp-contract=off`; MSVC `/O2 /GL /LTCG /fp:precise`.
`-march=native` (`-DSTRIKE_NATIVE=ON`) — только для себя: бинарник не запустится на более старых CPU и может дать другие float-результаты.
`-ffast-math` не используется: он разрешает переставлять и склеивать операции, и симуляция движения перестаёт быть
детерминированной (клиент ≠ сервер, Linux ≠ Windows).
Встроенный профилировщик: каждые 10 секунд боя в лог пишется строка
`perf 10s fps=… frame_ms avg=… p95=… p99=… max=… update_ms=… draw_ms=… rss_mb=…`; F3 показывает то же на экране.
Отчёт для сравнения сборок: пришлите эти строки из `game.log` с обеих платформ + модель CPU/GPU + режим (`режим, 5v5`).
Профилирование глубже: Linux — `perf record -g ./game`, `valgrind --tool=callgrind`; Windows — Tracy / Superluminal / VTune.
Смотреть в первую очередь: `updateBots` (A* и лучи), `draw` (число DrawCube), аллокации `std::vector` в горячем цикле.

## Чек-лист «чистая машина»
**Windows (без VS и VC++ Redist):** установить из setup.exe → игра запускается из меню Пуск → ярлык на рабочем столе есть →
настройки сохраняются после перезапуска → путь установки с пробелом/кириллицей → другой пользователь Windows → без интернета →
с включённым антивирусом → портативный ZIP из папки `D:\Игры\Strike Lite` без прав администратора → удаление: нет остатков
в `Program Files` и в меню Пуск → `%LOCALAPPDATA%\StrikeLite\logs\game.log` создаётся.
**Linux (другой дистрибутив, чистая установка):** AppImage `chmod +x` и двойной клик → tar.gz + `./install-desktop.sh` →
иконка в меню и на рабочем столе → X11 и Wayland-сессия → путь с пробелами/кириллицей → другой пользователь → без интернета →
`~/.config/StrikeLite` и `~/.local/share/StrikeLite/logs` создаются → `--remove` убирает ярлыки.

## Если что-то пошло не так
- **SmartScreen:** «Подробнее» → «Выполнить в любом случае»; приложите `SHA256SUMS.txt`. Полностью убирается только платной подписью.
- **AppImage не запускается:** `chmod +x`; нет FUSE → `--appimage-extract-and-run` (или `sudo apt install libfuse2`).
- **Нет иконки:** tar.gz → `./install-desktop.sh`; GNOME-ярлык серый → «Разрешить запуск»; AppImage → AppImageLauncher.
- **Нет звука:** Linux — `aplay -l`, PipeWire/PulseAudio; Windows — устройство вывода по умолчанию. В `game.log` ищите `[raylib] ... AUDIO`.
- **Не сохраняются настройки:** проверьте права на `~/.config/StrikeLite` / `%APPDATA%\StrikeLite`; в логе первая строка `config: …`.
- **Чёрный экран / «Failed to initialize GLFW/OpenGL»:** нужен OpenGL 3.3, обновить драйвер; в логе `[raylib] GL:`.
- **Краш:** `crash.txt` (+ `crash.dmp` на Windows) лежат рядом с `game.log`. Имена функций в Linux-стеке: `addr2line -Cfe strike-lite <адрес>`.

## Ярлыки и установка без консоли
| Платформа | Как появляется иконка |
|---|---|
| Windows, установщик | NSIS ставит ярлыки в «Пуск» и (по галочке) на рабочий стол, запись в «Программы и компоненты» |
| Windows, ZIP | `Create-Shortcuts.bat` (двойной щелчок) |
| Linux, .deb | `/usr/share/applications/strike-lite.desktop` + иконка hicolor; ярлык на рабочий стол игра создаёт при первом запуске |
| Linux, AppImage / tar.gz | игра при первом запуске пишет `~/.local/share/applications/strike-lite.desktop`, иконку и ярлык на рабочем столе (путь берётся из `$APPIMAGE` или `/proc/self/exe`); при переносе файла ярлыки обновляются |
Не создаются в портативном режиме (`portable.txt`).

## Производительность (измерения)
| Что | Было | Стало |
|---|---|---|
| Вершин уровня на кадр (высокое качество) | 14 664 | 3 802 (среднее) / низкое 1 923 |
| Поиск пути (A*), мс на вызов | 0.149 | 0.088 |
| Пик тика ботов (10 шт), мс | 1.90 | 0.77 |
| Средний тик ботов, мс | 0.020 | 0.017 |
Что включено: отсечение за камерой и очень далёких объектов, упрощённые боксы дальше 10/18/30 м (низкое/среднее/высокое), разнесённый по времени пересчёт путей ботов, переиспользуемые буферы A*, спрямление пути с ограниченной дальностью. На слабом железе: Options -> Video -> Graphics quality = Low, Anti-aliasing = OFF.
