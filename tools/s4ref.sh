#!/usr/bin/env bash
set -euo pipefail

# Windows reference: runs the original Exe/S4_Main.exe (Die Siedler IV Gold,
# GOG, German data) under Proton on a private Xvfb display, so it never
# covers the user's desktop, and drives it with xdotool. The install tree
# (S4_INSTALL_DIR) is never written to: the game runs from a copy made of
# real directories and symlinked files (cp -rs); the files the game writes
# (Config/, Save/, logs, user maps) are real files in S4REF_DIR.
#
#   tools/s4ref.sh start             set up (once) and launch the game
#   tools/s4ref.sh shot [file.png]   screenshot of the private screen
#   tools/s4ref.sh click X Y [btn]   click at screen coordinates (3 = right)
#   tools/s4ref.sh move X Y          move the mouse
#   tools/s4ref.sh key KEY...        xdotool key names (Escape, Return, F1, ctrl+s)
#   tools/s4ref.sh type TEXT         type text
#   tools/s4ref.sh view              live read-only window for watching
#   tools/s4ref.sh run SCRIPT        drive the running game from a script
#                                     (tests/autotest format, see cmd_run)
#   tools/s4ref.sh wine CMD...       run a program in the reference prefix
#   tools/s4ref.sh status|log|stop|reset
#
# Variables: S4REF_DIR (work dir), S4REF_DISPLAY (default :79, so it never
# collides with JA2's :77 and Mana's :78), S4REF_RES (screen size, default
# 1024x768; the game offers 800x600, 1024x768, 1280x1024), S4_LANGUAGE
# (1 = German, 0 = English; written into the copy's Config/MiscData1.cfg),
# S4REF_AUDIO=1 to hear the game (default: PulseAudio null sink s4ref_null,
# record its monitor to capture audio), S4REF_DDRAW=gog|wine (default gog:
# GOG's own ddraw.dll wrapper in Exe/; wine: Wine's builtin ddraw),
# S4REF_TRACE=ddraw,gdi,... counts the Wine API calls per function into
# $S4REF_DIR/trace-counts.txt (API inventory for the platform layer),
# S4REF_HW=1 for the D3D7 landscape/object renderer, S4REF_HW=lsc for
# the D3D7 landscape only (as the port's hardware mode), S4REF_TEXQ=0|1
# TextureQuality (default: software, like the port; written into
# Config/GameSettings.cfg), S4REF_PRODUCTS=gog|none (default gog: the
# Mission CD and add-on keys GOG's installer writes; none: base game only).

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GAME_SRC="${S4_INSTALL_DIR:?set S4_INSTALL_DIR in local.env (see local.env.example)}"
PROTON="${PROTON_DIR:?set PROTON_DIR in local.env}/proton"
WORK="${S4REF_DIR:?set S4REF_DIR in local.env}"
DISP="${S4REF_DISPLAY:-:79}"
RES="${S4REF_RES:-1024x768}"
LANG_ID="${S4_LANGUAGE:-1}"
DDRAW="${S4REF_DDRAW:-gog}"
OUT_DIR="${S4REF_OUT_DIR:-$ROOT_DIR/.s4ref-out}"
GAME="$WORK/game"

# Proton's own prefix layout: $STEAM_COMPAT_DATA_PATH/pfx.
export STEAM_COMPAT_DATA_PATH="$WORK/compatdata"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$WORK/steam"
export WINEPREFIX="$STEAM_COMPAT_DATA_PATH/pfx"
export WINEDEBUG="${WINEDEBUG:--all}"
# No Steam overlay, no DXVK/VKD3D for a 2D DirectDraw game; Wine's own
# OpenGL-based wined3d renders ddraw on Xvfb (Mesa llvmpipe).
export PROTON_USE_WINED3D=1 PROTON_NO_ESYNC=1 PROTON_NO_FSYNC=1 SteamGameId=s4ref
if [[ "$DDRAW" == wine ]]; then
    export WINEDLLOVERRIDES="ddraw=b;${WINEDLLOVERRIDES:-}"
else
    export WINEDLLOVERRIDES="ddraw=n,b;${WINEDLLOVERRIDES:-}"
fi

die() { echo "s4ref: $*" >&2; exit 1; }
xd() { DISPLAY="$DISP" xdotool "$@"; }
xvfb_pid() { cat "$WORK/xvfb.pid" 2>/dev/null || true; }
running() { local p; p=$(xvfb_pid); [[ -n "$p" ]] && kill -0 "$p" 2>/dev/null; }
pwine() { DISPLAY="$DISP" "$PROTON" run "$@"; }

setup_game() {
    [[ -f "$GAME_SRC/Exe/S4_Main.exe" ]] || die "no Exe/S4_Main.exe in $GAME_SRC"
    if [[ ! -d "$GAME" ]]; then
        mkdir -p "$GAME"
        # Real directories, symlinked files: new files the game creates land
        # in the copy, never in the install tree.
        cp -rs "$GAME_SRC/." "$GAME/"
        # Files the game may rewrite in place become real copies.
        local f
        for f in "$GAME"/Config/* "$GAME"/Save/* "$GAME"/Map/User/*; do
            [[ -L "$f" ]] && cp --remove-destination "$(readlink "$f")" "$f"
        done
    fi
    # The player logos (0x004D0670/0x004CF910) rewrite Gfx/1.* and
    # Logo/Current/* in place: real copies, also in game copies made before
    # (a symlink let them write into the install tree).
    local l
    for l in "$GAME"/Gfx/1.* "$GAME"/Logo/Current/*; do
        [[ -L "$l" ]] && cp --remove-destination "$(readlink "$l")" "$l"
    done
    # Renderer: software unless S4REF_HW=1 (D3D7 landscape and objects
    # through wined3d) or lsc (landscape only, the port's hardware mode).
    # The game writes GameSettings.cfg on its first start; patch it from then on.
    local lsc=0 obj=0
    [[ "${S4REF_HW:-0}" == 1 ]] && lsc=1 obj=1
    [[ "${S4REF_HW:-0}" == lsc ]] && lsc=1
    if [[ -f "$GAME/Config/GameSettings.cfg" ]]; then
        sed -i -E -e "s/^([[:space:]]*LandscapeHardware[[:space:]]*=[[:space:]]*)[0-9]+/\1$lsc/" \
            -e "s/^([[:space:]]*ObjectHardware[[:space:]]*=[[:space:]]*)[0-9]+/\1$obj/" \
            "$GAME/Config/GameSettings.cfg"
        [[ -n "${S4REF_TEXQ:-}" ]] &&
            sed -i -E "s/^([[:space:]]*TextureQuality[[:space:]]*=[[:space:]]*)[0-9]+/\1$S4REF_TEXQ/" \
                "$GAME/Config/GameSettings.cfg"
    fi
    # Language index (1 = German, 0 = English) in the read-only config.
    sed -i "s/^\([[:space:]]*Language[[:space:]]*=[[:space:]]*\)[0-9]*/\1$LANG_ID/" \
        "$GAME/Config/MiscData1.cfg"
}

setup_prefix() {
    mkdir -p "$STEAM_COMPAT_DATA_PATH" "$STEAM_COMPAT_CLIENT_INSTALL_PATH"
    [[ -f "$WINEPREFIX/system.reg" ]] && return 0
    echo "s4ref: creating Proton prefix $WINEPREFIX ($(basename "$(dirname "$PROTON")"))"
    pwine wineboot -u >"$WORK/wineboot.log" 2>&1 || true
    [[ -f "$WINEPREFIX/system.reg" ]] || die "prefix not created (see $WORK/wineboot.log)"
}

# The products' keys as GOG's installer writes them (goggame-*.script:
# Extra1 Mission CD, Extra2 add-on; CExtraCD needs the key and the Gfx
# files). The game is 32-bit: its view is /reg:32 (Wow6432Node).
# S4REF_PRODUCTS=none removes them (the plain base game).
set_products() {
    local key='HKLM\Software\BlueByte\Settlers4'
    # Proton's own wine: proton run would wait on its steam.exe wrapper.
    local wine="${PROTON_DIR}/files/bin/wine"
    if [[ "${S4REF_PRODUCTS:-gog}" == none ]]; then
        "$wine" reg delete "$key\Extra1" /reg:32 /f >/dev/null 2>&1 || true
        "$wine" reg delete "$key\Extra2" /reg:32 /f >/dev/null 2>&1 || true
        return 0
    fi
    "$wine" reg add "$key\Extra1" /reg:32 /v CDVersion /t REG_DWORD /d 901 /f >/dev/null 2>&1
    "$wine" reg add "$key\Extra2" /reg:32 /v CDVersion /t REG_DWORD /d 1090 /f >/dev/null 2>&1
}

set_audio() {
    # The reference must never be audible on the desktop (unless
    # S4REF_AUDIO=1): its streams go into the private null sink s4ref_null
    # (record s4ref_null.monitor to hear/compare). The streams carry their own
    # application name, so the desktop's stream-restore rules for "The
    # Settlers IV" (the user's own copy) are never touched; never move a
    # stream with pactl, that would be remembered for the user's game.
    export PULSE_PROP="application.name='S4 PPC Reference' application.id=s4ref"
    if [[ "${S4REF_AUDIO:-0}" != 1 ]]; then
        pactl list short sinks 2>/dev/null | grep -q '\bs4ref_null\b' ||
            pactl load-module module-null-sink sink_name=s4ref_null \
                sink_properties=device.description=s4ref_null >/dev/null ||
            die "could not create the PulseAudio null sink (pactl)"
        export PULSE_SINK=s4ref_null
    fi
}

start_x() {
    running && return 0
    Xvfb "$DISP" -screen 0 "${RES}x24" -nolisten tcp +extension GLX >"$WORK/xvfb.log" 2>&1 &
    echo $! >"$WORK/xvfb.pid"
    for _ in $(seq 50); do xd getmouselocation >/dev/null 2>&1 && return 0; sleep 0.1; done
    die "Xvfb on $DISP did not come up (see $WORK/xvfb.log)"
}

# Only the reference's own process (its path is below S4REF_DIR); another
# S4_Main.exe of the user (Steam, Heroic, GOG) is never touched.
ref_pids() { pgrep -f -U "$UID" "^[A-Z]:.*$(basename "$WORK").game.Exe.S4_Main\.exe" || true; }
game_running() { [[ -n "$(ref_pids)" ]]; }

cmd_start() {
    mkdir -p "$WORK" "$OUT_DIR"
    start_x
    setup_game
    setup_prefix
    set_products
    set_audio
    if game_running; then echo "s4ref: S4_Main.exe already running on $DISP"; return 0; fi
    if [[ -n "${S4REF_TRACE:-}" ]]; then
        # API inventory: Wine trace channels (e.g. ddraw,gdi), reduced on the
        # fly to "count channel:function" in $WORK/trace-counts.txt (the full
        # trace would be gigabytes). Written when the game ends ('stop').
        export WINEDEBUG="trace+${S4REF_TRACE//,/,trace+}"
        (cd "$GAME/Exe" && DISPLAY="$DISP" setsid bash -c '"$0" run "$1" 2>&1 |
            grep --line-buffered -oE "trace:[a-z0-9_]+:[A-Za-z0-9_]+" |
            awk "{ c[\$0]++ } END { for (k in c) print c[k], k }" | sort -rn >"$2"' \
            "$PROTON" "$GAME/Exe/S4_Main.exe" "$WORK/trace-counts.txt" &)
        echo "s4ref: API trace ($S4REF_TRACE) -> $WORK/trace-counts.txt after 'stop'"
    else
        (cd "$GAME/Exe" && DISPLAY="$DISP" setsid "$PROTON" run "$GAME/Exe/S4_Main.exe" >"$WORK/proton.log" 2>&1 &)
    fi
    echo "s4ref: started on $DISP ($RES, language $LANG_ID, ddraw $DDRAW, log $WORK/proton.log)."
    echo "       Use 'shot' to see the screen, 'view' to watch live."
}

cmd_shot() {
    running || die "not running"
    local file="${1:-$OUT_DIR/shot-$(date +%H%M%S).png}"
    mkdir -p "$(dirname "$file")"
    import -display "$DISP" -window root "$file"
    echo "$file"
}

cmd_view() {
    running || die "not running"
    setsid ffplay -loglevel error -window_title "Siedler 4 Windows-Referenz (nur Ansicht)" \
        -f x11grab -framerate 15 -video_size "$RES" -i "$DISP" >/dev/null 2>&1 &
    echo "s4ref: viewer started (pid $!)"
}

# Runs a tool of tools/s4ref-peek in the prefix, with Proton's wine directly
# (the Proton wrapper hangs on steam.exe). The first argument is a host path.
#   trace OUT.txt [SECONDS]: the original's trace ring to a text file
#   rngwatch OUT.txt [WRITES [now]]: every write to the logic RNG's seed ("now":
#     attach to the running game, see s4rngwatch.c)
#   entities OUT.txt: the entity table now
#   bpwatch OUT.txt HEXADDRESS [HITS]: every call of a function, with its callers
# Start them at the menu, before the game starts, in the background: they end
# by themselves.
cmd_tool() {
    local tool=$1 out=${2:-}
    local src="$ROOT_DIR/tools/s4ref-peek/$tool.c" exe="$WORK/$tool.exe"
    shift; [[ $# -gt 0 ]] && shift
    [[ -n "$out" ]] || die "no output file"
    running || die "not running"
    if [[ ! -f "$exe" || "$src" -nt "$exe" ]]; then
        i686-w64-mingw32-gcc -O2 "$src" -o "$exe" || die "cannot build $tool"
    fi
    touch "$out"
    WINEPREFIX="$WORK/compatdata/pfx" "$PROTON_DIR/files/bin/wine" "Z:${exe//\//\\}" \
        "Z:$(realpath "$out" | sed 's|/|\\|g')" "$@" </dev/null
}

cmd_run() {
    # Script lines (the subset of the Mac autotest format the reference
    # understands; '#' starts a comment):
    #   wait SECONDS | key KEY... | click X Y [BUTTON] | move X Y
    #   type TEXT | shot NAME.png (relative to S4REF_OUT_DIR) | log TEXT
    # Coordinates are game screen coordinates; the game fills the screen.
    local script=$1 cmd rest
    running || die "not running"
    [[ -f "$script" ]] || die "no script $script"
    while IFS= read -r line || [[ -n "$line" ]]; do
        line=${line%%#*}
        read -r cmd rest <<<"$line"
        case "$cmd" in
            "") ;;
            wait) sleep "$rest" ;;
            key) xd key --delay 80 $rest ;;
            click) set -- $rest; xd mousemove --sync "$1" "$2" click "${3:-1}" ;;
            move) set -- $rest; xd mousemove --sync "$1" "$2" ;;
            down|up) set -- $rest; b=${3:-1}; [ "$b" = right ] && b=3
                     xd mousemove --sync "$1" "$2" "mouse$cmd" "$b" ;;
            type) xd type --delay 60 -- "$rest" ;;
            shot) cmd_shot "$OUT_DIR/$rest" >/dev/null; echo "s4ref: shot $OUT_DIR/$rest" ;;
            log) echo "s4ref: $rest" ;;
            *) die "unknown script command: $cmd" ;;
        esac
    done <"$script"
}

cmd_stop() {
    pkill -f "^ffplay .*-i $DISP\$" 2>/dev/null || true
    "${PROTON_DIR}/files/bin/wineserver" -k 2>/dev/null || true
    local p; p=$(xvfb_pid)
    [[ -n "$p" ]] && kill "$p" 2>/dev/null || true
    rm -f "$WORK/xvfb.pid"
    # Unload the null sink only when no stream plays into it any more:
    # unloading it under a live stream would move that stream to the
    # desktop's default output.
    local sink m
    sink=$(pactl list short sinks 2>/dev/null | awk '$2 == "s4ref_null" { print $1 }')
    if [[ -n "$sink" ]] && ! pactl list short sink-inputs 2>/dev/null | awk -v s="$sink" '$2 == s' | grep -q .; then
        m=$(pactl list short modules 2>/dev/null | awk '/sink_name=s4ref_null/ { print $1 }')
        [[ -n "$m" ]] && pactl unload-module "$m" 2>/dev/null || true
    fi
    echo "s4ref: stopped"
}

case "${1:-}" in
    start) cmd_start ;;
    shot) shift; cmd_shot "$@" ;;
    click) running || die "not running"
           xd mousemove --sync "$2" "$3" click "${4:-1}" ;;
    move) running || die "not running"; xd mousemove --sync "$2" "$3" ;;
    down) running || die "not running"; xd mousemove --sync "$2" "$3" mousedown "${4:-1}" ;;
    up) running || die "not running"; xd mousemove --sync "$2" "$3" mouseup "${4:-1}" ;;
    key) running || die "not running"; shift; xd key --delay 80 "$@" ;;
    type) running || die "not running"; shift; xd type --delay 60 -- "$*" ;;
    view) cmd_view ;;
    run) shift; cmd_run "$1" ;;
    wine) shift; start_x; setup_prefix; set_audio; pwine "$@" ;;
    trace) shift; cmd_tool s4trace "$@" ;;
    rngwatch) shift; cmd_tool s4rngwatch "$@" ;;
    entities) shift; cmd_tool s4entities "$@" ;;
    bpwatch) shift; cmd_tool s4bpwatch "$@" ;;
    log) tail -n "${2:-60}" "$WORK/proton.log" ;;
    status) if running; then echo "Xvfb $DISP up"; p=$(ref_pids); [[ -n "$p" ]] && echo "S4_Main.exe pid $p" || echo "S4_Main.exe not running"; else echo "stopped"; fi ;;
    stop) cmd_stop ;;
    reset) cmd_stop; rm -rf "$GAME"; echo "s4ref: game copy removed (prefix kept)" ;;
    *) sed -n '4,27p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
