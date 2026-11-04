#!/usr/bin/env python3
"""The events in a logic trace, per tick: where a player's orders reach the
logic, to place the same input in a port script with "tick <n>".

    tools/trace_events.py TRACE.txt [--from TICK] [--to TICK]
"""
import argparse
import collections
import re

RUN = re.compile(r"==> GameRun::Run\(\): tick (\d+)")
EVENT = re.compile(r"SetEvent\(\): id (\d+), event (\d+), type (\d+)")

ap = argparse.ArgumentParser()
ap.add_argument("trace")
ap.add_argument("--from", dest="first", type=int, default=0)
ap.add_argument("--to", type=int, default=1 << 30)
args = ap.parse_args()
tick = 0
per_tick = collections.defaultdict(collections.Counter)
with open(args.trace, encoding="latin-1", newline="") as f:
    for line in f.read().replace("\r", "\n").split("\n"):
        m = RUN.match(line)
        if m:
            tick = int(m[1])
        m = EVENT.match(line)
        if m and args.first <= tick <= args.to:
            per_tick[tick][int(m[2])] += 1
for tick in sorted(per_tick):
    print(tick, " ".join(f"event {e} x{n}" for e, n in sorted(per_tick[tick].items())))
