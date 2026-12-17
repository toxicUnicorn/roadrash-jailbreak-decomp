#!/bin/bash
# a2l.sh <addr>... — resolves rrj.exe addresses to function names and source lines (WSL; RRJ_BUILD=build-win64
# for the x64 build)
# a2l.sh <адреса>... — перетворює адреси з rrj.exe на назви функцій і рядки вихідного коду (WSL)
. "$(dirname "$0")/../versions.env"
"$LLVM_MINGW/bin/llvm-addr2line" -f -C -e "$(dirname "$0")/../${RRJ_BUILD:-build-win32}/rrj.exe" "$@"
