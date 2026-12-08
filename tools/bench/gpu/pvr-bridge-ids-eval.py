#!/usr/bin/env python3
"""Evaluate PVRSRV_BRIDGE_* indices from a `gcc -E -dM` macro dump.

Session 93, companion of pvr-bridge-ids.sh.  See that script for why the chain
must be resolved by the build's own preprocessor rather than read by eye
(trap 452).

On this KM `PVRSRV_GET_BRIDGE_ID(X) == _IOC_NR(X)`, and the UM writes
`PVRSRV_IOWR(idx)` (whose `_IOC_NR` is `idx`) into `ui32BridgeID`, so the
printed number is what a `PVRSRV_BRIDGE_PACKAGE` carries at offset 0.
"""

import re
import sys


def load(path):
    mac = {}
    for line in open(path):
        m = re.match(r"#define (\w+)\s+(.*)$", line)
        if m:
            mac[m.group(1)] = m.group(2).strip()
    return mac


def evaluate(mac, expr, depth=0):
    """Evaluate + - ( ) and named constants; unwrap the PVRSRV_IOWR() wrapper."""
    if depth > 64:
        raise ValueError(expr)
    toks = re.findall(r"[A-Za-z_]\w*|\d+|[()+\-]", expr)
    pos = [0]

    def peek():
        return toks[pos[0]] if pos[0] < len(toks) else None

    def pop():
        t = toks[pos[0]]
        pos[0] += 1
        return t

    def atom():
        t = pop()
        if t == "(":
            v = summ()
            if pop() != ")":
                raise ValueError(expr)
            return v
        if t.isdigit():
            return int(t)
        if t in mac:
            body = mac[t]
            inner = re.match(r"^PVRSRV_IOWR\((.*)\)$", body)
            return evaluate(mac, inner.group(1) if inner else body, depth + 1)
        raise KeyError(t)

    def summ():
        v = atom()
        while peek() in ("+", "-"):
            op = pop()
            r = atom()
            v = v + r if op == "+" else v - r
        return v

    return summ()


def main():
    mac = load(sys.argv[1])

    rows = []
    for name, body in mac.items():
        if not name.startswith("PVRSRV_BRIDGE_"):
            continue
        if name.endswith(("_CMD_FIRST", "_CMD_LAST", "_CMD_BASE")):
            continue
        inner = re.match(r"^PVRSRV_IOWR\((.*)\)$", body)
        if not inner:
            continue
        try:
            val = evaluate(mac, inner.group(1))
        except (KeyError, ValueError):
            continue
        rows.append((val & 0xFF, name[len("PVRSRV_BRIDGE_"):]))

    for idx, short in sorted(rows):
        print("%4d  %s" % (idx, short))

    if "BRIDGE_DISPATCH_TABLE_ENTRY_COUNT" in mac:
        try:
            n = evaluate(mac, mac["BRIDGE_DISPATCH_TABLE_ENTRY_COUNT"])
            print("      BRIDGE_DISPATCH_TABLE_ENTRY_COUNT %d" % n)
        except (KeyError, ValueError):
            pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
