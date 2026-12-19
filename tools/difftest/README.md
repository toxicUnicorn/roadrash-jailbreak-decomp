# Differential test of NON_MATCHING drafts (Unicorn)

No drafts are left: all game functions match since 2026-12-19. The test is kept for history.

Checks whether a function's C draft does the same as the original code, on a real memory state taken from the game.

1. Dump the original at the function entry (DuckStation with GDB, the game at the right place):
   `python tools/emu/gdbtool.py dumpat <function address in the original> <out.bin>` → out.bin (2 MB RAM), .regs, .spad.
2. NM version of the file at 0x80200000 (WSL): `bash tools/difftest/build_nm.sh src/ovl_g/ovl_g.c g`
   (undefined symbols resolve to the original's addresses; the files have no data of their own, so the draft works on
   the dump's data).
3. Run: `python tools/difftest/run.py <out.bin> <function> g` — runs the original and the draft in Unicorn from the
   same state (calls to other functions from the draft go into the original code), compares v0 and the written bytes
   (except the local stack).

Limits: Unicorn does not execute GTE (COP2), so functions with GTE commands are not checked yet; I/O ports are plain
memory (GPU/SPU waits can loop, there is an instruction limit --limit). Unicorn maps KSEG0 to physical addresses, so
everything is mapped at physical addresses.

---

# Диференційний тест NON_MATCHING-чернеток (Unicorn)

Чернеток більше немає: від 2026-12-19 збігаються всі функції гри. Тест збережено для історії.

Перевіряє, чи C-чернетка функції робить те саме, що оригінальний код, на реальному стані пам'яті з гри.

1. Дамп оригіналу на вході функції (DuckStation з GDB, гра в потрібному місці):
   `python tools/emu/gdbtool.py dumpat <адреса функції в оригіналі> <out.bin>` → out.bin (2 МБ RAM), .regs, .spad.
2. NM-версія файлу за 0x80200000 (WSL): `bash tools/difftest/build_nm.sh src/ovl_g/ovl_g.c g`
   (невизначені символи — за адресами оригіналу; власних даних у файлах немає, тож чернетка працює з даними дампу).
3. Прогін: `python tools/difftest/run.py <out.bin> <функція> g` — виконує в Unicorn оригінал і чернетку з того самого
   стану (виклики інших функцій із чернетки йдуть в оригінальний код), порівнює v0 і записані байти (крім локального стеку).

Обмеження: Unicorn не виконує GTE (COP2) — функції з GTE-командами поки не перевіряються; порти вводу-виводу —
звичайна пам'ять (очікування GPU/SPU може зациклитись, є ліміт інструкцій --limit). Unicorn перекладає KSEG0 у фізичні
адреси, тому все відображається за фізичними адресами.
