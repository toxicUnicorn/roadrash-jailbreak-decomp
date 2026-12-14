#!/usr/bin/env python3
"""Builds a disc image with replaced game files (e.g. the NON_MATCHING build) for an emulator.

Usage: patch_iso.py <original.bin> <output.bin> <file_on_disc>=<local file> ...
  python3 -I tools/patch_iso.py "Road Rash - Jailbreak (USA)/Road Rash - Jailbreak (USA).bin" build_nm/rrj_nm.bin \\
      SLUS_010.53=build_nm/SLUS_010.53 RASHCDF.BIN=build_nm/RASHCDF.BIN ...

A file is written in place of the old one (the same sectors), so the new one must fit in the old one's sector count.
The directory record gets the new size, and every changed sector (MODE2 Form1) gets new EDC and ECC.
A .cue is written alongside. The original image is not modified.

Робить образ диска з підміненими файлами гри (наприклад, NON_MATCHING-збірка) для емулятора.

Використання: patch_iso.py <оригінал.bin> <вихід.bin> <файл_на_диску>=<локальний файл> ...
  python3 -I tools/patch_iso.py "Road Rash - Jailbreak (USA)/Road Rash - Jailbreak (USA).bin" build_nm/rrj_nm.bin \\
      SLUS_010.53=build_nm/SLUS_010.53 RASHCDF.BIN=build_nm/RASHCDF.BIN ...

Файл пишеться на місце старого (у ті самі сектори), тож новий має вміститися в кількість секторів старого.
У записі каталогу оновлюється розмір, у кожному зміненому секторі (MODE2 Form1) — EDC і ECC.
Поруч пишеться .cue. Оригінальний образ не змінюється.
"""
import shutil
import struct
import sys
from pathlib import Path

SECTOR = 2352
DATA = 24          # MODE2 Form1: 12 sync + 4 header + 8 subheader
USER = 2048

# --- EDC/ECC (CD-ROM, as in the ECM tools) ---
# --- EDC/ECC (CD-ROM, як у ECM-інструментах) ---
EDC_TABLE = []
for i in range(256):
    e = i
    for _ in range(8):
        e = (e >> 1) ^ (0xD8018001 if e & 1 else 0)
    EDC_TABLE.append(e)
ECC_F = [0] * 256
ECC_B = [0] * 256
for i in range(256):
    j = (i << 1) ^ (0x11D if i & 0x80 else 0)
    ECC_F[i] = j & 0xFF
    ECC_B[i ^ j & 0xFF] = i


def edc(data):
    e = 0
    for b in data:
        e = (e >> 8) ^ EDC_TABLE[(e ^ b) & 0xFF]
    return e


def ecc_compute(sec, major_count, minor_count, major_mult, minor_inc, out_off):
    # sec is a sector (2352 bytes); the ECC covers it from byte 12 on, and for MODE2 the header (bytes 12..15) is
    # taken as zero in the computation
    # sec — сектор (2352 байти); ECC охоплює його від байта 12, а заголовок MODE2 (байти 12..15) під час
    # обчислення вважаємо нульовим
    size = major_count * minor_count
    for major in range(major_count):
        index = (major >> 1) * major_mult + (major & 1)
        a = b = 0
        for _ in range(minor_count):
            t = sec[12 + index]
            index += minor_inc
            if index >= size:
                index -= size
            a ^= t
            b ^= t
            a = ECC_F[a]
        a = ECC_B[ECC_F[a] ^ b]
        sec[out_off + major] = a
        sec[out_off + major + major_count] = a ^ b


def fix_sector(sec):
    """Recomputes EDC and ECC of a MODE2 Form1 sector (bytearray 2352).

    Перераховує EDC і ECC сектора MODE2 Form1 (bytearray 2352)."""
    struct.pack_into('<I', sec, 2072, edc(sec[16:2072]))
    hdr = bytes(sec[12:16])
    sec[12:16] = b'\0\0\0\0'
    ecc_compute(sec, 86, 24, 2, 86, 2076)   # P
    ecc_compute(sec, 52, 43, 86, 88, 2248)  # Q
    sec[12:16] = hdr


def read_user(f, lba):
    f.seek(lba * SECTOR + DATA)
    return f.read(USER)


def find_records(f):
    """File name → (directory record lba, record offset in the sector, data lba, size).

    Ім'я файлу → (lba запису каталогу, зміщення запису в секторі, lba даних, розмір)."""
    pvd = read_user(f, 16)
    assert pvd[1:6] == b'CD001', 'not ISO9660'
    root = pvd[156:156 + 34]
    res = {}

    def walk(lba, size, path):
        for k in range((size + USER - 1) // USER):
            data = read_user(f, lba + k)
            pos = 0
            while pos < USER:
                ln = data[pos]
                if ln == 0:
                    break
                rec = data[pos:pos + ln]
                ext = struct.unpack_from('<I', rec, 2)[0]
                sz = struct.unpack_from('<I', rec, 10)[0]
                nl = rec[32]
                name = rec[33:33 + nl]
                if name not in (b'\0', b'\1'):
                    n = name.decode('ascii').split(';')[0]
                    full = f'{path}/{n}' if path else n
                    if rec[25] & 2:
                        walk(ext, sz, full)
                    else:
                        res[full] = (lba + k, pos, ext, sz)
                pos += ln

    walk(struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0], '')
    return res


def main():
    src, dst = sys.argv[1], sys.argv[2]
    subs = [a.split('=', 1) for a in sys.argv[3:]]
    shutil.copyfile(src, dst)
    with open(dst, 'r+b') as f:
        recs = find_records(f)
        for name, local in subs:
            data = Path(local).read_bytes()
            dir_lba, off, lba, old = recs[name]
            nsec_old = (old + USER - 1) // USER
            nsec_new = (len(data) + USER - 1) // USER
            if nsec_new > nsec_old:
                sys.exit(f'{name}: the new file ({len(data)} B) does not fit in the {nsec_old} sectors of the old one')
            padded = data + b'\0' * (nsec_old * USER - len(data))
            for k in range(nsec_old):
                f.seek((lba + k) * SECTOR)
                sec = bytearray(f.read(SECTOR))
                sec[DATA:DATA + USER] = padded[k * USER:(k + 1) * USER]
                fix_sector(sec)
                f.seek((lba + k) * SECTOR)
                f.write(sec)
            # size in the directory record (LE and BE) — only if it changed
            # розмір у записі каталогу (LE і BE) — лише якщо змінився
            if len(data) != old:
                f.seek(dir_lba * SECTOR)
                sec = bytearray(f.read(SECTOR))
                p = DATA + off
                struct.pack_into('<I', sec, p + 10, len(data))
                struct.pack_into('>I', sec, p + 14, len(data))
                fix_sector(sec)
                f.seek(dir_lba * SECTOR)
                f.write(sec)
            print(f'{name:14} lba={lba:6} {old:7} → {len(data):7} B')
    cue = Path(dst).with_suffix('.cue')
    cue.write_text(f'FILE "{Path(dst).name}" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n',
                   encoding='utf-8', newline='\n')
    print(f'image: {dst}\ncue:   {cue}')


if __name__ == '__main__':
    main()
