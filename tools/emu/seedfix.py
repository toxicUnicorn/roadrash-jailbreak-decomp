"""Waits for entry to Race_Start and writes a fixed RNG state (gRandSeed) so race setup runs the same way.

  python seedfix.py [Race_Start address=800119C0] [seed=12345678] [timeout_s=180]

Чекає на вхід у Race_Start і записує сталий стан генератора випадкових чисел (gRandSeed), щоб підготовка
перегонів щоразу відбувалась однаково.

  python seedfix.py [адреса Race_Start=800119C0] [засів=12345678] [тайм-аут_с=180]
"""
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from parts import require_duckstation_mcp  # noqa: E402

GDBClient = require_duckstation_mcp('gdb_client')[0].GDBClient

SEED_ADDR = 0x8005B4A8 # gRandSeed (the EXE data is pinned — the same address in the NM image) / gRandSeed (дані EXE закріплені — та сама адреса в NM-образі)


def main():
    addr = int(sys.argv[1], 16) if len(sys.argv) > 1 else 0x800119C0
    seed = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0x12345678
    timeout = float(sys.argv[3]) if len(sys.argv) > 3 else 180
    c = GDBClient()
    c.connect(port=19000)
    c.pause()
    c.set_breakpoint(addr)
    c.resume()
    t0 = time.time()
    hit = False
    while time.time() - t0 < timeout:
        with c._lock:
            if c._drain_pending_stops(poll_timeout=0.05):
                hit = True
                break
    if not hit:
        c.pause()
        hit = c.get_registers()['pc'] == addr
    if hit:
        c.write_memory(SEED_ADDR, seed.to_bytes(4, 'little'))
        print(f'Race_Start: gRandSeed = {seed:08X}', flush=True)
    else:
        print('Race_Start not hit', flush=True)
    c.remove_breakpoint(addr)
    c.resume()
    c.disconnect()


if __name__ == '__main__':
    main()
