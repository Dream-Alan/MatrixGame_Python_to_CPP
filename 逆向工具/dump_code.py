"""Dump a PyInstaller-marshalled code object (and all nested ones) as readable
bytecode with constants, names, and source line numbers."""
import dis
import io
import marshal
import sys


def dump_code(co, out, indent=0, depth=0):
    pad = "  " * indent
    out.write(f"\n{pad}{'=' * 78}\n")
    out.write(f"{pad}CODE OBJECT: {co.co_qualname}\n")
    out.write(f"{pad}  file={co.co_filename!r}\n")
    out.write(f"{pad}  args={co.co_varnames[:co.co_argcount + co.co_kwonlyargcount]!r} "
              f"posonly={co.co_posonlyargcount} kwonly={co.co_kwonlyargcount}\n")
    out.write(f"{pad}  varnames={co.co_varnames!r}\n")
    out.write(f"{pad}  cellvars={co.co_cellvars!r} freevars={co.co_freevars!r}\n")
    out.write(f"{pad}  stacksize={co.co_stacksize} flags={co.co_flags:#x}\n")
    out.write(f"{pad}  consts:\n")
    for i, k in enumerate(co.co_consts):
        if hasattr(k, "co_code"):
            out.write(f"{pad}    [{i}] <code {k.co_qualname}>\n")
        else:
            out.write(f"{pad}    [{i}] {type(k).__name__} = {k!r}\n")
    out.write(f"{pad}  names={co.co_names!r}\n")
    out.write(f"{pad}  {'-' * 70}\n")
    buf = io.StringIO()
    dis.dis(co, file=buf, depth=0, show_caches=False)
    for line in buf.getvalue().splitlines():
        out.write(f"{pad}{line}\n")
    for k in co.co_consts:
        if hasattr(k, "co_code"):
            dump_code(k, out, indent + 1, depth + 1)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    with open(src, "rb") as fh:
        co = marshal.loads(fh.read())
    with open(dst, "w", encoding="utf-8") as out:
        dump_code(co, out)
    print(f"wrote {dst}")


if __name__ == "__main__":
    main()
