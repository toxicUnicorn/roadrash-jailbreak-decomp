"""Controls a portable DuckStation for image tests: launch, buttons, window screenshots.

  python dsdrive.py setup                      — set up the portable copy ($DS_DIR, default ./ds)
  python dsdrive.py start <cue>                — launch an image
  python dsdrive.py keys <btn[:ms]> ... [--gap ms]  — press buttons in turn (Start, Cross, Up, Wait:2000…)
  python dsdrive.py shot <png>                 — window screenshot
  python dsdrive.py kill

Керування портативною DuckStation для тестів образів: запуск, кнопки, знімки вікна.

  python dsdrive.py setup                      — налаштувати портативну копію ($DS_DIR, типово ./ds)
  python dsdrive.py start <cue>                — запустити образ
  python dsdrive.py keys <btn[:ms]> ... [--gap ms]  — натиснути кнопки по черзі (Start, Cross, Up, Wait:2000…)
  python dsdrive.py shot <png>                 — знімок вікна
  python dsdrive.py kill
"""
import os
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from parts import require_duckstation_mcp  # noqa: E402

background_input, keyboard_input, process, window_capture = require_duckstation_mcp(
    'background_input', 'keyboard_input', 'process', 'window_capture')

DS = Path(os.environ.get('DS_DIR', 'ds'))  # portable DuckStation folder / тека портативної DuckStation
EXE = DS / 'duckstation-qt-x64-ReleaseLTCG.exe'
INI = DS / 'settings.ini'


def setup():
    src = Path(os.environ.get('DS_SETTINGS', os.path.expandvars(r'%LOCALAPPDATA%\DuckStation\settings.ini')))
    shutil.copy2(src, INI)
    print(background_input.configure_background_input(str(INI)))
    t = INI.read_text(encoding='utf-8-sig')
    t += ('\n[Debug]\nEnableGDBServer = true\nGDBServerPort = 19000\n\n[Logging]\nLogToFile = true\n'
          '\n[BIOS]\nSearchDirectory = bios\n')
    t = t.replace('[Main]\n', '[Main]\nPauseOnFocusLoss = false\nConfirmPowerOff = false\nStartFullscreen = false\n'
                  'SaveStateOnExit = false\n', 1)
    INI.write_text(t, encoding='utf-8')


def hwnd():
    pids = [p['pid'] for p in process.find_processes() if (p.get('exe') or '').lower().startswith(str(DS).lower())]
    w = window_capture.find_window(pids)
    return w


def start(cue):
    print(process.launch(str(EXE), cue, ['-batch', '-fastboot']))


def keys(args):
    gap = 250
    if '--gap' in args:
        i = args.index('--gap'); gap = int(args[i + 1]); args = args[:i] + args[i + 2:]
    w = hwnd()
    target = window_capture.find_input_window(int(w['hwnd'], 16))['hwnd']
    target = int(target, 16) if isinstance(target, str) else target
    kb = keyboard_input.BackgroundKeyboard()
    for a in args:
        name, _, ms = a.partition(':')
        if name == 'Wait':
            time.sleep(int(ms) / 1000); continue
        kb.press(target, name, int(ms or 120), INI)
        time.sleep(gap / 1000)


def shot(png):
    w = hwnd()
    print(window_capture.capture_window(int(w['hwnd'], 16), Path(png)))


if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'setup': setup()
    elif cmd == 'start': start(sys.argv[2])
    elif cmd == 'keys': keys(sys.argv[2:])
    elif cmd == 'shot': shot(sys.argv[2])
    elif cmd == 'kill':
        # kills only the portable copy used by this tool ($DS_DIR, default ./ds), never the user's own DuckStation
        # завершує лише портативну копію цього інструмента ($DS_DIR, типово ./ds), а не власну DuckStation
        # користувача
        import psutil
        for pr in psutil.process_iter(['pid', 'exe']):
            if (pr.info.get('exe') or '').lower().startswith(str(DS).lower()):
                pr.kill(); print('stopped', pr.info['pid'])
