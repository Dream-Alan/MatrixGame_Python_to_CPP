"""Compare reconstructed source bytecode line/opcode mapping with the original dump."""
import dis
import io
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ORIG = r"C:\Users\DREAM\Downloads\C++课程设计\_tools\matrix2_disasm.txt"
RECON = r"C:\Users\DREAM\Downloads\C++课程设计\_reconstructed\matrix2.py"

OPRE = re.compile(r"^(\s*)(\d+|--)\s+([A-Z][A-Z0-9_]*)\s*(.*)$")


def parse_orig():
    out = {}
    cur = None
    for raw in open(ORIG, encoding="utf-8"):
        if "CODE OBJECT: " in raw:
            cur = raw.split("CODE OBJECT: ")[1].strip()
            out[cur] = []
            continue
        if cur is None:
            continue
        line = raw.rstrip("\n")
        if not line.strip():
            continue
        m = OPRE.match(line)
        if m:
            out[cur].append((m.group(2), m.group(3)))
    return out


def parse_recon():
    src = open(RECON, encoding="utf-8").read()
    co = compile(src, "matrix2.py", "exec")
    out = {}

    def walk(c):
        buf = io.StringIO()
        dis.dis(c, file=buf, depth=0, show_caches=False)
        seq = []
        for line in buf.getvalue().splitlines():
            m = OPRE.match(line)
            if m:
                seq.append((m.group(2), m.group(3)))
        out[c.co_qualname] = seq
        for k in c.co_consts:
            if hasattr(k, "co_code"):
                walk(k)

    walk(co)
    return out


def norm(q):
    return q.split(".", 1)[1] if q.startswith("<module>.") else q


a = {norm(k): v for k, v in parse_orig().items()}
b = {norm(k): v for k, v in parse_recon().items()}

for name in sorted(set(a) | set(b)):
    if name not in a:
        print(f"EXTRA CODE OBJECT {name}")
        continue
    if name not in b:
        print(f"MISSING CODE OBJECT {name}")
        continue
    oa, ob = a[name], b[name]
    if [x[1] for x in oa] != [x[1] for x in ob]:
        print(f"\n### {name}: opcode sequence differs")
        for i in range(max(len(oa), len(ob))):
            x = oa[i] if i < len(oa) else None
            y = ob[i] if i < len(ob) else None
            if x != y:
                print(f"   orig={x} recon={y}")
    else:
        diffs = [(x, y) for x, y in zip(oa, ob) if x[0] != y[0]]
        if diffs:
            print(f"\n### {name}: line numbers differ ({len(diffs)} of {len(oa)})")
            for x, y in diffs[:40]:
                print(f"   orig line {x[0]:>4} {x[1]:<30} recon line {y[0]:>4}")
        else:
            print(f"OK  {name}  ({len(oa)} instrs, lines identical)")
