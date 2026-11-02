#!/usr/bin/env bash
set -euo pipefail

# Builds the port (the same sources as retro68/CMakeLists.txt) as a 32-bit
# headless Linux program with Platform/host.c instead of the SDL shell, and
# runs it against a host bundle: the game root without Exe/ (symlinks), with
# private copies of the folders the game writes (Config, Save, Map/User).
# A debugging aid (gdb, fast turnaround); the Mac stays the reference. See
# Platform/host.c for the S4_* variables.
#
#   tools/host_run.sh [--gdb] [--build-only]

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
GDB=0
BUILD_ONLY=0
for arg in "$@"; do
    case "$arg" in
        --gdb) GDB=1 ;;
        --build-only) BUILD_ONLY=1 ;;
        *) sed -n '4,13p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
    esac
done
OUT="${S4_HOST_BUILD:-$ROOT/.host-out}"
P="$ROOT/retro68"
mkdir -p "$OUT/obj"

INC=(-iquote "$P" -iquote "$P/S4Main" -iquote "$P/Engines" -iquote "$P/Platform"
     -iquote "$P/third_party/lua-3.2.1/include" -iquote "$P/third_party/libpng-1.0.6"
     -iquote "$P/third_party/zlib-1.1.3" -idirafter "$P/Platform/win32-include"
     -idirafter "$P/third_party/lua-3.2.1/src" -I "$P/Platform/rave-host")
DEFS=(-DS4_LANGUAGE_GERMAN=1 -DS4_DEBUG_BUILD=1)
CFLAGS=(-m32 -g -O0 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-parameter)
CXXFLAGS=(-m32 -g -O0 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter)

# Source lists from CMakeLists.txt.
mapfile -t PLATFORM < <(sed -n '/^set(S4_PLATFORM_SOURCES/,/^)/p' "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//')
mapfile -t GAME < <(sed -n '/^set(S4_GAME_SOURCES/,/^)/p' "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//')
mapfile -t LUA < <(sed -n '/^set(S4_LUA_SOURCES/,/^)/p' "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//')
mapfile -t PNG < <(sed -n '/^set(S4_PNG_SOURCES/,/^)/p' "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//')

OBJS=()
compile() { # compiler flags-array-name source
    local cc=$1 src=$2 obj="$OUT/obj/$(echo "$2" | tr '/' '_').o"
    shift 2
    if [ ! -f "$obj" ] || [ "$P/$src" -nt "$obj" ] || [ -n "$(find "$P/S4Main" "$P/BaseLib" "$P/Engines" "$P/Platform" -name '*.h' -newer "$obj" -print -quit)" ]; then
        "$cc" "$@" "${DEFS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    fi
    OBJS+=("$obj")
}
for f in "${PLATFORM[@]}" Platform/host.c Platform/rave_host.c; do
    case "$f" in
        Platform/miles.c) compile gcc "$f" "${CFLAGS[@]}" -Wno-sign-compare ;;
        *.cpp) compile g++ "$f" "${CXXFLAGS[@]}" -Wextra ;;
        *) compile gcc "$f" "${CFLAGS[@]}" ;;
    esac
done
for f in "${LUA[@]}"; do
    case "$f" in
        */lmem.c) compile gcc "$f" -m32 -g -O0 -std=gnu89 -w -iquote "$P/third_party/lua-3.2.1/src" \
                      -Dmalloc=S4LuaMalloc -Drealloc=S4LuaRealloc -Dfree=S4LuaFree ;;
        *) compile gcc "$f" -m32 -g -O0 -std=gnu89 -w -iquote "$P/third_party/lua-3.2.1/src" ;;
    esac
done
for f in "${PNG[@]}"; do compile gcc "$f" -m32 -g -O0 -std=gnu89 -w; done
for f in "${GAME[@]}"; do compile g++ "$f" "${CXXFLAGS[@]}"; done
g++ -m32 -g -o "$OUT/s4host" "${OBJS[@]}" -lm
[ "$BUILD_ONLY" = 1 ] && exit 0

BUNDLE="$OUT/bundle"
if [ ! -e "$BUNDLE/.complete" ]; then
    # The game root as on the Mac: the install tree without Exe/ (the port
    # is the program), real directories with symlinked files; the folders
    # the game writes (Config, Save, Log, Map/User) hold real copies.
    mkdir -p "$BUNDLE"
    cp -rs "${S4_INSTALL_DIR:?set S4_INSTALL_DIR in local.env}/." "$BUNDLE/"
    rm -rf "$BUNDLE/Exe" "$BUNDLE/Editor"
    for f in "$BUNDLE"/Config/* "$BUNDLE"/Save/* "$BUNDLE"/Map/User/*; do
        [ -L "$f" ] && cp --remove-destination "$(readlink "$f")" "$f"
    done
    touch "$BUNDLE/.complete"
fi
# The player logos (0x004D0670/0x004CF910) rewrite Gfx/1.* and
# Logo/Current/*: real copies, also in bundles made before.
for f in "$BUNDLE"/Gfx/1.* "$BUNDLE"/Logo/Current/*; do
    [ -L "$f" ] && cp --remove-destination "$(readlink "$f")" "$f"
done
# Language index of the read-only Config/MiscData1.cfg (1 = German, 0 =
# English), like tools/s4ref.sh.
sed -i "s/^\([[:space:]]*Language[[:space:]]*=[[:space:]]*\)[0-9]*/\1${S4_LANGUAGE:-1}/" \
    "$BUNDLE/Config/MiscData1.cfg"
# Arial for GDI text (Platform/gdi_text.c).
if [ ! -f "$BUNDLE/S4Fonts.dat" ] || [ "$ROOT/tools/make_fonts.py" -nt "$BUNDLE/S4Fonts.dat" ]; then
    python3 -I "$ROOT/tools/make_fonts.py" "$BUNDLE/S4Fonts.dat" >/dev/null
fi
# The mouse pointers from the user's GfxEngine.dll (Platform/cursor.c).
if [ ! -f "$BUNDLE/S4Cursors.dat" ] || [ "$ROOT/tools/make_cursors.py" -nt "$BUNDLE/S4Cursors.dat" ]; then
    python3 -I "$ROOT/tools/make_cursors.py" "$S4_INSTALL_DIR/Exe/GfxEngine.dll" "$BUNDLE/S4Cursors.dat" >/dev/null
fi
# Tables from the user's S4_Main.exe (S4Main/ExeData.cpp).
if [ ! -f "$BUNDLE/S4ExeData.dat" ] || [ "$ROOT/tools/make_exedata.py" -nt "$BUNDLE/S4ExeData.dat" ] ||
   [ "$ROOT/tools/gfx_ctor.py" -nt "$BUNDLE/S4ExeData.dat" ] ||
   [ "$ROOT/tools/lua_tables.py" -nt "$BUNDLE/S4ExeData.dat" ]; then
    python3 -I "$ROOT/tools/make_exedata.py" "$S4_INSTALL_DIR/Exe/S4_Main.exe" \
        "$S4_INSTALL_DIR/Exe/GfxEngine.dll" "$BUNDLE/S4ExeData.dat" >/dev/null
fi

if [ "$GDB" = 1 ]; then
    exec env S4_ROOT="$BUNDLE" gdb -batch -ex run -ex bt --args "$OUT/s4host"
fi
exec env S4_ROOT="$BUNDLE" "$OUT/s4host"
