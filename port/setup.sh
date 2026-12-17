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

# devkitPro (Switch): the layers of the pinned devkitpro/devkita64 image, checked by their sha256 digests; only
# /opt/devkitpro is unpacked, into ~/rrdec-tools/devkitpro
# devkitPro (Switch): шари зафіксованого образу devkitpro/devkita64, перевірені за дайджестами sha256; з них
# розпаковуємо лише /opt/devkitpro, у ~/rrdec-tools/devkitpro
if [ ! -d "$DEVKITPRO/libnx" ]; then
  token=$(curl -fsS "https://auth.docker.io/token?service=registry.docker.io&scope=repository:$DKP_IMAGE:pull" |
          python3 -c "import sys, json; print(json.load(sys.stdin)['token'])")
  mkdir -p "$DL/dkp"
  rm -rf "$DEVKITPRO.tmp"
  mkdir -p "$DEVKITPRO.tmp"
  for d in $DKP_LAYERS; do
    f="$DL/dkp/$d.tgz"
    if [ ! -f "$f" ] || ! echo "$d  $f" | sha256sum -c --quiet; then
      curl -fsSL -H "Authorization: Bearer $token" -o "$f.part" "https://registry-1.docker.io/v2/$DKP_IMAGE/blobs/sha256:$d"
      echo "$d  $f.part" | sha256sum -c --quiet
      mv "$f.part" "$f"
    fi
    tar xzf "$f" -C "$DEVKITPRO.tmp" --wildcards 'opt/devkitpro/*' 2>/dev/null || true
  done
  mv "$DEVKITPRO.tmp/opt/devkitpro" "$DEVKITPRO"
  rm -rf "$DEVKITPRO.tmp"
fi
# The image's text files (pkg-config, libtool, CMake, scripts) name /opt/devkitpro; point them at our folder
# Текстові файли образу (pkg-config, libtool, CMake, скрипти) згадують /opt/devkitpro; спрямовуємо їх на нашу теку
if grep -rqI --include=*.pc /opt/devkitpro "$DEVKITPRO/portlibs/switch/lib/pkgconfig"; then
  grep -rlI /opt/devkitpro "$DEVKITPRO/portlibs" "$DEVKITPRO/cmake" "$DEVKITPRO/libnx" "$DEVKITPRO/devkitA64/bin" 2>/dev/null |
    xargs -r sed -i "s|/opt/devkitpro|$DEVKITPRO|g"
fi
