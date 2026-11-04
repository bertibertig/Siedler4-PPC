#!/usr/bin/env python3
"""Compares two entity tables (tools/s4ref.sh entities, autotest "entities").

    tools/compare_entities.py REF.txt PORT.txt [--fields kind,type,at,flags,slot]

Prints the first differences and a count per field. The flags bits that only
say "registered for an update" change every tick; compare at the same tick.
"""
import argparse
import re
import sys

LINE = re.compile(r"(\d+) kind (\d+) type (\d+) at (\d+) (\d+) flags ([0-9a-f]+) slot (-?\d+)")


def read(path):
    table, head = {}, ""
    with open(path, encoding="latin-1", newline="") as f:
        for line in f.read().replace("\r", "\n").split("\n"):
            m = LINE.match(line)
            if m:
                table[int(m[1])] = dict(kind=m[2], type=m[3], at=f"{m[4]},{m[5]}", flags=m[6], slot=m[7])
            elif line.startswith("tick"):
                head = line
    return head, table


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ref")
    ap.add_argument("port")
    ap.add_argument("--fields", default="kind,type,at,flags,slot")
    ap.add_argument("--show", type=int, default=20)
    args = ap.parse_args()
    fields = args.fields.split(",")
    head_r, ref = read(args.ref)
    head_p, port = read(args.port)
    print(f"reference: {head_r}, {len(ref)} entities\nport:      {head_p}, {len(port)} entities")
    counts = dict.fromkeys(fields, 0)
    only_r, only_p, shown = 0, 0, 0
    for id_ in sorted(set(ref) | set(port)):
        a, b = ref.get(id_), port.get(id_)
        if a is None or b is None:
            only_r += b is None
            only_p += a is None
            if shown < args.show:
                print(f"{id_}: reference {a}, port {b}")
                shown += 1
            continue
        diff = [f for f in fields if a[f] != b[f]]
        for f in diff:
            counts[f] += 1
        if diff and shown < args.show:
            print(f"{id_}: " + ", ".join(f"{f} {a[f]} / {b[f]}" for f in diff))
            shown += 1
    print(f"only reference {only_r}, only port {only_p}, different: {counts}")
    return 0 if not (only_r or only_p or any(counts.values())) else 1


if __name__ == "__main__":
    sys.exit(main())
