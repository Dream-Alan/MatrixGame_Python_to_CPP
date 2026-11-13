"""Minimal PyInstaller onefile CArchive extractor (no external deps).

Parses the PyInstaller archive cookie at EOF, reads the TOC, and writes
every embedded entry out to a target directory.
"""
import os
import struct
import sys
import zlib

MAGIC = b"MEI\014\013\012\013\016"


def find_cookie(data: bytes):
    """Return offset of the archive cookie, or None."""
    # Cookie lives in the last 4096 bytes for onefile builds.
    start = max(0, len(data) - 4096)
    idx = data.rfind(MAGIC, start)
    if idx < 0:
        idx = data.rfind(MAGIC)
    return idx if idx >= 0 else None


class ArchiveEntry:
    __slots__ = ("name", "pos", "cmprsd_len", "uncmprsd_len", "cflag", "typ", "data")

    def __init__(self, name, pos, cmprsd_len, uncmprsd_len, cflag, typ):
        self.name = name
        self.pos = pos
        self.cmprsd_len = cmprsd_len
        self.uncmprsd_len = uncmprsd_len
        self.cflag = cflag
        self.typ = typ
        self.data = None


def parse_toc(data: bytes, cookie_off: int):
    magic = data[cookie_off:cookie_off + 8]
    assert magic == MAGIC, "bad magic"
    (pkg_len, toc_pos, toc_len, pyvers) = struct.unpack(
        "!iiii", data[cookie_off + 8:cookie_off + 24]
    )
    pylibname = data[cookie_off + 24:cookie_off + 88].split(b"\0")[0].decode("utf-8", "replace")
    # Entry positions are relative to the start of the package, which begins
    # `pkg_len` bytes before the cookie.
    base = cookie_off + 88 - pkg_len

    entries = []
    p = base + toc_pos
    end = p + toc_len
    while p < end:
        (entry_len,) = struct.unpack("!i", data[p:p + 4])
        body = data[p:p + entry_len]
        p += entry_len
        # body layout: entry_length(4) pos(4) cmprsd(4) uncmprsd(4) cflag(1) typ(1) name(pad)
        (epos, clen, ulen, cflag, typ) = struct.unpack("!IIIBB", body[4:18])
        name = body[18:entry_len].rstrip(b"\0").decode("utf-8", "replace")
        entries.append(ArchiveEntry(name, epos, clen, ulen, cflag, typ))
    return entries, base, pyvers, pylibname, pkg_len


def extract_entry(data: bytes, base: int, e: ArchiveEntry):
    raw = data[base + e.pos: base + e.pos + e.cmprsd_len]
    if e.cflag:
        return zlib.decompress(raw)
    return raw


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:  # noqa: BLE001
        pass
    src = sys.argv[1]
    outdir = sys.argv[2]
    with open(src, "rb") as fh:
        data = fh.read()

    off = find_cookie(data)
    if off is None:
        print("No PyInstaller cookie found.")
        return 1
    print(f"cookie at 0x{off:x} ({off})")
    entries, base, pyvers, pylibname, pkg_len = parse_toc(data, off)
    print(f"pyvers={pyvers} pylibname={pylibname!r} entries={len(entries)} base=0x{base:x}")

    os.makedirs(outdir, exist_ok=True)
    for e in entries:
        target = os.path.join(outdir, e.name.replace("/", os.sep))
        os.makedirs(os.path.dirname(target) or outdir, exist_ok=True)
        try:
            payload = extract_entry(data, base, e)
        except Exception as exc:  # noqa: BLE001
            print(f"  !! {e.name}: {exc}")
            continue
        with open(target, "wb") as fh:
            fh.write(payload)
        print(f"  {e.name}  type={e.typ} cflag={e.cflag} {e.uncmprsd_len} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
