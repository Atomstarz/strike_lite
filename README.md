# Strike Lite (Linux)

Тактический шутер 5×5 против ботов. Режимы: разминирование, пуш, защита базы.
Запускается двойным щелчком, консоль не нужна: игра сама появляется в меню приложений (раздел «Игры») и на рабочем столе.

## Установка (выберите один способ)
**1. Ubuntu / Debian / Mint — пакет `.deb`** (для всех пользователей)
```bash
sudo apt install ./StrikeLite-*-amd64.deb
```
Строка «Strike Lite» появится в меню приложений. Ярлык на рабочий стол игра создаст сама при первом запуске.
Удаление: `strike-lite --remove-shortcuts && sudo apt remove strike-lite`.

**2. AppImage — любой дистрибутив, один файл**
```bash
chmod +x StrikeLite-*-x86_64.AppImage     # или: правый клик -> Свойства -> «Разрешить запуск»
./StrikeLite-*-x86_64.AppImage             # или двойной щелчок
```
При первом запуске игра сама создаст ярлыки в меню и на рабочем столе (указывают на этот файл; если перенесёте файл — ярлыки обновятся при следующем запуске).
Нет FUSE? `./StrikeLite-*.AppImage --appimage-extract-and-run`.

**3. tar.gz — без root**
```bash
tar xzf StrikeLite-*-linux-x86_64.tar.gz && cd StrikeLite
./install.sh        # копирует в ~/.local/share/strike-lite и создаёт ярлыки (удалить: ./uninstall.sh)
```
Или просто `./run.sh` без установки.

Ярлыки не нужны? Запустите с `--no-shortcuts` или переменной `STRIKE_NO_SHORTCUTS=1`. Пересоздать: `strike-lite --install-shortcuts`.
Если на рабочем столе серый значок: правый клик -> «Разрешить запуск» (GNOME) / «Доверять» (KDE).

## Где лежат данные
| Что | Где |
|---|---|
| Настройки, оружие (`weapons.cfg`), движение (`movement.cfg`) | `~/.config/StrikeLite/` |
| Логи и краш-отчёты | `~/.local/share/StrikeLite/logs/` |
| Портативный режим | файл `portable.txt` рядом с игрой — всё хранится в папке `data/` (ярлыки не создаются) |

## Управление
WASD — движение, ЛКМ — огонь, ПКМ — прицел, Пробел — прыжок, Ctrl — присед, Shift — тихая ходьба, R — перезарядка, E — установить/разминировать, B — магазин, 1/2/3 — оружие, Esc — пауза, F3 — метрики. Все клавиши меняются в Options -> Controls.

## Если игра тормозит
Options -> Video: Graphics quality -> Low, Anti-aliasing -> OFF (после перезапуска), Max FPS -> 60.

## Если что-то не работает
- Нет окна/чёрный экран: нужен OpenGL 3.3 (`glxinfo | grep "OpenGL version"`), обновите драйвер/Mesa.
- Wayland: игра работает через XWayland (есть в стандартных GNOME/KDE-сессиях).
- Нет звука: проверьте PipeWire/PulseAudio/ALSA (`aplay -l`).
- Пришлите `~/.local/share/StrikeLite/logs/game.log` (и `crash.txt`, если игра упала).

## Сборка из исходников
```bash
sudo apt install build-essential cmake git libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libgl1-mesa-dev libasound2-dev
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release && cmake --build build-linux -j
./build-linux/game
```
Релизные пакеты: `scripts/build_release.sh all` (подробности — `docs/PACKAGING.md`).
