#!/usr/bin/env python3
"""Lists (and optionally unpacks) a Blue Byte .lib archive (game.lib, gfx.lib).

    python3 -I tools/s4_lib.py game_files/game.lib
    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/s4_lib.py \
        game_files/game.lib --extract OUTDIR      # OUTDIR outside the repo!

Format (S4_Main.exe 0x0059CF60, re/formats/lib.md): the last u32 of the
file is the offset of a 24-byte directory header; then the folder names,
the file names (both zero-terminated, in sequence) and one 24-byte entry
per file. Compressed entries are unpacked with the original decompressor
in the x86 oracle (tools/x86oracle/unpack.py) until the reconstruction
exists. Extracted files are game data and never go into the repository.
"""

import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read_lib(path):
    d = open(path, "rb").read()
    off = struct.unpack_from("<I", d, len(d) - 4)[0]
    _unknown, magic, dir_size, dir_count, name_size, count = struct.unpack_from("<6I", d, off)
    if magic != 0x1000:
        raise ValueError(f"{path}: directory magic {magic:#x}, expected 0x1000")
    p = off + 24
    dirs = d[p:p + dir_size].split(b"\0")[:dir_count]
    p += dir_size
    names = d[p:p + name_size].split(b"\0")[:count]
    p += name_size
    entries = []
    for i in range(count):
        offset, stored, size, folder, check, packed = struct.unpack_from("<IIIHHI", d, p + 24 * i)
        folder_name = "" if folder == 0xFFFF else dirs[folder].decode("latin-1")
        entries.append(dict(name=names[i].decode("latin-1"), folder=folder_name, offset=offset,
                            stored=stored, size=size, check=check, packed=packed))
    return d, entries


def main():
    path = sys.argv[1]
    data, entries = read_lib(path)
    extract = sys.argv[sys.argv.index("--extract") + 1] if "--extract" in sys.argv else None
    unpacker = None
    if extract:
        if os.path.abspath(extract).startswith(ROOT + os.sep) and "game_files" not in extract:
            sys.exit("extract outside the repository (game data never enters it)")
        sys.path.insert(0, os.path.join(ROOT, "tools/x86oracle"))
        from unpack import Unpacker
        unpacker = Unpacker()
    for e in entries:
        full = (e["folder"] + "\\" if e["folder"] else "") + e["name"]
        print(f"{e['offset']:#010x} {e['stored']:8d} {e['size']:8d} {'packed' if e['packed'] else 'stored'} "
              f"{e['check']:#06x} {full}")
        if extract:
            raw = data[e["offset"]:e["offset"] + e["stored"]]
            out = unpacker.unpack(raw, e["size"]) if e["packed"] else raw
            target = os.path.join(extract, *full.split("\\"))
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, "wb") as h:
                h.write(out)
    print(f"{len(entries)} files", file=sys.stderr)


if __name__ == "__main__":
    main()
