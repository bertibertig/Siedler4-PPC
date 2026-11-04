#!/usr/bin/env python3
"""Compares two logic traces: the original's trace ring (tools/s4ref.sh trace)
and the port's S4TRACE.txt (autotest command "trace").

    tools/compare_trace.py REF.txt PORT.txt [--context N] [--ticks N] [--ignore REGEX]

The game is deterministic: same map, seed and input give the same lines. The
report has the two questions that matter while the simulation grows:
  - the first line that differs, with its tick and subsystem;
  - tick level: until which tick seed and counter agree at the start of Run,
    and what each side did in the first differing tick.
Exit code 0 when all the lines both have are equal.
"""
import argparse
import re
import sys

RUN = re.compile(r"==> GameRun::Run\(\): tick (\d+), seed (0x[0-9a-f]+), counter (\d+)")


def read(path):
    with open(path, encoding="latin-1", newline="") as f:
        text = f.read().replace("\r\n", "\n").replace("\r", "\n")
    return [l.rstrip() for l in text.split("\n") if l.strip() and not l.startswith("#")]


def runs(lines):
    return [(i, *RUN.match(l).groups()) for i, l in enumerate(lines) if RUN.match(l)]


def where(lines, index):
    tick, part = "Init", "Init"
    for i in range(index, -1, -1):
        m = RUN.match(lines[i])
        if lines[i].startswith("--> ") and part == "Init":
            part = lines[i].split(":")[0][4:]
        if m:
            tick = m.group(1)
            break
    return tick, part


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ref")
    ap.add_argument("port")
    ap.add_argument("--context", type=int, default=6)
    ap.add_argument("--ticks", type=int, default=0, help="only compare up to this tick")
    ap.add_argument("--ignore", action="append", default=[], metavar="REGEX",
                    help="leave out lines of what the port has no counterpart for yet, e.g. PostAIEvent")
    args = ap.parse_args()
    ref, port = read(args.ref), read(args.port)
    for pattern in args.ignore:
        rx = re.compile(pattern)
        ref = [l for l in ref if not rx.search(l)]
        port = [l for l in port if not rx.search(l)]
    if args.ticks:
        for lines in (ref, port):
            for i, l in enumerate(lines):
                m = RUN.match(l)
                if m and int(m.group(1)) > args.ticks:
                    del lines[i:]
                    break
    print(f"lines: reference {len(ref)}, port {len(port)}")

    r_runs, p_runs = runs(ref), runs(port)
    print(f"ticks: reference {len(r_runs)}, port {len(p_runs)}")
    same = 0
    for a, b in zip(r_runs, p_runs):
        if a[1:] != b[1:]:
            break
        same += 1
    print(f"ticks whose start (tick, seed, counter) agree: {same}")
    if r_runs and p_runs and same < min(len(r_runs), len(p_runs)):
        a, b = r_runs[same], p_runs[same]
        print(f"  first different: reference tick {a[1]} {a[2]} counter {a[3]}; port tick {b[1]} {b[2]} counter {b[3]}")

    n = min(len(ref), len(port))
    first = next((i for i in range(n) if ref[i] != port[i]), None)
    if first is None:
        print(f"all {n} common lines are equal")
        return 0
    tick, part = where(ref, first)
    print(f"first different line {first + 1}: tick {tick}, {part}")
    start = max(0, first - args.context)
    for i in range(start, min(first + args.context + 1, n)):
        mark = "  " if ref[i] == port[i] else "! "
        print(f"{mark}R {ref[i][:100]}")
        if ref[i] != port[i]:
            print(f"{mark}P {port[i][:100]}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
