#!/bin/sh
# Table-graph/capacity checks, exact extraction and recorded-register fidelity.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
OUT="$HERE/build"
sh "$HERE/build.sh" "$OUT"
"$OUT/relocharness" "$ROOT/examples/consultant.sng" "$OUT/exact.sid"
${PY:-python3} "$HERE/instrument-fixture.py" "$OUT/captured.sid"
"$OUT/instruments" "$OUT/exact.sid" "$OUT/captured.sid" "$OUT/captured-ntsc.sid" "$OUT/invalid.sid"
