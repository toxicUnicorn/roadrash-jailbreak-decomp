# subst.py src.c func variant.c — substitutes the variant's text for the function's INCLUDE_ASM or for the
# already written function (together with the comment above it)
# subst.py src.c func variant.c — підставляє текст варіанта замість INCLUDE_ASM функції або замість уже
# написаної функції (разом із коментарем над нею)
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from parts import c_func_span, read_text, write_text  # noqa: E402

p, fn, v = sys.argv[1:]
s = read_text(p)
m = re.search(r'INCLUDE_ASM\("[^"]*", ' + fn + r'\);\n', s)
if m:
    span = m.span()
else:
    span = c_func_span(s, fn, comments=True)
    if span:
        # together with the newline after «}»
        # разом із символом нового рядка після «}»
        span = (span[0], span[1] + 1)
if not span:
    sys.exit('subst.py: not found: ' + fn)
s = s[:span[0]] + read_text(v) + s[span[1]:]
write_text(p, s)
