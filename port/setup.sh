#!/bin/bash
# Prepares port/third_party: PsyCross (a pinned commit + patches/psycross.patch) and SDL2 for mingw, and the
# llvm-mingw toolchain in ~/rrdec-tools. Versions and checksums: port/versions.env.
# Готує port/third_party: PsyCross (зафіксований коміт + patches/psycross.patch) і SDL2 для mingw, а також
# набір інструментів llvm-mingw у ~/rrdec-tools. Версії й контрольні суми: port/versions.env.
set -e
cd "$(dirname "$0")"
. ./versions.env
DL=~/rrdec-tools/dl
mkdir -p third_party "$DL"

# PsyCross is cloned into a temporary folder that is renamed only after the patch has applied, so after a failed
# run the next one starts this step from scratch
# PsyCross клонуємо в тимчасову теку й перейменовуємо її лише після успішного накладання латки, тож після
# невдалого запуску наступний почне цей крок з початку
if [ ! -d third_party/PsyCross ]; then
  rm -rf third_party/PsyCross.tmp
  git clone https://github.com/OpenDriver2/PsyCross.git third_party/PsyCross.tmp
  (cd third_party/PsyCross.tmp && git checkout -q "$PSYCROSS_COMMIT" && git apply ../../patches/psycross.patch)
  mv third_party/PsyCross.tmp third_party/PsyCross
fi

# dl <url> <sha256>: downloads into a .part file, checks the checksum, then renames, so an interrupted or
# corrupted download is never reused
# dl <url> <sha256>: завантажує у файл .part, перевіряє контрольну суму й лише тоді перейменовує, тож перерваний
# чи пошкоджений файл ніколи не використаємо як готовий
dl() {
  local f="$DL/$(basename "$1")"
  if [ -f "$f" ] && echo "$2  $f" | sha256sum -c --quiet; then
    return
  fi
  curl -fsSL -o "$f.part" "$1"
  echo "$2  $f.part" | sha256sum -c --quiet
  mv "$f.part" "$f"
}
dl "$LLVM_MINGW_URL" "$LLVM_MINGW_SHA256"
dl "$SDL2_URL" "$SDL2_SHA256"
[ -d "$LLVM_MINGW" ] || tar xf "$DL/$(basename "$LLVM_MINGW_URL")" -C ~/rrdec-tools
[ -d "third_party/SDL2-$SDL2_VER" ] || tar xzf "$DL/$(basename "$SDL2_URL")" -C third_party
