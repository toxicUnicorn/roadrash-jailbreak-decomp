#!/usr/bin/env bash
# Shows the assembly that cc1 generates for a src file (before maspsx), without debug directives.
# $1 — file, $2 — function, $3 — cc1 (optional); extra flags — in the EXTRA variable.
# The flags come from the Makefile (make print-…); overlay files get -G0, as in the Makefile. Run from the repository root.
# Показує асемблер, який генерує cc1 для src-файлу (до maspsx), без налагоджувальних директив.
# $1 — файл, $2 — функція, $3 — cc1 (необов'язково); додаткові прапорці — у змінній EXTRA.
# Прапорці беруться з Makefile (make print-…); файли оверлеїв отримують -G0, як у Makefile. Запуск з кореня репозиторію.
ROOT=$(cd "$(dirname "$0")/.." && pwd)
mkvar() { make -s --no-print-directory -C "$ROOT" "print-$1"; }
CPP_FLAGS=$(mkvar CPP_FLAGS)
CC_FLAGS=$(mkvar CC_FLAGS)
# the same rule as OVL_OBJS in the Makefile
# те саме правило, що й OVL_OBJS у Makefile
case $1 in *src/ovl_*/ovl_*.c) CC_FLAGS=${CC_FLAGS//-G8/-G0};; esac
CC1=${3:-$(mkvar CC1)}
cpp $CPP_FLAGS "$1" 2>/dev/null \
  | "$CC1" $CC_FLAGS $EXTRA 2>/dev/null \
  | awk -v f="$2" '$0 ~ "^"f":" {p=1} p {print} p && $1 == ".end" {exit}' \
  | grep -v -E '^\s*$|^\s*\.(loc|def|begin|bend|endef)|^LM[0-9]+:|^\$L[be][0-9]+:'
