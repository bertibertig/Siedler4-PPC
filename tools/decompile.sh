#!/bin/bash
# tools/decompile.sh ADDR...: the Ghidra pseudo code of S4_Main.exe's functions
# (0x prefix needed) on stdout. Output is derived from the binary: read it,
# never save it into the repository. Pipe through
#   grep -v "^ *$" | cut -c1-100
# Very large functions (0x00493E00) take minutes; start them in the background.
cd "$(dirname "$0")/.." || exit 1
tools/ghidra_headless.sh run S4_Main.exe DecompileRefs.java "$@" 2>&1 |
    awk '/ \(GhidraScript\)/{p=1; sub(/ \(GhidraScript\) */,""); } /\(HeadlessAnalyzer\)/{p=1; next} /^INFO/{next} p{print}' |
    grep -v "ExceptionList\|puStack_8\|pvStack_c\|local_c;\|unaff_FS_OFFSET\|^ *undefined1 \*puStack"
