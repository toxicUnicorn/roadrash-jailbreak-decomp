# regdump.sh src/<tu>.c <function> [variant.c] — GCC 2.8.1 register allocation dumps for one function.
# If a variant is given, temporarily substitutes it for INCLUDE_ASM (via subst.py next to the script
# or from $SUBST); the src file is restored even if the script is interrupted. Result in a new temporary
# directory (its path is printed): <function>.lreg (local-alloc: «Register N in R» and pseudo-registers merged
# via REG_DEAD), <function>.greg (conflicts, «Register dispositions»), <function>.sched (first scheduling pass).
# Pseudo-registers marked /v are variables from the source; values that local-alloc merged share one register.
# The cpp and cc1 flags come from the Makefile (make print-…); overlay files get -G0.
# regdump.sh src/<tu>.c <функція> [варіант.c] — дампи розподілу регістрів GCC 2.8.1 для однієї функції.
# Якщо дано варіант, тимчасово підставляє його замість INCLUDE_ASM (через subst.py поруч зі скриптом
# або з $SUBST); файл src відновлюється, навіть якщо скрипт перервано. Результат — у новому тимчасовому
# каталозі (його шлях друкується): <функція>.lreg (local-alloc: «Register N in R» і псевдорегістри, злиті через
# REG_DEAD), <функція>.greg (конфлікти, «Register dispositions»), <функція>.sched (перший прохід планування).
# Псевдорегістри з позначкою /v — це змінні з вихідного коду; значення, які local-alloc злив, мають спільний
# регістр.
# Прапорці cpp і cc1 беруться з Makefile (make print-…); файли оверлеїв отримують -G0.
SUBST=${SUBST:-$(cd "$(dirname "$0")" && pwd)/subst.py}
cd "$(dirname "$0")/.."
src=$1; fn=$2; v=$3
mkvar() { make -s --no-print-directory "print-$1"; }
G=-G8; case $src in src/ovl_*) G=-G0;; esac
CPP_FLAGS=$(mkvar CPP_FLAGS)
CC1=$(mkvar CC1)
out=$(mktemp -d /tmp/rd.XXXXXX)
if [ -n "$v" ]; then
  save=$(mktemp /tmp/rd_save.XXXXXX)
  cp "$src" "$save"
  src_abs=$(pwd)/$src
  restore() { [ -f "$save" ] && cp "$save" "$src_abs"; rm -f "$save"; }
  trap restore EXIT INT TERM HUP
  python3 "$SUBST" "$src" "$fn" "$v" || exit 1
fi
cpp $CPP_FLAGS "$src" 2>/dev/null > "$out/tu.i"
[ -n "$v" ] && restore
cd "$out" && "$CC1" -O2 $G -quiet -mcpu=3000 -fgnu-linker -mgas -dl -dg -dS \
  -dumpbase tu tu.i -o tu.s 2>/dev/null
for ext in lreg greg sched; do
  awk -v f=";; Function $fn" '$0==f{p=1;print;next} /^;; Function /{p=0} p' tu.$ext > "$fn.$ext"
  echo "$out/$fn.$ext: $(wc -l < "$fn.$ext") lines"
done
