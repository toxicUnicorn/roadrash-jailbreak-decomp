#!/usr/bin/env python3
"""Extracts files from a PS1 image (MODE2/2352) via ISO9660.

Витягує файли з образу PS1 (MODE2/2352) через ISO9660."""
import os
import struct
import sys

SECTOR = 2352
DATA_OFF = 24  # MODE2 Form1: 12 sync + 4 header + 8 subheader


def read_sector(f, lba, form2=False):
    f.seek(lba * SECTOR)
    raw = f.read(SECTOR)
    if form2:
        return raw[DATA_OFF:DATA_OFF + 2324]
    return raw[DATA_OFF:DATA_OFF + 2048]


def read_extent(f, lba, size):
    out = bytearray()
    n = (size + 2047) // 2048
    for i in range(n):
        out += read_sector(f, lba + i)
    return bytes(out[:size])


def parse_dir(f, lba, size, path, entries):
    data = read_extent(f, lba, size)
    pos = 0
    while pos < len(data):
        ln = data[pos]
        if ln == 0:
            pos = (pos // 2048 + 1) * 2048
            continue
        rec = data[pos:pos + ln]
        ext_lba = struct.unpack_from('<I', rec, 2)[0]
        ext_size = struct.unpack_from('<I', rec, 10)[0]
        flags = rec[25]
        name_len = rec[32]
        name = rec[33:33 + name_len]
        pos += ln
        if name in (b'\x00', b'\x01'):
            continue
        name = name.decode('ascii').split(';')[0]
        full = f'{path}/{name}' if path else name
        # XA attributes: Form2 (audio/video streaming) cannot be read as 2048-byte sectors
        # Атрибути XA: Form2 (потокове аудіо/відео) не можна читати як 2048-байтні сектори
        xa = rec[33 + name_len + (1 - name_len % 2):]
        xa_attr = struct.unpack_from('>H', xa, 4)[0] if len(xa) >= 14 and xa[6:8] == b'XA' else 0
        if flags & 2:
            entries.append((full, ext_lba, ext_size, 'dir', xa_attr))
            parse_dir(f, ext_lba, ext_size, full, entries)
        else:
            entries.append((full, ext_lba, ext_size, 'file', xa_attr))


def main():
    img, outdir = sys.argv[1], sys.argv[2]
    with open(img, 'rb') as f:
        pvd = read_sector(f, 16)
        assert pvd[1:6] == b'CD001', 'not ISO9660'
        root = pvd[156:156 + 34]
        root_lba = struct.unpack_from('<I', root, 2)[0]
        root_size = struct.unpack_from('<I', root, 10)[0]
        entries = []
        parse_dir(f, root_lba, root_size, '', entries)
        for full, lba, size, kind, xa_attr in entries:
            dst = os.path.join(outdir, full)
            if kind == 'dir':
                os.makedirs(dst, exist_ok=True)
                print(f'DIR  {full}')
                continue
            os.makedirs(os.path.dirname(dst) or outdir, exist_ok=True)
            # 0x1000 = Form2, 0x2000/0x4000 = interleaved/CDDA
            if xa_attr & 0x3000:
                # Copy the raw 2352-byte sectors so that the Form2 data are not lost
                # Копіюємо сирі сектори по 2352 байти, щоб не втратити дані Form2
                n = (size + 2047) // 2048
                f.seek(lba * SECTOR)
                with open(dst + '.raw2352', 'wb') as o:
                    o.write(f.read(n * SECTOR))
                print(f'XA   {full:40} lba={lba:7} size={size:10} attr={xa_attr:04x}')
            else:
                with open(dst, 'wb') as o:
                    o.write(read_extent(f, lba, size))
                print(f'FILE {full:40} lba={lba:7} size={size:10}')


if __name__ == '__main__':
    main()
