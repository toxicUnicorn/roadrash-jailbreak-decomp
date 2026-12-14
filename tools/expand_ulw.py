#!/usr/bin/env python3
"""Filter between cc1 and maspsx.

1. Expands ulw unaligned-load macros into instruction pairs. For fields with
   __attribute__((packed)) GCC emits `ulw $2,10($18)`. The real ASPSX expands it itself
   and puts a nop in the load delay slot, but maspsx passes the macro to GNU as, which does
   not fill the slot. maspsx already treats the expanded lwl/lwr as ordinary loads.
2. With `--jtbl-align4`, aligns switch jump tables to 4 instead of 8 (`.align 3` → `.align 2`).
   Game code aligns them to 8, like our cc1 (there is a gap before jtbl_80010DA8 in sae), but the
   hw_psxfile library (file.c) was built differently: there jtbl_80010A14 sits at offset 0x1F4 from the TU start.

Фільтр між cc1 і maspsx.

1. Розгортає макроси невирівняного читання ulw у пари інструкцій. GCC для полів
   з __attribute__((packed)) видає `ulw $2,10($18)`. Справжній ASPSX розгортає його сам
   і ставить nop у слот затримки завантаження, а maspsx передає макрос у GNU as, який слоту
   не заповнює. Розгорнуті lwl/lwr maspsx уже обробляє як звичайні завантаження.
2. З `--jtbl-align4` вирівнює таблиці переходів switch на 4 замість 8 (`.align 3` → `.align 2`).
   Код гри вирівнює їх на 8, як наш cc1 (перед jtbl_80010DA8 у sae є пропуск), а бібліотеку
   hw_psxfile (file.c) зібрано інакше: там jtbl_80010A14 лежить на зміщенні 0x1F4 від початку TU.
"""
import re
import sys

ULW = re.compile(r'^(\s*)ulw\s+(\$\w+),\s*(-?\d+)\((\$\w+)\)\s*$')
JTBL_ALIGN = re.compile(r'(\t\.rdata\n\t\.align\t)3(\n\$L\d+:\n\t\.word\t\$L)')

out = []
for line in sys.stdin:
    m = ULW.match(line.rstrip('\n'))
    if m:
        ind, rd, off, base = m.group(1), m.group(2), int(m.group(3)), m.group(4)
        out.append(f'{ind}lwl\t{rd},{off + 3}({base})\n{ind}lwr\t{rd},{off}({base})\n')
    else:
        out.append(line)
text = ''.join(out)
if '--jtbl-align4' in sys.argv[1:]:
    text = JTBL_ALIGN.sub(r'\g<1>2\g<2>', text)
sys.stdout.write(text)
