#!/usr/bin/env bash
# Cross-compile RithmGen for the Move. Install by hand:
#   scp -r build/stage/rithmgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v aarch64-linux-gnu-gcc >/dev/null; then echo "aarch64-linux-gnu-gcc not found; install a cross toolchain"; exit 0; fi
rm -rf build/stage; mkdir -p build/stage/rithmgen
aarch64-linux-gnu-gcc -O3 -g -std=gnu99 -shared -fPIC -Wall -Wextra -ffp-contract=off -Iinclude -Isrc src/rithmgen.c -o build/stage/rithmgen/dsp.so -lm
cp module.json build/stage/rithmgen/
COPYFILE_DISABLE=1 tar -czf build/rithmgen-module.tar.gz -C build/stage rithmgen
file build/stage/rithmgen/dsp.so; tar -tzf build/rithmgen-module.tar.gz
