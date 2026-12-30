#!/bin/sh
# Build DarkKeys.exe with MinGW-w64 (Linux or an MSYS2 MINGW64 shell, where windres has no prefix)
set -e
cd "$(dirname "$0")"
mkdir -p ../dist
WINDRES=$(command -v x86_64-w64-mingw32-windres || command -v windres)
"$WINDRES" res.rc -O coff -o res.o
x86_64-w64-mingw32-gcc -O2 -s $CFLAGS -municode -mwindows darkkeys.c res.o -o ../dist/DarkKeys.exe -lwinhttp -lcomctl32 -lshell32
rm -f res.o
echo "Built dist/DarkKeys.exe"
