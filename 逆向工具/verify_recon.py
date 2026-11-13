"""Compare a reconstructed .py against the original marshalled code object.

Checks, per code object (matched by qualname):
  * the set of nested code objects (function / method names)
  * the multiset of string constants
  * the set of global names referenced
  * argument names
Reports differences so reconstructions can be trusted.
"""
import collections
import marshal
import sys


def walk(co, acc):
    acc[co.co_qualname] = co
    for k in co.co_consts:
        if hasattr(k, "co_code"):
            walk(k, acc)
    return acc


def strs(co):
    out = []
    for k in co.co_consts:
        if isinstance(k, str):
            out.append(k)
    return collections.Counter(out)


def main():
    import io
    orig_path, recon_path = sys.argv[1], sys.argv[2]
    with open(orig_path, "rb") as fh:
        orig = marshal.loads(fh.read())
    with open(recon_path, encoding="utf-8") as fh:
        src = fh.read()
    recon = compile(src, orig.co_filename, "exec")

    a = walk(orig, {})
    b = walk(recon, {})
    # Normalise qualnames: strip the leading "<module>." prefix differences
    def norm(q):
        return q.split(".", 1)[1] if q.startswith("<module>.") else q

    a = {norm(k): v for k, v in a.items()}
    b = {norm(k): v for k, v in b.items()}

    ok = True
    only_a = sorted(set(a) - set(b))
    only_b = sorted(set(b) - set(a))
    if only_a:
        ok = False
        print("MISSING in reconstruction:", only_a)
    if only_b:
        print("EXTRA in reconstruction:", only_b)

    for name in sorted(set(a) & set(b)):
        ca, cb = a[name], b[name]
        sa, sb = strs(ca), strs(cb)
        miss = sa - sb
        extra = sb - sa
        if miss:
            ok = False
            print(f"\n[{name}] string constants missing:")
            for s, c in miss.items():
                print(f"    x{c} {s[:160]!r}")
        if extra:
            print(f"\n[{name}] extra string constants:")
            for s, c in extra.items():
                print(f"    x{c} {s[:160]!r}")
        na, nb = set(ca.co_names), set(cb.co_names)
        if na - nb:
            ok = False
            print(f"[{name}] names missing: {sorted(na - nb)}")
        if nb - na:
            print(f"[{name}] names extra: {sorted(nb - na)}")
        va = ca.co_varnames[:ca.co_argcount]
        vb = cb.co_varnames[:cb.co_argcount]
        if va != vb:
            ok = False
            print(f"[{name}] args differ: orig={va} recon={vb}")
    print("\nRESULT:", "MATCH" if ok else "DIFFERENCES FOUND")
    return 0 if ok else 1


if __name__ == "__main__":
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:  # noqa: BLE001
        pass
    raise SystemExit(main())
