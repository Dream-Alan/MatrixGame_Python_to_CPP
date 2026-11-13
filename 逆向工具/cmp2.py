"""Compare reconstructed vs original bytecode: opcode sequence (exact) and
per-instruction line numbers, without the positional misalignment of the
earlier script."""
import dis
import io
import marshal
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ORIG = r"C:\Users\DREAM\Downloads\C++课程设计\_extracted\pyz\matrix2"
RECON = r"C:\Users\DREAM\Downloads\C++课程设计\_reconstructed\matrix2.py"
OPRE = re.compile(r"^\s*(\d+)?\s+([A-Z][A-Z0-9_]*)\s*(.*)$")


def seq(co, q):
    def find(c):
        if c.co_qualname == q:
            return c
        for k in c.co_consts:
            if hasattr(k, "co_code"):
                r = find(k)
                if r is not None:
                    return r
        return None

    f = find(co)
    if f is None:
        return None
    buf = io.StringIO()
    dis.dis(f, file=buf, show_caches=False)
    out = []
    for line in buf.getvalue().splitlines():
        m = OPRE.match(line)
        if m and m.group(2):
            out.append((int(m.group(1)) if m.group(1) else None, m.group(2)))
    return out


def main():
    orig = marshal.loads(open(ORIG, "rb").read())
    rec = compile(open(RECON, encoding="utf-8").read(), "matrix2.py", "exec")

    def walk(c, acc):
        acc.append(c.co_qualname)
        for k in c.co_consts:
            if hasattr(k, "co_code"):
                walk(k, acc)
        return acc

    names = walk(orig, [])
    bad_ops = bad_lines = 0
    for q in names:
        a, b = seq(orig, q), seq(rec, q)
        if b is None:
            print(f"MISSING {q}")
            continue
        if [x[1] for x in a] != [x[1] for x in b]:
            bad_ops += 1
            print(f"\n### {q}: OPCODE MISMATCH")
            for i in range(max(len(a), len(b))):
                x = a[i] if i < len(a) else None
                y = b[i] if i < len(b) else None
                if x != y:
                    print(f"    #{i}: orig={x} recon={y}")
        else:
            diffs = [(i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x[0] != y[0]]
            if diffs:
                bad_lines += 1
                print(f"### {q}: {len(diffs)}/{len(a)} instructions on a different line")
                for i, x, y in diffs[:8]:
                    print(f"    #{i}: orig line {x[0]} -> recon {y[0]}  ({x[1]})")
            else:
                print(f"OK  {q}  ({len(a)} instructions, opcodes and lines identical)")
    print(f"\nsummary: opcode mismatches={bad_ops}, line-only diffs={bad_lines}, objects={len(names)}")


if __name__ == "__main__":
    main()
