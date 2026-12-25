#!/usr/bin/env python3
import re, sys
src = [l.split(";")[0].strip() for l in open(sys.argv[1])]
outs = [m.group(1) for l in src if (m := re.match(r"\.out\s+(\w+)", l))]
seen, depth, bad = {o: "" for o in outs}, 0, []
for l in src:
    if re.match(r"(ifu|ifc|for)\b", l): depth += 1
    elif l == ".end" and depth: depth -= 1
    m = re.match(r"\w+\s+(\w+)(?:\.(\w+))?\s*,", l)
    if m and m.group(1) in seen:
        seen[m.group(1)] += m.group(2) or "xyzw"
        if depth: bad.append(f"{m.group(1)} written inside a branch")
bad += [f"{o}: wrote '{w}', not xyzw once" for o, w in seen.items() if sorted(w) != sorted("xyzw")]
if bad or not outs: sys.exit(sys.argv[1] + ": " + "; ".join(bad or ["no outputs"]))
