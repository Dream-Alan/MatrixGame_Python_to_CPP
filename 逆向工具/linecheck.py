"""Dump the reconstructed source's code objects and compare line numbers
against the original dumped disassembly."""
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")


def dump(src_path, out_path):
    import dis
    import io
    src = open(src_path, encoding="utf-8").read()
    co = compile(src, "matrix2.py", "exec")
    buf = io.StringIO()
    dis.dis(co, file=buf, depth=10, show_caches=False)
    text = buf.getvalue()
    with open(out_path, "w", encoding="utf-8") as fh:
        fh.write(text)
    return text


def parse_orig(path):
    """Return {(qualname, lineno): [opnames]} from the custom dump."""
    cur = None
    curline = None
    out = {}
    for raw in open(path, encoding="utf-8"):
        m = re.match(r"^\s*CODE OBJECT: (.+)$", raw.strip().split("CODE OBJECT: ")[-1]) if "CODE OBJECT: " in raw else None
        if "CODE OBJECT: " in raw:
            cur = raw.split("CODE OBJECT: ")[1].strip()
            continue
        if cur is None:
            continue
        m = re.match(r"^(\s*)(\d+|--)\s+([A-Z_][A-Z0-9_]*)\s*(.*)$", raw.rstrip("\n"))
        if m:
            line = m.group(2)
            op = m.group(3)
            key = (cur, int(line) if line != "--" else None)
            out.setdefault(key, []).append(op)
    return out


if __name__ == "__main__":
    dump(sys.argv[1], sys.argv[2])
    print("dumped", sys.argv[2])
