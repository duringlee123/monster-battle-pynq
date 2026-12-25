"""Adds up tournament lines. usage: tally.py FILE..."""
import re, sys, collections
r = collections.defaultdict(lambda: [0, 0, 0])
for f in sys.argv[1:]:
    for a, b, w, l, d in re.findall(r"(-?\d+) vs\s+(-?\d+):\s*(\d+)-\s*(\d+)-(\d+)", open(f).read()):
        for i, v in enumerate((w, l, d)): r[int(b), int(a)][i] += int(v)
for (b, a), (w, l, d) in sorted(r.items()): n = w + l + d; p = (w + d / 2) / n; print(f"{a:5d} vs {b:4d}: {n:4d} games {w:4d}-{l:3d}-{d:3d}   {100*p:5.1f}% +- {196*(p*(1-p)/n)**.5:.1f}")
