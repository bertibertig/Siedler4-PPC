#!/usr/bin/env bash
set -uo pipefail

# The automatic regression suite on the 32-bit Linux host build: runs the
# cases of tests/regress.txt one after the other and checks each (the
# tutorial reaches its end, or the logic trace equals the original's).
#
#   tools/regress.sh [quick|full] [name...]   default: quick
#   tools/regress.sh --emu                    also a QEMU smoke test of the Mac build
#
# Output per case in .regress/<name>/ (run.log, S4TRACE.txt, compare.txt);
# a summary in .regress/summary.txt. Exit code 0 only when nothing failed.
# The host build is the fast check; acceptance stays on the PowerBook
# (mac-hw-test), docs/playtest.md "Automatic tests".

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT="$ROOT_DIR/.regress"
TIER=quick
EMU=0
NAMES=()
for argument in "$@"; do
    case "$argument" in
        quick|full) TIER=$argument ;;
        --emu) EMU=1 ;;
        *) NAMES+=("$argument") ;;
    esac
done

cd "$ROOT_DIR"
mkdir -p "$OUT"
printf 'building the host build\n'
tools/host_run.sh --build-only >"$OUT/build.log" 2>&1 || { tail -n 20 "$OUT/build.log"; exit 1; }

pass=0 fail=0 skip=0
summary="$OUT/summary.txt"
printf 'regress %s  %s  %s\n' "$TIER" "$(git rev-parse --short HEAD)" "$(date '+%Y-%m-%d %H:%M')" >"$summary"

check() {
    local dir=$1 kind=$2 ref
    shift 2
    case "$kind" in
        log)
            grep -qE "$1" "$dir/run.log"
            ;;
        ticks)
            ref=$1; shift
            [[ -f "$ref" ]] || return 2
            tools/compare_ticks.py "$ref" "$dir/S4TRACE.txt" "$@" >"$dir/compare.txt" 2>&1
            grep -q '^first seed difference: tick none' "$dir/compare.txt" &&
                grep -q '^first tick not equal line by line: none' "$dir/compare.txt"
            ;;
        trace)
            ref=$1; local regex=$2; shift 2
            [[ -f "$ref" ]] || return 2
            tools/compare_trace.py "$ref" "$dir/S4TRACE.txt" "$@" >"$dir/compare.txt" 2>&1
            grep -qE "$regex" "$dir/compare.txt"
            ;;
        *)
            printf 'unknown check %s\n' "$kind" >"$dir/compare.txt"
            return 1
            ;;
    esac
}

while read -r tier name script timeout kind args; do
    [[ -z "$tier" || "$tier" == \#* ]] && continue
    if (( ${#NAMES[@]} )); then
        [[ " ${NAMES[*]} " == *" $name "* ]] || continue
    elif [[ "$TIER" == quick && "$tier" != quick ]]; then
        continue
    fi
    dir="$OUT/$name"
    rm -rf "$dir"
    mkdir -p "$dir"
    printf '%-14s ' "$name"
    start=$SECONDS
    # S4TRACE.txt and screenshots land in the working directory.
    (cd "$dir" && S4_HOST_SCRIPT="$ROOT_DIR/tests/autotest/$script" timeout "$timeout" \
        "$ROOT_DIR/tools/host_run.sh" >run.log 2>&1)
    status=$?
    # shellcheck disable=SC2086 # the args are words
    eval "set -- $args"
    check "$dir" "$kind" "$@"
    result=$?
    if (( status == 124 )); then
        verdict="FAIL (timeout ${timeout}s)"; ((fail++))
    elif (( result == 2 )); then
        verdict="skip (no reference)"; ((skip++))
    elif (( result == 0 && status == 0 )); then
        verdict="pass"; ((pass++))
    else
        verdict="FAIL (exit $status; see $dir)"; ((fail++))
    fi
    printf '%s  %ds\n' "$verdict" $((SECONDS - start))
    printf '%-14s %s  %ds\n' "$name" "$verdict" $((SECONDS - start)) >>"$summary"
done <"$ROOT_DIR/tests/regress.txt"

if (( EMU )); then
    printf '%-14s ' emu-smoke
    if EMU_AUTOTEST=tests/autotest/m4-tutorial-list.txt EMU_TIMEOUT=300 EMU_OUT_DIR="$OUT/emu" \
        tools/os9-emu.sh all >"$OUT/emu.log" 2>&1 && grep -q 'result=pass' "$OUT/emu.log"; then
        printf 'pass\n'; ((pass++)); printf 'emu-smoke      pass\n' >>"$summary"
    else
        printf 'FAIL (see %s)\n' "$OUT/emu.log"; ((fail++)); printf 'emu-smoke      FAIL\n' >>"$summary"
    fi
fi

printf '%d pass, %d fail, %d skip\n' "$pass" "$fail" "$skip" | tee -a "$summary"
(( fail == 0 ))
