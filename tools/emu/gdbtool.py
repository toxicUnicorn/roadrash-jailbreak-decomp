"""GDB helper for DuckStation (via duckstation_mcp.gdb_client).

  python gdbtool.py hit <addr> [n] [--mem addr:len ...] [--argmem reg:len ...] [--timeout s]
      sets a breakpoint, waits for n hits (1 by default) and on each hit prints a0–a3, ra, sp
      and the given memory (at an absolute address or at the address in a register: --argmem a0:64)
  python gdbtool.py ret <addr> [n]      — the same, then runs to the return (breakpoint on ra) and prints v0
  python gdbtool.py mem <addr> <len>    — memory dump (pause → read → resume)
  python gdbtool.py regs

GDB-помічник для DuckStation (через duckstation_mcp.gdb_client).

  python gdbtool.py hit <addr> [n] [--mem addr:len ...] [--argmem reg:len ...] [--timeout s]
      ставить точку зупину, чекає, доки вона спрацює n разів (типово 1), і щоразу друкує a0–a3, ra, sp
      і вказану пам'ять (за абсолютною адресою або за адресою з регістра: --argmem a0:64)
  python gdbtool.py ret <addr> [n]      — те саме, а ще виконує до повернення (точка зупину на ra) і друкує v0
  python gdbtool.py mem <addr> <len>    — дамп пам'яті (пауза → читання → продовження)
  python gdbtool.py regs
"""
import os
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from parts import require_duckstation_mcp  # noqa: E402

GDBClient = require_duckstation_mcp('gdb_client')[0].GDBClient


def conn():
    c = GDBClient()
    c.connect(port=19000)
    return c


def wait_stop(c, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        with c._lock:
            if c._drain_pending_stops(poll_timeout=0.05):
                return True
    return False


def hexdump(b, base):
    return '\n'.join(f'  {base + i:08X}: ' + ' '.join(f'{x:02X}' for x in b[i:i + 16]) for i in range(0, len(b), 16))


def parse(args):
    opts = {'mem': [], 'argmem': [], 'timeout': 30.0}
    pos, cur = [], None
    for a in args:
        if a in ('--mem', '--argmem', '--timeout'):
            cur = a[2:]
            continue
        if cur == 'timeout':
            opts['timeout'] = float(a); cur = None
        elif cur:
            opts[cur].append(a)
        else:
            pos.append(a)
    return pos, opts


def show(c, r, opts):
    print('  ' + ' '.join(f'{k}={r[k]:08X}' for k in ('a0', 'a1', 'a2', 'a3', 'v0', 'ra', 'sp') if k in r))
    for m in opts['mem']:
        a, n = m.split(':'); a = int(a, 16); n = int(n, 0)
        print(hexdump(c.read_memory(a, n), a))
    for m in opts['argmem']:
        reg, n = m.split(':'); a = r[reg]; n = int(n, 0)
        if 0x80000000 <= a < 0x80200000:
            print(f'  [{reg}]'); print(hexdump(c.read_memory(a, n), a))


def hit(args, with_ret=False):
    pos, opts = parse(args)
    addr = int(pos[0], 16); n = int(pos[1]) if len(pos) > 1 else 1
    c = conn()
    c.pause()
    c.set_breakpoint(addr)
    for k in range(n):
        c.resume()
        if not wait_stop(c, opts['timeout']):
            c.pause()
            r = c.get_registers()
            if r['pc'] != addr:
                print(f'not hit within {opts["timeout"]} s (pc={r["pc"]:08X})'); break
        r = c.get_registers()
        print(f'#{k} pc={r.get("pc", 0):08X}')
        show(c, r, opts)
        if with_ret:
            ra = r['ra']
            c.remove_breakpoint(addr); c.set_breakpoint(ra); c.resume()
            if wait_stop(c, opts['timeout']):
                r2 = c.get_registers()
                print(f'  return: v0={r2["v0"]:08X} v1={r2["v1"]:08X}')
                show(c, r2, {'mem': opts['mem'], 'argmem': []})
            c.remove_breakpoint(ra); c.set_breakpoint(addr)
    c.remove_breakpoint(addr)
    c.resume()
    c.disconnect()


if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'hit':
        hit(sys.argv[2:])
    elif cmd == 'ret':
        hit(sys.argv[2:], with_ret=True)
    elif cmd == 'mem':
        c = conn(); c.pause()
        a = int(sys.argv[2], 16); n = int(sys.argv[3], 0)
        print(hexdump(c.read_memory(a, n), a)); c.resume(); c.disconnect()
    elif cmd == 'regs':
        c = conn(); c.pause(); print(c.get_registers()); c.resume(); c.disconnect()


def dumpat(addr, out, timeout=120.0):
    """Breakpoint at addr → registers + a full 2 MB RAM dump into out (.bin) and out.regs.

    Точка зупину на addr → регістри + повний дамп 2 МБ RAM у out (.bin) і out.regs."""
    c = conn()
    c.pause()
    c.set_breakpoint(addr)
    c.resume()
    hit_ok = wait_stop(c, timeout)
    if not hit_ok:
        c.pause()
        r = c.get_registers()
        if r['pc'] != addr:
            print(f'not hit (pc={r["pc"]:08X})'); c.remove_breakpoint(addr); c.resume(); c.disconnect(); return
        print('hit (stop packet missed)')
    r = c.get_registers()
    c.remove_breakpoint(addr)
    data = bytearray()
    for a in range(0x80000000, 0x80200000, 0x400):
        data += c.read_memory(a, 0x400)
    open(out, 'wb').write(data)
    open(out + '.spad', 'wb').write(c.read_memory(0x1F800000, 0x400))
    open(out + '.regs', 'w', encoding='utf-8', newline='\n').write('\n'.join(f'{k}={v:08X}' for k, v in r.items()))
    print(f'pc={r["pc"]:08X} ra={r["ra"]:08X}; dump {len(data)} B → {out}')
    c.resume(); c.disconnect()


if __name__ == '__main__' and sys.argv[1] == 'dumpat':
    dumpat(int(sys.argv[2], 16), sys.argv[3])


if __name__ == '__main__' and sys.argv[1] == 'dumpnow':
    c = conn(); c.pause()
    r = c.get_registers()
    data = bytearray()
    for a in range(0x80000000, 0x80200000, 0x400):
        data += c.read_memory(a, 0x400)
    open(sys.argv[2], 'wb').write(data)
    print(f'pc={r["pc"]:08X}; dump {len(data)} B')
    c.resume(); c.disconnect()


if __name__ == '__main__' and sys.argv[1] == 'stepto':
    # stepto <entry> <target> [how many times to reach the target] — sets a breakpoint at entry, then single-steps
    # until pc reaches target; prints a0–a3 and memory
    # stepto <вхід> <ціль> [скільки разів дійти до цілі] — ставить точку зупину на вході, далі виконує по одній
    # інструкції, доки pc не дійде до цілі; друкує a0–a3 і пам'ять
    entry, target = int(sys.argv[2], 16), int(sys.argv[3], 16)
    hits = int(sys.argv[4]) if len(sys.argv) > 4 else 2
    c = conn(); c.pause(); c.set_breakpoint(entry); c.resume()
    if not wait_stop(c, 20):
        c.pause()
    r = c.get_registers()
    c.remove_breakpoint(entry)
    print(f'entry: pc={r["pc"]:08X}')
    got = 0
    for k in range(20000):
        c.step()
        r = c.get_registers()
        if r['pc'] == target:
            print(f'#{got} pc={r["pc"]:08X} ' + ' '.join(f'{x}={r[x]:08X}' for x in ('a0', 'a1', 'a2', 'a3', 's0')))
            for reg, n in (('a0', 12), ('a2', 32)):
                a = r[reg]
                if 0x80000000 <= a < 0x80200000:
                    print(f'  [{reg}]'); print(hexdump(c.read_memory(a, n), a))
            got += 1
            if got >= hits:
                break
    c.resume(); c.disconnect()


if __name__ == '__main__' and sys.argv[1] == 'hitra':
    # hitra <address> <ra> [n] — counts only the hits whose return address is <ra>; prints a0–a2, memory and the
    # result
    # hitra <адреса> <ra> [n] — зважає лише на ті спрацювання, де адреса повернення дорівнює <ra>; друкує a0–a2,
    # пам'ять і результат
    addr, want, n = int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4]) if len(sys.argv) > 4 else 3
    c = conn(); c.pause(); c.set_breakpoint(addr)
    got = 0
    for k in range(3000):
        c.resume()
        if not wait_stop(c, 10):
            c.pause()
        r = c.get_registers()
        if r['pc'] != addr:
            continue
        if r['ra'] != want:
            continue
        print(f'#{got} ' + ' '.join(f'{x}={r[x]:08X}' for x in ('a0', 'a1', 'a2', 'ra')))
        for reg, m in (('a0', 12), ('a2', 18)):
            a = r[reg]
            if 0x80000000 <= a < 0x80200000:
                print(f'  [{reg}] ' + c.read_memory(a, m).hex())
        out = r['a1']
        c.remove_breakpoint(addr); c.set_breakpoint(want); c.resume()
        if not wait_stop(c, 5):
            c.pause()
        print('  result [a1] ' + c.read_memory(out, 12).hex())
        c.remove_breakpoint(want); c.set_breakpoint(addr)
        got += 1
        if got >= n:
            break
    c.remove_breakpoint(addr); c.resume(); c.disconnect()
