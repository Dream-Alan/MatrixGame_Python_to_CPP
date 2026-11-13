"""Verify a reconstructed module against the original marshalled code object
extracted from the PyInstaller PYZ.

Usage: python m3_verify.py <module_name> <recon_path>

Compares, per code object (matched by co_qualname):
  * presence of nested code objects
  * instruction stream (line number, opname, argrepr) -- exact
  * co_consts (non-code), co_names, co_varnames, co_cellvars, co_freevars,
    co_argcount / flags
"""
import dis
import io
import marshal
import re
import struct
import sys
import zlib

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

PYZ = r"C:\Users\DREAM\Downloads\C++课程设计\_extracted\PYZ.pyz"

OPRE = re.compile(r"^\s*(\d+|--)\s+([A-Z][A-Z0-9_]*)\s*(.*?)\s*$")


def load_orig(name):
    data = open(PYZ, "rb").read()
    (toc_offset,) = struct.unpack("!i", data[8:12])
    toc = dict(marshal.loads(data[toc_offset:]))
    _, offset, length = toc[name]
    raw = zlib.decompress(data[offset:offset + length])
    return marshal.loads(raw)


def walk(co, acc):
    acc[co.co_qualname] = co
    for k in co.co_consts:
        if hasattr(k, "co_code"):
            walk(k, acc)
    return acc


def norm(q):
    return q.split(".", 1)[1] if q.startswith("<module>.") else q


def instrs(co):
    out = []
    for ins in dis.get_instructions(co, show_caches=False):
        arg = re.sub(r"0x[0-9A-Fa-f]+", "0xADDR", ins.argrepr)
        out.append((ins.positions.lineno, ins.opname, arg))
    return out


def plain_consts(co):
    out = []
    for k in co.co_consts:
        if hasattr(k, "co_code"):
            out.append(("<code %s>" % k.co_qualname, k.co_firstlineno))
        else:
            out.append(repr(k))
    return out


def main():
    mod, recon_path = sys.argv[1], sys.argv[2]
    orig = load_orig(mod)
    src = open(recon_path, encoding="utf-8").read()
    recon = compile(src, orig.co_filename, "exec")

    a = {norm(k): v for k, v in walk(orig, {}).items()}
    b = {norm(k): v for k, v in walk(recon, {}).items()}

    ok = True
    if set(a) - set(b):
        ok = False
        print("MISSING code objects:", sorted(set(a) - set(b)))
    if set(b) - set(a):
        ok = False
        print("EXTRA code objects:", sorted(set(b) - set(a)))

    for name in sorted(set(a) & set(b)):
        ca, cb = a[name], b[name]
        problems = []
        if plain_consts(ca) != plain_consts(cb):
            problems.append("consts")
            print(f"\n[{name}] consts differ:")
            for x, y in zip(plain_consts(ca), plain_consts(cb)):
                if x != y:
                    print(f"    orig={x!r}\n    recon={y!r}")
        for attr in ("co_names", "co_varnames", "co_cellvars", "co_freevars"):
            if getattr(ca, attr) != getattr(cb, attr):
                problems.append(attr)
                print(f"[{name}] {attr}: orig={getattr(ca, attr)} recon={getattr(cb, attr)}")
        if ca.co_argcount != cb.co_argcount or ca.co_kwonlyargcount != cb.co_kwonlyargcount:
            problems.append("argcount")
            print(f"[{name}] argcount orig={ca.co_argcount}/{ca.co_kwonlyargcount} "
                  f"recon={cb.co_argcount}/{cb.co_kwonlyargcount}")
        if ca.co_flags != cb.co_flags:
            print(f"[{name}] flags orig={ca.co_flags:#x} recon={cb.co_flags:#x}")
        if ca.co_firstlineno != cb.co_firstlineno:
            problems.append("firstlineno")
            print(f"[{name}] firstlineno orig={ca.co_firstlineno} recon={cb.co_firstlineno}")

        ia, ib = instrs(ca), instrs(cb)
        if [x[1:] for x in ia] != [x[1:] for x in ib]:
            problems.append("opcodes")
            print(f"\n### {name}: opcode sequence differs "
                  f"({len(ia)} vs {len(ib)} instrs)")
            shown = 0
            for i in range(max(len(ia), len(ib))):
                x = ia[i] if i < len(ia) else None
                y = ib[i] if i < len(ib) else None
                if x != y:
                    print(f"   orig={x}\n   recon={y}")
                    shown += 1
                    if shown > 25:
                        print("   ...")
                        break
        else:
            diffs = [(x, y) for x, y in zip(ia, ib) if x[0] != y[0]]
            if diffs:
                problems.append("lines")
                print(f"\n### {name}: line numbers differ ({len(diffs)} of {len(ia)})")
                for x, y in diffs[:30]:
                    print(f"   line {x[0]:>4} {x[1]:<32} -> recon line {y[0]}")
        if not problems:
            print(f"OK  {name}  ({len(ia)} instrs, byte-exact opcodes + line numbers)")

    print("\nRESULT:", "MATCH" if ok else "DIFFERENCES FOUND")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
