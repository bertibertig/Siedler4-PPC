#!/usr/bin/env python3
"""Build the module map of the Siedler IV binaries and seed
re/symbols/functions.csv.

    python3 -I tools/module_map.py [re/symbols/functions.csv]

Inputs: the Ghidra exports re/ghidra/export/<module>.jsonl
(re/scripts/ExportFunctions.java, one per module), re/symbols/classes.csv
(tools/pe_inventory.py classes) and the binaries in $S4_INSTALL_DIR/Exe.

Output columns: module,address,name,source_file,status,notes. `notes` holds
the class (if known) and the evidence:

  path      references a full source path string (...\\S4_MAIN\\Main\\X.cpp)
  trace     references a trace string starting with "X.cpp: "
  vtable    is a slot of the vtable of a class from RTTI
  ctor      writes a class's vtable address (constructor/destructor)
  range     lies between two functions of the same class/file (MSVC lays
            out one object file contiguously)
  calls     called only from one class/file and adjacent to it
  callers   called only from one class/file (not adjacent; weaker)
  lib:X     library code (lua, zlib, libpng, jpeg, crt, stl)
  region    import stubs / exception funclets
  gap       unknown, named after the neighbours "?A..B"

Rows whose notes start with "manual" are kept unchanged, so names, files and
status set by hand survive a rerun. The Ghidra database can be rebuilt from
this file at any time.
"""

import csv
import json
import os
import re
import struct
import subprocess
import sys
from collections import Counter, defaultdict

import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXPORT_DIR = os.path.join(ROOT, "re/ghidra/export")

PATH_RE = re.compile(r"Settlers4Project\\(?:S4_MAIN|BaseLib\\Source)\\(.+\.(?:cpp|h|inl))$", re.I)
TRACE_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*\.(?:cpp|h))\s*:", re.I)
# Library fingerprints: a function referencing such a string is library code.
LIB_STRINGS = [
    ("lua", re.compile(r"\blua_|\$Lua:|`lua_|luaL_|stack overflow|C2lua|lua\b", re.I)),
    ("zlib", re.compile(r"inflate |deflate |incorrect (header|data) check|invalid (block|stored|distance)")),
    ("libpng", re.compile(r"\bpng_|libpng|PNG file|IHDR|IDAT|IEND|PLTE|tRNS")),
    ("jpeg", re.compile(r"JPEG|Huffman|quantization table|JFIF|Corrupt JPEG|Bogus")),
]
BASELIB_HINT = "BaseLib"


def sh(cmd):
    return subprocess.run(["bash", "-c", cmd], cwd=ROOT, capture_output=True, text=True).stdout


def install_dir():
    return os.environ.get("S4_INSTALL_DIR") or sh('. tools/local-env.sh; printf %s "$S4_INSTALL_DIR"')


def modules():
    return sh("tools/ghidra_headless.sh modules").split()


def norm_path(p):
    p = p.replace("\\", "/")
    parts = p.split("/")
    # Folder case differs between strings (S4_MAIN\main\states vs Main\States).
    return "/".join(x if i == len(parts) - 1 else x[:1].upper() + x[1:] for i, x in enumerate(parts))


def vtable_slots(pe, base, mem, text, vt):
    """Function addresses in a vtable: pointers into .text until the first one that is not."""
    out, va = [], vt
    lo, hi = text
    while True:
        rva = va - base
        if rva < 0 or rva + 4 > len(mem):
            break
        p = struct.unpack_from("<I", mem, rva)[0]
        if not lo <= p < hi:
            break
        out.append(p)
        va += 4
    return out


def class_to_file(cls):
    # CSettlerMgr -> SettlerMgr.cpp; IAIMain -> AIMain.cpp (guess, marked)
    name = cls.split("::")[0]
    if len(name) > 1 and name[0] in "CI" and name[1].isupper():
        name = name[1:]
    return name + ".cpp"


def map_module(mod, funcs, classes, exe_path):
    pe = pefile.PE(exe_path, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    mem = pe.get_memory_mapped_image()
    text = next(((base + s.VirtualAddress, base + s.VirtualAddress + s.Misc_VirtualSize)
                 for s in pe.sections if s.Name.rstrip(b"\0") == b".text"), (0, 0))

    for f in funcs:
        f["addr"] = int(f["entry"], 16)
        f.update(cls=None, file=None, ev=None, lib=None)
    funcs.sort(key=lambda f: f["addr"])
    by_addr = {f["addr"]: f for f in funcs}
    by_entry = {f["entry"]: f for f in funcs}

    # Regions
    for f in funcs:
        if f["name"].startswith(("Unwind@", "Catch@")) or f["thunk"]:
            f["lib"], f["ev"] = "region", "region"

    # Library fingerprints by string
    for f in funcs:
        if f["ev"]:
            continue
        for lib, rx in LIB_STRINGS:
            if any(rx.search(s) for s in f["strings"]):
                f["lib"], f["ev"] = lib, "lib:" + lib
                break

    # Source paths and trace prefixes
    for f in funcs:
        if f["ev"]:
            continue
        files = set()
        for s in f["strings"]:
            m = PATH_RE.search(s)
            if m:
                files.add(("path", norm_path(m.group(1))))
                continue
            m = TRACE_RE.match(s)
            if m:
                files.add(("trace", m.group(1)))
        paths = {p for k, p in files if k == "path"}
        traces = {p for k, p in files if k == "trace"}
        if len(paths) == 1:
            f["file"], f["ev"] = paths.pop(), "path"
        elif len(traces) == 1 and not paths:
            f["file"], f["ev"] = traces.pop(), "trace"

    # RTTI: vtable slots and constructors (functions referencing the vtable)
    owners = defaultdict(set)
    vt_of = {}
    for row in classes:
        if row["module"] != mod or not row["vtable"]:
            continue
        vt = int(row["vtable"], 16)
        vt_of[vt] = row["class"]
        for p in vtable_slots(pe, base, mem, text, vt):
            owners[p].add(row["class"])
    for f in funcs:
        if f["ev"] in ("region",) or f["lib"]:
            continue
        refs = {vt_of[d] for d in f["data"] if d in vt_of}
        if len(refs) == 1:
            f["cls"] = refs.pop()
            f["ev"] = f["ev"] or "ctor"
        elif f["addr"] in owners and len(owners[f["addr"]]) == 1:
            f["cls"] = next(iter(owners[f["addr"]]))
            f["ev"] = f["ev"] or "vtable"

    def key(f):
        if f["lib"] and f["lib"] != "region":
            return "lib:" + f["lib"]
        return f["file"] or (("class:" + f["cls"]) if f["cls"] else None)

    # Range fill: between two functions with the same key
    known = [(i, key(f)) for i, f in enumerate(funcs) if key(f)]
    for (i, ka), (j, kb) in zip(known, known[1:]):
        if ka == kb and j - i > 1:
            for f in funcs[i + 1:j]:
                if f["ev"] is None:
                    if ka.startswith("lib:"):
                        f["lib"] = ka[4:]
                    elif ka.startswith("class:"):
                        f["cls"] = ka[6:]
                    else:
                        f["file"] = ka
                    f["ev"] = "range"

    # Called only from one key and adjacent to it
    for _ in range(4):
        changed = False
        for i, f in enumerate(funcs):
            if f["ev"] is not None:
                continue
            ks = {key(by_entry[c]) for c in f["callers"] if c in by_entry}
            if len(ks) != 1 or None in ks:
                continue
            k = ks.pop()
            near = {key(g) for g in funcs[max(0, i - 3):i + 4] if g is not f}
            if k in near:
                if k.startswith("lib:"):
                    f["lib"] = k[4:]
                elif k.startswith("class:"):
                    f["cls"] = k[6:]
                else:
                    f["file"] = k
                f["ev"] = "calls"
                changed = True
        if not changed:
            break

    # Called only from one key (anywhere): weaker, marked "callers"
    for _ in range(4):
        changed = False
        for f in funcs:
            if f["ev"] is not None or not f["callers"]:
                continue
            ks = {key(by_entry[c]) for c in f["callers"] if c in by_entry}
            if len(ks) == 1 and None not in ks:
                k = ks.pop()
                if k.startswith("lib:"):
                    f["lib"] = k[4:]
                elif k.startswith("class:"):
                    f["cls"] = k[6:]
                else:
                    f["file"] = k
                f["ev"] = "callers"
                changed = True
        if not changed:
            break

    # Range fill again with the new keys
    known = [(i, key(f)) for i, f in enumerate(funcs) if key(f)]
    for (i, ka), (j, kb) in zip(known, known[1:]):
        if ka == kb and j - i > 1:
            for f in funcs[i + 1:j]:
                if f["ev"] is None:
                    if ka.startswith("lib:"):
                        f["lib"] = ka[4:]
                    elif ka.startswith("class:"):
                        f["cls"] = ka[6:]
                    else:
                        f["file"] = ka
                    f["ev"] = "range"

    # Gaps
    prev = "start"
    for i, f in enumerate(funcs):
        k = key(f)
        if f["ev"] is not None:
            prev = k or prev
            continue
        nxt = next((key(g) for g in funcs[i + 1:] if key(g)), "end")
        f["gap"] = f"?{prev}..{nxt}"
        f["ev"] = "gap"
    return funcs


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "re/symbols/functions.csv")
    with open(os.path.join(ROOT, "re/symbols/classes.csv"), newline="") as h:
        classes = list(csv.DictReader(h))
    old = {}
    if os.path.exists(out_path):
        with open(out_path, newline="") as h:
            old = {(r["module"], r["address"]): r for r in csv.DictReader(h)}
    exe_dir = os.path.join(install_dir(), "Exe")
    rows, stats = [], {}
    for mod in modules():
        path = os.path.join(EXPORT_DIR, mod + ".jsonl")
        if not os.path.exists(path):
            print(f"skip {mod}: no export", file=sys.stderr)
            continue
        funcs = map_module(mod, [json.loads(l) for l in open(path)], classes, os.path.join(exe_dir, mod))
        ev, size = Counter(), Counter()
        for f in funcs:
            addr = f"0x{f['addr']:08X}"
            prev = old.get((mod, addr))
            if prev and prev["notes"].startswith("manual"):
                rows.append(prev)
                continue
            if f["lib"]:
                src, status = "", "library"
                note = f["ev"] if f["ev"] in ("region",) else "lib:" + f["lib"] + ("" if f["ev"].startswith("lib") else " " + f["ev"])
            else:
                src = f["file"] or (class_to_file(f["cls"]) + "?" if f["cls"] else f.get("gap", ""))
                status = "unknown"
                note = (f"class={f['cls']} " if f["cls"] else "") + f["ev"]
            name = f["name"] if f["source"] != "DEFAULT" else ""
            if prev:
                name = prev["name"] or name
                status = prev["status"] if prev["status"] not in ("unknown", "library") else status
            rows.append({"module": mod, "address": addr, "name": name, "source_file": src,
                         "status": status, "notes": note})
            ev[f["ev"].split()[0] if not f["lib"] else "lib:" + f["lib"]] += 1
            size["lib" if f["lib"] else ("known" if f["ev"] not in ("gap",) else "gap")] += f["size"]
        stats[mod] = (len(funcs), dict(ev), dict(size))
    with open(out_path, "w", newline="") as h:
        w = csv.DictWriter(h, ["module", "address", "name", "source_file", "status", "notes"], lineterminator="\n")
        w.writeheader()
        w.writerows(rows)
    for mod, (n, ev, size) in stats.items():
        print(f"{mod}: {n} functions; evidence {dict(sorted(ev.items()))}; bytes {size}")


if __name__ == "__main__":
    main()
