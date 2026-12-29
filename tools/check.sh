#!/usr/bin/env bash
# Every check of `make test`, split over a few parallel jobs, plus the full golden grid for every style.
# Usage: tools/check.sh [jobs]   (default 6)
set -euo pipefail
cd "$(dirname "$0")/.."
export J=${1:-6} OUT=build/check
rm -rf "$OUT"; mkdir -p "$OUT"
CC=${CC:-cc}; FLAGS="-O2 -g -std=c99 -Wall -Wextra -ffp-contract=off -Iinclude -Isrc"
SHARED=-shared; [ "$(uname -s)" = Darwin ] && SHARED=-dynamiclib
python3 tools/gen_header.py
$CC $FLAGS -fPIC $SHARED src/rithmgen.c -o build/rithmgen-host.so -lm
$CC $FLAGS -D_POSIX_C_SOURCE=200809L test/smoke.c -o build/smoke -ldl
$CC $FLAGS -fsanitize=address,undefined test/beat_repeat_test.c -o build/beat_repeat_test
STYLES=$(python3 -c "import json;print(*json.load(open('module.json'))['params_spec']['style']['values'])")
{
  echo "./build/beat_repeat_test"
  echo "python3 tools/gen_golden.py && ./build/smoke build/rithmgen-host.so"
  for s in $STYLES; do
    echo "python3 tools/gen_golden.py --full $OUT/$s.txt $s && ./build/smoke build/rithmgen-host.so $OUT/$s.txt"
    echo "RG_STYLES=$s python3 test/test_engine.py TestEngine.test_invariants TestEngine.test_ranges_and_sorting"
  done
  echo "python3 test/test_engine.py TestData"
  python3 - <<'PY'
import re
for t in re.findall(r"def (test_\w+)", open("test/test_engine.py").read().split("class TestEngine")[1]):
    if t not in ("test_invariants", "test_ranges_and_sorting"):
        print("python3 test/test_engine.py TestEngine." + t)
PY
} > "$OUT/jobs"
run() { if bash -c "$1" > "$OUT/log.$$" 2>&1; then echo "ok   $1"; else echo "FAIL $1"; tail -25 "$OUT/log.$$"; exit 1; fi; }
export -f run
tr '\n' '\0' < "$OUT/jobs" | nice xargs -0 -n1 -P "$J" bash -c 'run "$0"' > "$OUT/result" || true
grep -v '^ok' "$OUT/result" || true
n=$(wc -l < "$OUT/jobs" | tr -d ' '); ok=$(grep -c '^ok' "$OUT/result" || true)
echo "$ok/$n jobs ok"
rm -f "$OUT"/*.txt
[ "$ok" = "$n" ]
