"""Extract modules from a PyInstaller PYZ (ZlibArchive).

Format (PyInstaller 6.x):
  "PYZ\\0" | PYTHON_MAGIC_NUMBER(4) | struct('!i') toc_offset
  at toc_offset: marshal.dumps({name: (typecode, offset, length)})
  each entry: zlib-compressed payload at `offset`, `length` bytes;
              for MODULE/PKG entries the payload is a marshalled code object.
"""
import marshal
import os
import struct
import sys
import zlib


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:  # noqa: BLE001
        pass
    src, outdir = sys.argv[1], sys.argv[2]
    data = open(src, "rb").read()
    assert data[:4] == b"PYZ\0", data[:4]
    (toc_offset,) = struct.unpack("!i", data[8:12])
    toc = dict(marshal.loads(data[toc_offset:]))
    print(f"toc_offset={toc_offset} entries={len(toc)}")
    os.makedirs(outdir, exist_ok=True)
    for name, entry in sorted(toc.items()):
        typecode, offset, length = entry
        raw = zlib.decompress(data[offset:offset + length])
        target = os.path.join(outdir, name)  # dots are legal in Windows filenames
        with open(target, "wb") as fh:
            fh.write(raw)
        print(f"  {name} type={typecode} {length} -> {len(raw)}")


if __name__ == "__main__":
    main()
