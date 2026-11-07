#!/usr/bin/env python3
"""Tick by tick comparison of the original's trace and the port's, for a
reference that has more ticks or lost the start of Init (Tutorial 5).

    tools/compare_ticks.py REF.txt PORT.txt [--ticks N] [--lines N] [--strict]

Prints the first tick whose seed differs and, per differing tick, the differing
lines (- reference, + port). AI events are left out.

A reference line "LogicUpdate(): id X" against the port's merged "LogicUpdate() +
RegisterForLogicUpdate(): id X" counts as equal unless --strict: the reference
shows it after three one-tick waits; the next update and the seed stay equal
(findings "The worker call"). So does a reference pair "LogicUpdate(): id X",
"RegisterForLogicUpdate(): id X" that only AI events kept apart (the port has
no AI events, so it writes the merged line). Also checks the part of Init the reference
kept: its ring loses the start, and its first lines are a partial tail.

With --gaps the reference's ticks next to a missing one are left out of the line
comparison: s4ref's trace reader misses ticks during F12 (the minute skip), and the
ticks at the edges of such a gap are cut.
"""
import argparse
import difflib
import re

RUN = re.compile(r"==> GameRun::Run\(\): tick (\d+), seed (\w+), counter (\d+)")
UPDATE = re.compile(r"LogicUpdate\(\)(?: \+ RegisterForLogicUpdate\(\))?: id (\d+)")
REGISTER = re.compile(r"RegisterForLogicUpdate\(\): id (\d+)")
# The reference's first lines can be cut off in the ring.
SKIP_REF_INIT = 8


def load(path, strict):
    init, ticks, seeds, tick, bare = [], {}, {}, None, None
    with open(path, encoding="latin-1") as f:
        for line in f:
            line = line.rstrip()
            match = RUN.match(line)
            if match:
                tick = int(match.group(1))
                ticks[tick] = []
                seeds[tick] = (match.group(2), match.group(3))
            elif "PostAIEvent" in line:
                continue
            elif tick is None:
                init.append(line)
            else:
                update = UPDATE.match(line)
                register = REGISTER.match(line)
                if register and not strict and register.group(1) == bare:
                    bare = None
                    continue
                bare = update.group(1) if update and "+" not in line else None
                ticks[tick].append("update " + update.group(1) if update and not strict else line)
    return init, ticks, seeds


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ref")
    parser.add_argument("port")
    parser.add_argument("--ticks", type=int, default=2, help="differing ticks to show")
    parser.add_argument("--lines", type=int, default=24, help="lines per tick")
    parser.add_argument("--strict", action="store_true")
    parser.add_argument("--gaps", action="store_true", help="skip the ticks at the reference's gaps")
    args = parser.parse_args()
    ref_init, ref, ref_seeds = load(args.ref, args.strict)
    port_init, port, port_seeds = load(args.port, args.strict)

    tail = ref_init[SKIP_REF_INIT:]
    at = port_init.index(tail[0]) if tail and tail[0] in port_init else -1
    print("Init tail:", "equal" if at >= 0 and port_init[at:] == tail else "DIFFERS", len(tail), "lines")
    both = [t for t in sorted(ref) if t in port]
    seeds = [t for t in both if ref_seeds[t] != port_seeds[t]]
    print("ticks: reference", len(ref), "port", len(port))
    print("first seed difference: tick", seeds[0] if seeds else "none")
    if args.gaps:
        cut = [t for t in both if t - 1 not in ref or t + 1 not in ref]
        both = [t for t in both if t - 1 in ref and t + 1 in ref]
        print("ticks at the reference's gaps left out:", len(cut))
    print("first tick not equal line by line:", next((t for t in both if ref[t] != port[t]), "none"))
    shown = 0
    for t in both:
        if ref[t] == port[t] or shown == args.ticks:
            continue
        shown += 1
        print("--- tick", t, len(ref[t]), len(port[t]))
        diff = [d for d in difflib.unified_diff(ref[t], port[t], lineterm="", n=0)
                if not d.startswith(("---", "+++", "@@"))]
        print("\n".join(d[:112] for d in diff[:args.lines]))


if __name__ == "__main__":
    main()
