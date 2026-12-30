#!/bin/sh
# Kompilacja (Linux/WSL: apt install g++-mingw-w64-x86-64; Windows: MSYS2 lub w64devkit).
set -e
cd "$(dirname "$0")"
P=${CROSS-x86_64-w64-mingw32-}
[ -f src/voice.pak ] || { echo "Brak src/voice.pak - utworz go: python3 tools/make_voice.py model.onnx"; exit 1; }
mkdir -p build
${P}windres -c 65001 -I src src/app.rc -O coff -o build/app.res
${P}g++ -std=c++17 -O2 -s -Wall -Wextra -municode -mwindows -static -fno-exceptions -fno-rtti \
  -ffunction-sections -Wl,--gc-sections src/main.cpp build/app.res -o build/LMU-Overlay.exe -lgdi32 -lshell32 -lwinhttp -lwinmm -lole32 -lcrypt32 -lhid -lbcrypt -luuid -lgdiplus
echo "Gotowe: build/LMU-Overlay.exe"

# Mowa i sluch dla AI (opcjonalnie): SHERPA = folder z include/ i lib/ z paczki sherpa-onnx-core dla win_amd64 (PyPI),
# BZIP2 = zrodla bzip2 1.0.8.
if [ -n "$SHERPA" ]; then
  for f in blocksort huffman crctable randtable compress decompress bzlib; do ${P}gcc -O2 -w -c "$BZIP2/$f.c" -o build/bz_$f.o; done
  ${P}g++ -std=c++17 -O2 -s -static -I "$SHERPA/include" -I "$BZIP2" src/speaker.cpp build/bz_*.o "$SHERPA/lib/sherpa-onnx-c-api.dll" -o build/glos.exe
  rm -f build/bz_*.o
  echo "Gotowe: build/glos.exe"
fi
# Instalator (makensis z pakietu nsis); wymaga SHERPA.
if [ -n "$SHERPA" ] && command -v makensis >/dev/null; then
  V=$(sed -n 's/^#define LMU_VERSION "\(.*\)"/\1/p' src/version.h)
  makensis -V2 -DVERSION="$V" -DSHERPA="$SHERPA" installer/setup.nsi
  echo "Gotowe: build/LMU-Overlay-Setup.exe ($V)"
fi
