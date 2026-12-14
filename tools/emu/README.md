# Image tests in DuckStation

Scripts that run the NM image and the original in a portable DuckStation with the GDB server (port 19000) and the
duckstation_mcp package (path to its `src` in `DSMCP_SRC`, default `~/Tools/Duckstation_MCP/src`). The portable
DuckStation folder is `DS_DIR` (default `./ds`), Python is `PY` (default `python`).

duckstation_mcp is an external dependency that is not public yet, so these scripts (and
`tools/difftest/multidump.py`) only work where a checkout of it exists. Without it they stop with a message
naming `DSMCP_SRC`.

- `dsdrive.py` — start an image, press buttons without window focus (PostMessage), capture the window, quit.
  The controller in settings.ini must be `DigitalController`: with an analog one the game switches to layout 3,
  where the throttle is not mapped.
- `gdbtool.py` — breakpoints, registers, memory dump.
- `drive.sh` — Time Trial and driving with keys (not deterministic: presses are not tied to frames).
- `padplay.py`, `detrun.sh` — deterministic input: at the Pad_Poll entry the script writes buttons into the raw pad
  buffer D_800D70E0 on a schedule by gGameState->frame (1/300 s from the race start) and captures the screen at the
  given frames. `bash detrun.sh <cue|name in build_nm> <Pad_Poll address from the image map file> <shot prefix>`.
  Pad_Poll in the original is at 0x8001C5F8; in an NM image take it from `build_nm/<name>.maps/slus_010.53.map`.

---

# Тести образів у DuckStation

Скрипти для запуску NM-образу й оригіналу в портативній DuckStation з GDB-сервером (порт 19000) і пакетом
duckstation_mcp (шлях до `src` — у змінній `DSMCP_SRC`, типово `~/Tools/Duckstation_MCP/src`). Тека портативної
DuckStation — `DS_DIR` (типово `./ds`), Python — `PY` (типово `python`).

duckstation_mcp — зовнішня залежність, поки не опублікована, тож ці скрипти (і `tools/difftest/multidump.py`)
працюють лише там, де є її копія. Без неї вони зупиняються з повідомленням, що називає `DSMCP_SRC`.

- `dsdrive.py` — запуск образу, кнопки без фокусу вікна (PostMessage), знімок вікна, завершення.
  Контролер у settings.ini має бути `DigitalController`: з аналоговим гра вмикає розкладку 3, де газ не призначено.
- `gdbtool.py` — точки зупину, регістри, дамп пам'яті.
- `drive.sh` — Time Trial і їзда клавішами (не детерміновано: натискання не прив'язані до кадрів).
- `padplay.py`, `detrun.sh` — детерміноване введення: на вході в Pad_Poll скрипт пише кнопки в сирий буфер
  пада D_800D70E0 за розкладом від gGameState->frame (1/300 с від старту гонки) і знімає екран на заданих кадрах.
  `bash detrun.sh <cue|назва в build_nm> <адреса Pad_Poll з map-файлу образу> <префікс знімків>`.
  Адреса Pad_Poll в оригіналі — 0x8001C5F8; в NM-образі — з `build_nm/<назва>.maps/slus_010.53.map`.
