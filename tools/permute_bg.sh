#!/usr/bin/env bash
# decomp-permuter in two steps:
#   permute_bg.sh import <function> [c-file] [asm-folder]  — do this while the function's C body is in the src file
#   permute_bg.sh run <function> [seconds]                 — the search; its results go to
#                                                            nonmatchings/<function>/output-* in the permuter folder
# decomp-permuter у два кроки:
#   permute_bg.sh import <функція> [c-файл] [asm-тека]  — запускати, поки C-тіло функції є в src-файлі
#   permute_bg.sh run <функція> [секунд]                 — пошук; результати потрапляють у
#                                                          nonmatchings/<функція>/output-* у теці permuter
set -uo pipefail
cmd=$1; func=$2
root=$(cd "$(dirname "$0")/.." && pwd)
perm="$HOME/rrdec-tools/decomp-permuter"
export PATH="$HOME/rrdec-tools/bin:$PATH"
cd "$perm"
case "$cmd" in
    import)
        asmdir=${4:-$(cd "$root" && dirname "$(ls asm/nonmatchings/*/"$func".s | head -1)")}; cfile=${3:-src/$(basename "$asmdir").c}
        rm -rf "nonmatchings/$func"
        # GTE instructions in the target asm are turned into .word (gteasm.py), and the gte_* macros in the C code
        # are left unexpanded (--preserve-macros): pycparser cannot parse the inline asm they expand to
        # GTE-інструкції в asm цілі перетворюємо на .word (gteasm.py), а макроси gte_* у C-коді лишаємо
        # нерозгорнутими (--preserve-macros): pycparser не може розібрати inline asm, у який вони розгортаються
        tasm=$(python3 "$root/tools/gteasm.py" "$root/$asmdir/$func.s" "$root/build/gteasm")
        "$HOME/rrdec-tools/venv/bin/python" import.py "$root/$cfile" "$tasm" --preserve-macros='gte_.*' >/dev/null && echo "imported $func"
        ;;
    run)
        secs=${3:-1200}
        timeout "$secs" "$HOME/rrdec-tools/venv/bin/python" permuter.py "nonmatchings/$func" -j 12 --best-only --quiet \
            > "nonmatchings/$func/run.log" 2>&1
        echo "permuter $func done"
        grep -o "new best score! ([0-9]*" "nonmatchings/$func/run.log" | tail -1
        ;;
esac
