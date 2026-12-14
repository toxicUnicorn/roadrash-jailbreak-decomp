#!/bin/bash
# run.sh — runs port/build-win32/rrj.exe for 15 s (or $1 seconds), writes its log to port/build_scan/run.log and,
# after a crash, resolves the stack addresses to source lines
# run.sh — запускає port/build-win32/rrj.exe на 15 с (або на $1 секунд), пише його журнал у
# port/build_scan/run.log, а після збою перетворює адреси зі стека на рядки вихідного коду
# Run it in Git Bash on Windows; the addresses are resolved in WSL (the default distribution, or $WSL_DISTRO)
# Запускати в Git Bash у Windows; адреси перетворюємо у WSL (типовий дистрибутив або $WSL_DISTRO)
cd "$(dirname "$0")/.."
mkdir -p port/build_scan
timeout ${1:-15} port/build-win32/rrj.exe > port/build_scan/run.log 2>&1
echo "exit=$?"
tail -4 port/build_scan/run.log
A=$(grep -E "^(стек|stack):" port/build_scan/run.log | tail -1 | sed 's/^[^:]*: //')
[ -n "$A" ] && MSYS_NO_PATHCONV=1 wsl ${WSL_DISTRO:+-d "$WSL_DISTRO"} --cd "$(pwd -W)" -- bash port/tools/a2l.sh $(for a in $A; do echo 0x${a#0x}; done) | paste - - | grep -v "^??" | head -12
