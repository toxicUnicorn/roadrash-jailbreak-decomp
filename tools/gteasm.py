# gteasm.py <asm file> <output folder> — writes a copy of a function's asm in which the GTE instructions
# (ctc2/mtc2/mfc2/op…) are replaced by .word, so that permuter can assemble the target with a regular assembler
# gteasm.py <asm-файл> <тека-виводу> — записує копію asm функції, у якій GTE-інструкції (ctc2/mtc2/mfc2/op…)
# замінено на .word, щоб permuter міг зібрати ціль звичайним асемблером
import os
import re
import sys

src, out_dir = sys.argv[1], sys.argv[2]
os.makedirs(out_dir, exist_ok=True)
pat = re.compile(r'^(\s*/\*\s*[0-9A-F]+\s+[0-9A-F]+\s+([0-9A-F]{8})\s*\*/\s*)(ctc2|mtc2|mfc2|cfc2|lwc2|swc2|op|mvmva|rtps|rtpt|nclip|avsz3|avsz4|sqr|gpf|gpl|dpcs|dpct|intpl|ncs|nct|ncds|ncdt|nccs|ncct|cdp|cc|dcpl)\b.*$')
lines = []
for line in open(src, encoding='utf-8'):
    m = pat.match(line.rstrip('\n'))
    if m:
        h = m.group(2)
        line = m.group(1) + '.word 0x' + h[6:8] + h[4:6] + h[2:4] + h[0:2] + '\n'
    lines.append(line)
out = os.path.join(out_dir, os.path.basename(src))
with open(out, 'w', encoding='utf-8', newline='\n') as f:
    f.write(''.join(lines))
print(out)
