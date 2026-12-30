#!/usr/bin/env python3
"""Minimal FDT (flattened device tree) reader/dumper for YLP hardware notes.

Usage:
  python tools/ylp_fdt.py FDT [--find SUBSTR] [--dump SUBSTR [DEPTH]]
                            [--dumpall [DEPTH]] [--stats]

Run against docs/hardware/ylp-fdt.dtb (the /sys/firmware/fdt capture) to
inspect nodes such as the DSI panels, touch controller, cnss-peach, UFS or
the reserved-memory carveouts without needing dtc.
"""
import struct
import sys


class Node:
    __slots__ = ("name", "props", "children", "parent")

    def __init__(self, name, parent=None):
        self.name = name
        self.props = {}
        self.children = []
        self.parent = parent

    def path(self):
        parts = []
        n = self
        while n is not None and n.parent is not None:
            parts.append(n.name)
            n = n.parent
        return "/" + "/".join(reversed(parts))


def parse(data):
    (magic, totalsize, off_struct, off_strings, off_rsvmap, version,
     last_comp, boot_cpuid, size_strings, size_struct) = struct.unpack_from(">10I", data, 0)
    if magic != 0xD00DFEED:
        raise SystemExit("not an FDT blob (magic %08x)" % magic)
    strings = data[off_strings:off_strings + size_strings]
    pos = off_struct
    root = None
    cur = None
    while pos < off_struct + size_struct:
        tok = struct.unpack_from(">I", data, pos)[0]
        pos += 4
        if tok == 1:  # BEGIN_NODE
            end = data.index(b"\0", pos)
            name = data[pos:end].decode("utf-8", "replace")
            pos = (end + 4) & ~3
            node = Node(name, cur)
            if cur is None:
                root = node
            else:
                cur.children.append(node)
            cur = node
        elif tok == 2:  # END_NODE
            cur = cur.parent
        elif tok == 3:  # PROP
            ln, nameoff = struct.unpack_from(">II", data, pos)
            pos += 8
            val = data[pos:pos + ln]
            pos = (pos + ln + 3) & ~3
            end = strings.index(b"\0", nameoff)
            pname = strings[nameoff:end].decode("utf-8", "replace")
            cur.props[pname] = val
        elif tok == 4:
            pass
        elif tok == 9:
            break
        else:
            raise SystemExit("bad token %x at %d" % (tok, pos))
    return root


def fmt_val(v):
    if len(v) == 0:
        return ""
    if all(31 < c < 127 or c == 0 for c in v):
        s = v.decode("ascii", "replace").rstrip("\0")
        return '"%s"' % s
    if len(v) % 4 == 0 and 0 < len(v) <= 64:
        return "<" + " ".join("%08x" % w for w in struct.unpack(">%dI" % (len(v) // 4), v)) + ">"
    return "<bytes " + " ".join("%02x" % c for c in v[:32]) + (" ..." if len(v) > 32 else "") + ">"


def dump(node, out, depth=0, maxdepth=99):
    ind = "  " * depth
    out.write("%s%s {\n" % (ind, node.name or "/"))
    for k, v in node.props.items():
        out.write("%s  %s = %s;\n" % (ind, k, fmt_val(v)))
    for c in node.children:
        if depth < maxdepth:
            dump(c, out, depth + 1, maxdepth)
    out.write("%s};\n" % ind)


def walk(node, fn):
    fn(node)
    for c in node.children:
        walk(c, fn)


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: ylp_fdt.py <fdt> [--find str] [--dump substr [depth]] [--stats]")
    with open(sys.argv[1], "rb") as f:
        data = f.read()
    root = parse(data)
    mode = sys.argv[2] if len(sys.argv) > 2 else "--find"
    arg = sys.argv[3] if len(sys.argv) > 3 else ""
    if mode == "--dump":
        maxdepth = int(sys.argv[4]) if len(sys.argv) > 4 else 99
        hits = []
        walk(root, lambda n: hits.append(n) if arg in n.path() else None)
        if not hits:
            print("no node matching", arg)
        for n in hits[:5]:
            dump(n, sys.stdout, 0, maxdepth)
    elif mode == "--dumpall":
        dump(root, sys.stdout, 0, int(arg) if arg else 99)
    elif mode == "--stats":
        counts = {"nodes": 0, "props": 0}
        maxpath = ["", 0]

        def f(n):
            counts["nodes"] += 1
            counts["props"] += len(n.props)
            p = n.path()
            if len(p) > maxpath[1]:
                maxpath[0], maxpath[1] = p, len(p)

        walk(root, f)
        print(counts, "longest path:", maxpath[1], maxpath[0])
    else:
        pats = [a for a in sys.argv[3:] if not a.startswith("--")]
        if not pats:
            pats = [arg]
        want = ("compatible", "status", "reg", "interrupts", "interrupts-extended",
                "clocks", "power-domains", "qcom,msm-id", "qcom,board-id")

        def f(n):
            p = n.path()
            if any(x.lower() in p.lower() for x in pats):
                for k, v in n.props.items():
                    if any(x.lower() in (p + "/" + k).lower() for x in pats) or k in want:
                        print("%s : %s = %s" % (p, k, fmt_val(v)))

        walk(root, f)


if __name__ == "__main__":
    main()
