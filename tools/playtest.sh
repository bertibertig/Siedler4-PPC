#!/usr/bin/env bash
set -euo pipefail

# Playtest S4 PPC in the Mac OS 9 emulator (docs/playtest.md).
#
#   tools/playtest.sh [start] [--pull] [--engine qemu|dingus] [--reset] [--no-build]
#       build the newest version of this checkout (German debug build), put
#       it into the playtest image and boot it in a window; the game starts
#       by itself. Afterwards the session's log, recorded input, saves and
#       screenshots land in .playtest/<session>/.
#         --pull      first fetch origin and fast-forward main (clean tree only)
#         --engine    qemu (default, Mac OS 9.2.2, G3) or dingus (8.6, slow)
#         --reset     start from a fresh copy of the OS image (saves are lost;
#                     the last session keeps a copy in its Save/)
#         --no-build  deploy the build as it is
#   tools/playtest.sh shot [name]     screenshot of the running playtest (QEMU)
#   tools/playtest.sh report [session] [--dry-run]
#       write a bug report for a session (default: the newest) and file it
#       as a GitHub issue (label "playtest")
#   tools/playtest.sh replay [session]  replay the session's input on the
#       host build (what Claude does with a report)
#   tools/playtest.sh list            the sessions
#
# The playtest image ($EMU_WORK_DIR/s4-playtest) is separate from the
# automatic smoke tests' image, so saves stay between playtests.

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
BUILD_DIR="${S4_BUILD_DIR:-$ROOT_DIR/retro68/build-german-debug}"
SESSIONS="$ROOT_DIR/.playtest"
export EMU_RUN_DIR="${PLAYTEST_RUN_DIR:-${EMU_WORK_DIR:?set EMU_WORK_DIR in local.env}/s4-playtest}"
export EMU_KEEP_SAVES=1
REPO="${PLAYTEST_REPO:-bertibertig/Siedler4-PPC}"

die() {
    printf 'error: %s\n' "$*" >&2
    exit 1
}

session_dir() {
    local name=${1:-}
    if [[ -z "$name" ]]; then
        name=$(ls -1 "$SESSIONS" 2>/dev/null | grep -E '^[0-9]{8}-' | tail -n 1) ||
            true
        [[ -n "$name" ]] || die "no playtest session yet (tools/playtest.sh start)"
    fi
    name=$(basename -- "$name")
    [[ -d "$SESSIONS/$name" ]] || die "no session $name in $SESSIONS"
    printf '%s/%s' "$SESSIONS" "$name"
}

start() {
    local pull=0 build=1 reset=0 engine="${EMU_ENGINE:-qemu}" commit dirty id dir options
    while (( $# )); do
        case "$1" in
            --pull) pull=1 ;;
            --no-build) build=0 ;;
            --reset) reset=1 ;;
            --engine) engine=${2:?--engine qemu|dingus}; shift ;;
            *) die "unknown option $1" ;;
        esac
        shift
    done
    export EMU_ENGINE=$engine
    if [[ -S "$EMU_RUN_DIR/qemu-monitor.sock" ]] && pgrep -f "qemu-system-ppc.*S4 PPC playtest" >/dev/null; then
        die "a playtest is already running (close its window first)"
    fi
    cd "$ROOT_DIR"
    if (( pull )); then
        [[ -z "$(git status --porcelain --untracked-files=no)" ]] ||
            die "--pull needs a clean working tree (uncommitted changes)"
        git fetch origin
        git merge --ff-only origin/main
    fi
    if (( build )); then
        printf 'building %s\n' "$BUILD_DIR"
        cmake --build "$BUILD_DIR" -j"$(nproc)" >"$SESSIONS.build.log" 2>&1 ||
            { tail -n 30 "$SESSIONS.build.log"; die "the build failed (log: $SESSIONS.build.log)"; }
    fi
    [[ -f "$BUILD_DIR/S4PPC.bin" ]] || die "no build in $BUILD_DIR (s4-build)"
    commit=$(git rev-parse --short HEAD)
    dirty=$( [[ -n "$(git status --porcelain --untracked-files=no)" ]] && echo "+local changes" || true)
    id="$(date +%Y%m%d-%H%M%S)-$commit"
    dir="$SESSIONS/$id"
    mkdir -p "$dir/shots"
    printf '%s\n' "$id" >"$SESSIONS/current"

    # The bundle's options plus the input recorder.
    options="$dir/options.cfg"
    { grep -v -e '^autotest=' -e '^record_input=' "$BUILD_DIR/S4PPC Bundle/options.cfg"
      printf 'record_input=1\n'; } >"$options"
    {
        printf 'session=%s\n' "$id"
        printf 'commit=%s %s\n' "$(git rev-parse HEAD)" "$dirty"
        printf 'subject=%s\n' "$(git log -1 --format=%s)"
        printf 'build=%s (%s)\n' "${BUILD_DIR#"$ROOT_DIR"/}" \
            "$(date -r "$BUILD_DIR/S4PPC.bin" '+%Y-%m-%d %H:%M')"
        case "$engine" in
            qemu) printf 'machine=QEMU mac99 G3 384 MB, Mac OS 9.2.2, software renderer\n' ;;
            dingus) printf 'machine=DingusPPC Power Mac 7600 604, Mac OS 8.6, software renderer\n' ;;
        esac
        printf 'started=%s\n' "$(date '+%Y-%m-%d %H:%M:%S')"
    } >"$dir/info.txt"

    if (( reset )); then
        "$ROOT_DIR/tools/os9-emu.sh" reset
    else
        "$ROOT_DIR/tools/os9-emu.sh" prepare
    fi
    EMU_OPTIONS="$options" "$ROOT_DIR/tools/os9-emu.sh" deploy
    cat <<EOF

Playtest $id ($commit$dirty)
  The game starts by itself after Mac OS has booted (~30 s).
  Mouse: click into the window; release it with Ctrl+Alt (QEMU SDL: Ctrl+Alt+G).
  Right click: right mouse button, or Ctrl+click.
  Screenshot (other terminal):  tools/playtest.sh shot <name>
  End: quit the game, then Spezial > Ausschalten in the Finder (writes
  everything to disk); closing the window also works but may lose the
  newest log lines.

EOF
    "$ROOT_DIR/tools/os9-emu.sh" play || true
    printf 'ended=%s\n' "$(date '+%Y-%m-%d %H:%M:%S')" >>"$dir/info.txt"
    EMU_OUT_DIR="$dir" "$ROOT_DIR/tools/os9-emu.sh" collect || true
    rm -f "$SESSIONS/current"
    summary "$dir"
}

summary() {
    local dir=$1 inputs=0
    [[ -f "$dir/S4INPUT.txt" ]] && inputs=$(grep -cE '^(down|key) ' "$dir/S4INPUT.txt" || true)
    printf '\nSession %s\n' "$(basename -- "$dir")"
    printf '  log:    %s\n' "$( [[ -f "$dir/S4PPC-Debug.log" ]] && echo "S4PPC-Debug.log ($(wc -l <"$dir/S4PPC-Debug.log") lines)" || echo "none (the game did not start?)")"
    printf '  input:  %s clicks/keys recorded\n' "$inputs"
    printf '  shots:  %s\n' "$(ls -1 "$dir/shots" 2>/dev/null | wc -l)"
    printf '  saves:  %s\n' "$(ls -1 "$dir/Save" 2>/dev/null | wc -l)"
    printf '\nFound a bug?  tools/playtest.sh report\n'
}

shot() {
    local name=${1:-shot} id dir sock file
    [[ -f "$SESSIONS/current" ]] || die "no playtest running"
    id=$(cat "$SESSIONS/current")
    dir="$SESSIONS/$id/shots"
    sock="$EMU_RUN_DIR/qemu-monitor.sock"
    [[ -S "$sock" ]] || die "no QEMU monitor at $sock (DingusPPC has none)"
    file="$dir/$(date +%H%M%S)-${name//[^A-Za-z0-9_-]/_}"
    printf 'screendump %s.ppm\n' "$file" | python3 -I -c 'import socket,sys,time
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); s.sendall(sys.stdin.buffer.read())
s.settimeout(2)
try: s.recv(4096)
except OSError: pass
time.sleep(0.5)' "$sock"
    if [[ -f "$file.ppm" ]] && command -v ffmpeg >/dev/null; then
        ffmpeg -loglevel error -y -i "$file.ppm" "$file.png" && rm -f "$file.ppm"
        file="$file.png"
    else
        file="$file.ppm"
    fi
    printf '%s\n' "$file"
}

report() {
    local dry=0 name="" dir id body title commit
    while (( $# )); do
        case "$1" in
            --dry-run) dry=1 ;;
            *) name=$1 ;;
        esac
        shift
    done
    dir=$(session_dir "$name")
    id=$(basename -- "$dir")
    body="$dir/report.md"
    if [[ ! -f "$body" ]]; then
        commit=$(sed -n 's/^commit=//p' "$dir/info.txt")
        cat >"$body" <<EOF
<!-- First line: the title (short: what goes wrong where). Then fill in the
     sections; delete what does not apply. These comments are not sent. -->
TITEL HIER

### Was ist passiert?


### Was hätte passieren sollen?
<!-- Wie im Original (Windows) / laut Tutorial-Text / Erwartung -->


### Wo und wann?
<!-- Tutorial/Karte/Kampagne, ungefähr welche Spielminute, was davor getan -->


### Wie oft?
<!-- immer / manchmal (x von y) / einmal -->

### Schwere
<!-- eins: Absturz | Hänger | Spiel geht nicht weiter | Spiel falsch | Grafik | Ton | Text | Bedienung | Tempo -->


### Screenshots
<!-- tools/playtest.sh shot <name> während des Spiels; liegen in der Session
     (shots/). Im Browser in das Issue ziehen, wenn du sie zeigen willst. -->

---
- Version: \`${commit}\`
- $(sed -n 's/^build=/Build: /p' "$dir/info.txt")
- $(sed -n 's/^machine=/Machine: /p' "$dir/info.txt")
- Session: \`.playtest/$id\` (S4PPC-Debug.log, S4INPUT.txt, Save/, shots/: $(ls -1 "$dir/shots" 2>/dev/null | tr '\n' ' '))
- Input recorded: $(grep -cE '^(down|key) ' "$dir/S4INPUT.txt" 2>/dev/null || echo 0) clicks/keys (\`tools/playtest.sh replay $id\`)

<details><summary>Last log lines</summary>

\`\`\`
$(tr '\r' '\n' <"$dir/S4PPC-Debug.log" 2>/dev/null | tail -n 25 || echo "(no log)")
\`\`\`
</details>
EOF
    fi
    if (( dry )); then
        cat "$body"
        return
    fi
    "${EDITOR:-nano}" "$body"
    # Comments out, the first non-empty line is the title.
    python3 -I - "$body" "$dir/report.send.md" <<'EOF'
import re, sys
text = re.sub(r"<!--.*?-->", "", open(sys.argv[1], encoding="utf-8").read(), flags=re.S)
lines = text.strip().splitlines()
open(sys.argv[2] + ".title", "w", encoding="utf-8").write(lines[0].strip() if lines else "")
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(lines[1:]).strip() + "\n")
EOF
    title=$(cat "$dir/report.send.md.title")
    [[ -n "$title" && "$title" != "TITEL HIER" ]] || die "no title; edit $body and run report again"
    printf 'File "%s" as an issue in %s? [y/N] ' "$title" "$REPO"
    read -r answer
    [[ "$answer" == [yYjJ]* ]] || { printf 'not sent; the report stays in %s\n' "$body"; return; }
    gh label create playtest --repo "$REPO" --color FBCA04 \
        --description "Found while playtesting (tools/playtest.sh)" >/dev/null 2>&1 || true
    gh issue create --repo "$REPO" --title "$title" --body-file "$dir/report.send.md" \
        --label playtest --label bug | tee "$dir/issue.txt"
}

replay() {
    local dir out
    dir=$(session_dir "${1:-}")
    [[ -f "$dir/S4INPUT.txt" ]] || die "no recorded input in $dir"
    out="$dir/replay-host"
    rm -rf "$out"
    mkdir -p "$out"
    "$ROOT_DIR/tools/host_run.sh" --build-only >/dev/null
    (cd "$out" && S4_HOST_SCRIPT="$dir/S4INPUT.txt" timeout "${REPLAY_TIMEOUT:-7200}" \
        "$ROOT_DIR/tools/host_run.sh" >host.log 2>&1) || true
    printf 'replay on the host: %s\n' "$(tr '\r' '\n' <"$out/S4AUTOTEST.log" 2>/dev/null | tail -n 1)"
    printf 'output: %s\n' "$out"
}

list() {
    local dir
    for dir in "$SESSIONS"/2*; do
        [[ -d "$dir" ]] || continue
        printf '%s  %s%s\n' "$(basename -- "$dir")" "$(sed -n 's/^subject=//p' "$dir/info.txt")" \
            "$( [[ -f "$dir/issue.txt" ]] && printf '  -> %s' "$(tail -n 1 "$dir/issue.txt")")"
    done
}

command=${1:-start}
[[ "$command" == --* ]] && command=start || shift || true
case "$command" in
    start) start "$@" ;;
    shot) shot "$@" ;;
    report) report "$@" ;;
    replay) replay "$@" ;;
    list) list ;;
    *) die "usage: $0 [start|shot|report|replay|list] (see the top of the script)" ;;
esac
