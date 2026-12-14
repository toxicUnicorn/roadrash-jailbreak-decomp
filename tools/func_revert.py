"""Reverts function definitions in a file to the HEAD version: python tools/func_revert.py <file.c> <function>...

Повертає визначення функцій у файлі до версії з HEAD: python tools/func_revert.py <файл.c> <функція>..."""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from racer_conv import func_span  # noqa: E402

path = Path(sys.argv[1])
old = subprocess.run(['git', 'show', 'HEAD:' + path.as_posix()], capture_output=True, check=True).stdout.decode('utf-8')
text = path.read_text(encoding='utf-8')
for name in sys.argv[2:]:
    oa, ob = func_span(old, name)
    a, b = func_span(text, name)
    text = text[:a] + old[oa:ob] + text[b:]
    print('reverted', name)
path.write_text(text, encoding='utf-8', newline='\n')
