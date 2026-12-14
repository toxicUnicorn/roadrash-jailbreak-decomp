#!/bin/bash
# nm_link_check.sh — does a full build with -DNON_MATCHING (all drafts instead of INCLUDE_ASM) to find the
# compile errors in the drafts and the undefined symbols. FAILED in the checksum lines is expected (the drafts
# do not match). The last line is the summary «NON_MATCHING: compile errors N, undefined symbols M».
# After the check the regular version is rebuilt. Run in WSL from the repository root:
# bash tools/nm_link_check.sh
# nm_link_check.sh — робить повну збірку з -DNON_MATCHING (усі чернетки замість INCLUDE_ASM), щоб знайти
# помилки компіляції в чернетках і невизначені символи. FAILED у рядках контрольних сум — це нормально
# (чернетки не збігаються). Останній рядок — підсумок «NON_MATCHING: compile errors N, undefined symbols M»
# (помилки компіляції та невизначені символи).
# Після перевірки перезбирає звичайну версію. Запуск у WSL з кореня репозиторію:
# bash tools/nm_link_check.sh
cd "$(dirname "$0")/.."
F=$(make -s --no-print-directory print-CPP_FLAGS)
LOG=$(mktemp /tmp/nmlink.XXXXXX)
trap 'rm -f "$LOG"' EXIT
touch src/*.c src/ovl_*/*.c
make -k CPP_FLAGS="$F -DNON_MATCHING" > "$LOG" 2>&1
grep -o "undefined reference to \`[A-Za-z0-9_]*'" "$LOG" | sort | uniq -c | sort -rn
grep -E "^src/[^:]+:[0-9]+: " "$LOG" | grep -v "warning\|note:"
ce=$(grep -E "^src/[^:]+:[0-9]+: " "$LOG" | grep -vc "warning\|note:")
ur=$(grep -c "undefined reference" "$LOG")
touch src/*.c src/ovl_*/*.c
make 2>&1 | grep -E "BIN: |53: "
echo "NON_MATCHING: compile errors $ce, undefined symbols $ur"
