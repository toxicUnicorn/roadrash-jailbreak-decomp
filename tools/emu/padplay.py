"""Deterministic input: on every entry to Pad_Poll writes pad 1 buttons into the raw buffer D_800D70E0
on a schedule driven by gGameState->frame (1/300 s since race start) and takes screenshots at given frames.

  python padplay.py <Pad_Poll address> <screenshot prefix> [end_frame]

The schedule is in SCHEDULE: (from, to, buttons). Buttons use PS1 names; the bits are active low (0 = pressed):
raw[2]: Select 0, L3 1, R3 2, Start 3, Up 4, Right 5, Down 6, Left 7;
raw[3]: L2 0, R2 1, L1 2, R1 3, Tri 4, Circle 5, Cross 6, Square 7.

Детерміноване введення: на кожному вході в Pad_Poll пише кнопки пада 1 у сирий буфер D_800D70E0
за розкладом від gGameState->frame (1/300 с від старту перегонів) і робить знімки на заданих кадрах.

  python padplay.py <адреса Pad_Poll> <префікс знімків> [кінець_кадру]

Розклад задано в SCHEDULE: (від, до, кнопки). Кнопки названо як на PS1; натиснутій кнопці відповідає біт 0:
raw[2]: Select 0, L3 1, R3 2, Start 3, Up 4, Right 5, Down 6, Left 7;
raw[3]: L2 0, R2 1, L1 2, R1 3, Tri 4, Circle 5, Cross 6, Square 7.
"""
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from parts import require_duckstation_mcp  # noqa: E402

GDBClient = require_duckstation_mcp('gdb_client')[0].GDBClient

B2 = {'Select': 0, 'L3': 1, 'R3': 2, 'Start': 3, 'Up': 4, 'Right': 5, 'Down': 6, 'Left': 7}
B3 = {'L2': 0, 'R2': 1, 'L1': 2, 'R1': 3, 'Triangle': 4, 'Circle': 5, 'Cross': 6, 'Square': 7}
RAW = 0x800D70E0
GS = 0x8005B2F8
P1 = 0x8005B38C  # gPlayer1Racer

# frames are gGameState->frame units (300 per second)
# кадри — одиниці gGameState->frame (300 на секунду)
SCHEDULE = [
    (0, 1800, ['Cross']),
    (1800, 2100, ['Cross', 'Left']),
    (2100, 3300, ['Cross']),
    (3300, 3600, ['Cross', 'Right']),
    (3600, 6000, ['Cross']),
    (6000, 6600, ['Cross', 'Left']),
    (6600, 9000, ['Cross']),
]
SHOTS = [1500, 3000, 4500, 6000, 7500, 9000]
PY = sys.executable
DS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dsdrive.py')


def raw_for(frame):
    b2, b3 = 0xFF, 0xFF
    for lo, hi, keys in SCHEDULE:
        if lo <= frame < hi:
            for k in keys:
                if k in B2:
                    b2 &= ~(1 << B2[k])
                else:
                    b3 &= ~(1 << B3[k])
    return bytes([b2, b3])


def wait_stop(c, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        with c._lock:
            if c._drain_pending_stops(poll_timeout=0.02):
                return True
    return False


def main():
    poll = int(sys.argv[1], 16)
    prefix = sys.argv[2]
    end = int(sys.argv[3]) if len(sys.argv) > 3 else SHOTS[-1]
    c = GDBClient()
    c.connect(port=19000)
    c.pause()
    c.set_breakpoint(poll)
    shots = list(SHOTS)
    first = None
    while True:
        c.resume()
        if not wait_stop(c, 10):
            c.pause()
        gs = int.from_bytes(c.read_memory(GS, 4), 'little')
        frame = int.from_bytes(c.read_memory(gs + 0x10, 4), 'little', signed=True)
        if first is None:
            first = frame
            print('first frame', frame, flush=True)
        c.write_memory(RAW + 2, raw_for(frame))
        while shots and frame >= shots[0]:
            s = shots.pop(0)
            subprocess.run([PY, DS, 'shot', f'{prefix}_{s}.png'], capture_output=True)
            r = int.from_bytes(c.read_memory(P1, 4), 'little')
            st = c.read_memory(r + 0xB8, 12) + c.read_memory(r + 0x1E0, 4) + c.read_memory(r + 0x238, 4)
            x, y, z, spd, fl = (int.from_bytes(st[i:i + 4], 'little', signed=True) for i in range(0, 20, 4))
            print(f'shot {s} frame {frame}: pos=({x},{y},{z}) speed={spd} flags={fl & 0xFFFFFFFF:08X}', flush=True)
        if frame >= end:
            break
    c.remove_breakpoint(poll)
    c.write_memory(RAW + 2, b'\xff\xff')
    c.resume()
    c.disconnect()


if __name__ == '__main__':
    main()
