#!/usr/bin/env bash
# The original's logic trace of one scripted game, from a fresh start:
#
#   tools/ref_trace.sh SCRIPT OUT.txt SECONDS [ENTITIES.txt]
#
# SCRIPT is an s4ref script (tests/autotest/ref-trace-*.txt, waits in seconds;
# from the main menu with the GOG products, 800x600). The trace runs SECONDS
# from before the game starts; ENTITIES.txt gets the entity table at the end.
# The reference is stopped afterwards. Compare with tools/compare_trace.py.
set -euo pipefail

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
REF="$ROOT/tools/s4ref.sh"
[[ $# -ge 3 ]] || { sed -n 2,9p "$0" | sed 's/^# \{0,1\}//'; exit 1; }
script=$1 out=$2 seconds=$3 entities=${4:-}

"$REF" stop >/dev/null 2>&1 || true
sleep 2
# Not through a pipe: the game keeps start's output open.
S4REF_RES=800x600 "$REF" start >/dev/null 2>&1 </dev/null
sleep 25
for _ in 1 2 3; do
    "$REF" key Escape
    sleep 3
done
"$REF" trace "$out" "$seconds" >/dev/null 2>&1 </dev/null &
trace=$!
sleep 4
"$REF" run "$script" >/dev/null
wait "$trace" || true
if [[ -n "$entities" ]]; then
    "$REF" entities "$entities" >/dev/null 2>&1 </dev/null || true
fi
"$REF" stop >/dev/null 2>&1 || true
