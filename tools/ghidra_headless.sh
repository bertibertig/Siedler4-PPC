#!/usr/bin/env bash
set -euo pipefail

# Ghidra headless wrapper for the Siedler 4 project in re/ghidra/ (git-ignored:
# the database contains the disassembled game). One Ghidra project "S4" holds
# every Blue Byte module (S4_Main.exe and the engine DLLs); third-party
# libraries (MSVC runtime, Miles mss32, Bink, DbgHelp, GOG's ddraw wrapper)
# are not imported: the port replaces them at their API.
#
#   tools/ghidra_headless.sh import [MODULE...]   (re)import + auto-analysis
#                                                 (default: all modules)
#   tools/ghidra_headless.sh run MODULE Script.java [args]
#                                                 run a re/scripts post-script
#   tools/ghidra_headless.sh modules              list the module names
#
# MODULE is the file name, e.g. S4_Main.exe or GfxEngine.dll. Scripts in
# re/scripts/ only read the program or apply names/types that are also
# recorded in re/symbols/ (tracked), so the database can be rebuilt.

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GH="${GHIDRA_HOME:-/opt/ghidra}/support/analyzeHeadless"
EXE_DIR="${S4_INSTALL_DIR:?set S4_INSTALL_DIR in local.env}/Exe"
PROJ="$ROOT_DIR/re/ghidra"
MODULES=(S4_Main.exe GfxEngine.dll GuiEngine2.dll EventEngine.dll SoundEngine.dll
         VideoEngine.dll EconomyAI.dll MapAccess.dll MapGenerator.dll
         SaveGameAccess.dll Utility.dll RTComp.dll BB_Support.dll S4_BBGCClient.dll)
mkdir -p "$PROJ"

case "${1:-}" in
    import)
        shift
        (( $# )) || set -- "${MODULES[@]}"
        for m in "$@"; do
            [[ -f "$EXE_DIR/$m" ]] || { echo "no $EXE_DIR/$m" >&2; exit 1; }
            "$GH" "$PROJ" S4 -import "$EXE_DIR/$m" -overwrite \
                -scriptPath "$ROOT_DIR/re/scripts" -postScript CountFunctions.java
        done ;;
    run)
        shift; m=$1 script=$2; shift 2
        "$GH" "$PROJ" S4 -process "$m" -noanalysis \
            -scriptPath "$ROOT_DIR/re/scripts" -postScript "$script" "$@" ;;
    modules) printf '%s\n' "${MODULES[@]}" ;;
    *) sed -n '4,17p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
