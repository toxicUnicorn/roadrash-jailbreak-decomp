"""Batch dump for difftest: for each function in the list, sets a breakpoint at its entry (address from
build/ovl_<part>.map), waits up to T s, and on a hit writes <outdir>/<function>.bin (+ .regs, .spad).

  python multidump.py <part> <list.txt> <outdir> [T=8]

Пакетний дамп для difftest: для кожної функції зі списку ставить точку зупину на вході (адреса з
build/ovl_<part>.map), чекає до T с і, якщо точка спрацювала, пише <outdir>/<функція>.bin (+ .regs, .spad).

  python multidump.py <part> <список.txt> <outdir> [T=8]
"""
import os
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from parts import map_symbols, require_duckstation_mcp, write_text  # noqa: E402

GDBClient = require_duckstation_mcp('gdb_client')[0].GDBClient

ROOT = Path(__file__).resolve().parent.parent.parent


def main():
    part, lst, outdir = sys.argv[1], sys.argv[2], Path(sys.argv[3])
    T = float(sys.argv[4]) if len(sys.argv) > 4 else 8
    outdir.mkdir(parents=True, exist_ok=True)
    addrs = {}
    for a, name in map_symbols(ROOT / f'build/ovl_{part}.map', plain=True):
        addrs.setdefault(name, a)
    names = [n.strip() for n in open(lst, encoding='utf-8') if n.strip()]
    c = GDBClient()
    c.connect(port=19000)
    for n in names:
        if n not in addrs or (outdir / f'{n}.bin').exists():
            continue
        a = addrs[n]
        c.pause()
        c.set_breakpoint(a)
        c.resume()
        t0 = time.time()
        hit = False
        while time.time() - t0 < T:
            with c._lock:
                if c._drain_pending_stops(poll_timeout=0.05):
                    hit = True
                    break
        if not hit:
            c.pause()
        r = c.get_registers()
        c.remove_breakpoint(a)
        if r['pc'] == a:
            data = bytearray()
            for x in range(0x80000000, 0x80200000, 0x400):
                data += c.read_memory(x, 0x400)
            (outdir / f'{n}.bin').write_bytes(data)
            (outdir / f'{n}.bin.spad').write_bytes(c.read_memory(0x1F800000, 0x400))
            write_text(outdir / f'{n}.bin.regs', '\n'.join(f'{k}={v:08X}' for k, v in r.items()))
            print('dump', n, flush=True)
        else:
            print('—', n, flush=True)
        c.resume()
    c.disconnect()


if __name__ == '__main__':
    main()
