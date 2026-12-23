#!/usr/bin/env bash
# Cross-compile RithmGen for the Move. Install by hand:
#   scp -r build/stage/rithmgen ableton@move.local:/data/UserData/schwung/modules/midi_fx/
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v aarch64-linux-gnu-gcc >/dev/null; then echo "aarch64-linux-gnu-gcc not found; install a cross toolchain"; exit 0; fi
rm -rf build/stage; mkdir -p build/stage/rithmgen
aarch64-linux-gnu-gcc -O3 -g -std=gnu99 -shared -fPIC -Wall -Wextra -ffp-contract=off -ffile-prefix-map="$PWD"=. -Iinclude -Isrc src/rithmgen.c -o build/stage/rithmgen/dsp.so -lm
cp module.json LICENSE build/stage/rithmgen/
cp include/host/LICENSE build/stage/rithmgen/LICENSE-schwung
if grep -aqE "/Users/|/home/" build/stage/rithmgen/dsp.so; then echo "local paths inside dsp.so"; exit 1; fi
COPYFILE_DISABLE=1 tar -czf build/rithmgen-module.tar.gz -C build/stage rithmgen
file build/stage/rithmgen/dsp.so; tar -tzf build/rithmgen-module.tar.gz
