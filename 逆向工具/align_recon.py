"""Align the reconstruction's code-object first line numbers with the original.

Inserts blank/comment padding lines just before each measured def so that
co_firstlineno matches the original dump, then reports remaining gaps between
each def and its first executable statement.
"""
import dis
import io
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

RECON = r"C:\Users\DREAM\Downloads\C++课程设计\_reconstructed\matrix2.py"

TARGET = {
    "LinearAlgebraGame": 21,
    "LinearAlgebraGame.__init__": 22,
    "LinearAlgebraGame.adjust_window_size": 91,
    "LinearAlgebraGame.new_game": 113,
    "LinearAlgebraGame.reset_target": 129,
    "LinearAlgebraGame.reset_current": 139,
    "LinearAlgebraGame.check_win": 149,
    "LinearAlgebraGame.swap_rows": 157,
    "LinearAlgebraGame.row_add": 160,
    "LinearAlgebraGame.row_sub": 163,
    "LinearAlgebraGame.row_scale": 166,
    "LinearAlgebraGame.row_divide": 169,
    "LinearAlgebraGame.row_negate": 172,
    "LinearAlgebraGame.reset_a_d_record": 176,
    "LinearAlgebraGame.handle_a_key": 181,
    "LinearAlgebraGame.handle_d_key": 199,
    "LinearAlgebraGame.handle_f_key": 217,
    "LinearAlgebraGame.save_state": 227,
    "LinearAlgebraGame.undo": 233,
    "LinearAlgebraGame.redo": 240,
    "LinearAlgebraGame.on_key_press": 248,
    "LinearAlgebraGame.move_up": 279,
    "LinearAlgebraGame.move_down": 289,
    "LinearAlgebraGame.swap_with_last": 299,
    "LinearAlgebraGame.subtract_last": 311,
    "LinearAlgebraGame.add_last": 320,
    "LinearAlgebraGame.select_row": 329,
    "LinearAlgebraGame.display_matrix": 341,
    "LinearAlgebraGame.display_matrix.<locals>.<lambda>": 359,
    "LinearAlgebraGame.refresh_display": 365,
    "LinearAlgebraGame.back_to_main": 376,
    "LinearAlgebraGame.open_help": 380,
}

# first executable statement line, per original dump
FIRST_STMT = {
    "LinearAlgebraGame.__init__": 27,
    "LinearAlgebraGame.adjust_window_size": 94,
    "LinearAlgebraGame.new_game": 115,
    "LinearAlgebraGame.reset_target": 131,
    "LinearAlgebraGame.reset_current": 141,
    "LinearAlgebraGame.check_win": 151,
    "LinearAlgebraGame.swap_rows": 158,
    "LinearAlgebraGame.row_add": 161,
    "LinearAlgebraGame.row_sub": 164,
    "LinearAlgebraGame.row_scale": 167,
    "LinearAlgebraGame.row_divide": 170,
    "LinearAlgebraGame.row_negate": 173,
    "LinearAlgebraGame.reset_a_d_record": 177,
    "LinearAlgebraGame.handle_a_key": 182,
    "LinearAlgebraGame.handle_d_key": 200,
    "LinearAlgebraGame.handle_f_key": 218,
    "LinearAlgebraGame.save_state": 228,
    "LinearAlgebraGame.undo": 234,
    "LinearAlgebraGame.redo": 241,
    "LinearAlgebraGame.on_key_press": 249,
    "LinearAlgebraGame.move_up": 280,
    "LinearAlgebraGame.move_down": 290,
    "LinearAlgebraGame.swap_with_last": 300,
    "LinearAlgebraGame.subtract_last": 312,
    "LinearAlgebraGame.add_last": 321,
    "LinearAlgebraGame.select_row": 330,
    "LinearAlgebraGame.display_matrix": 342,
    "LinearAlgebraGame.refresh_display": 366,
    "LinearAlgebraGame.back_to_main": 377,
    "LinearAlgebraGame.open_help": 381,
}


def measure(src):
    co = compile(src, "matrix2.py", "exec")
    out = {}

    def walk(c):
        out[c.co_qualname] = c.co_firstlineno
        for k in c.co_consts:
            if hasattr(k, "co_code"):
                walk(k)

    walk(co)
    return out


def first_stmt_line(src, qualname):
    """Line of the first instruction that is not RESUME/MAKE_CELL/RETURN of def."""
    co = compile(src, "matrix2.py", "exec")

    def find(c):
        if c.co_qualname == qualname:
            return c
        for k in c.co_consts:
            if hasattr(k, "co_code"):
                r = find(k)
                if r is not None:
                    return r
        return None

    target = find(co)
    buf = io.StringIO()
    dis.dis(target, file=buf, depth=0, show_caches=False)
    for line in buf.getvalue().splitlines():
        m = re.match(r"^\s*(\d+)\s+([A-Z][A-Z0-9_]*)", line)
        if m and m.group(2) not in ("RESUME", "MAKE_CELL", "COPY_FREE_VARS"):
            return int(m.group(1))
    return None


def main():
    src = open(RECON, encoding="utf-8").read()
    for _ in range(200):
        lines = src.split("\n")
        cur = measure(src)
        # find first mismatch
        target = None
        for name in sorted(TARGET, key=lambda n: TARGET[n]):
            if name not in cur:
                print("MISSING", name)
                return
            if cur[name] != TARGET[name]:
                target = name
                break
        if target is None:
            break
        want = TARGET[target]
        # locate the def/class line for `target`
        simple = target.split(".")[-1]
        if target == "LinearAlgebraGame":
            pat = re.compile(r"^class LinearAlgebraGame")
        else:
            pat = re.compile(r"^(\s*)def " + re.escape(simple) + r"\(")
        idx = None
        for i, ln in enumerate(lines):
            if pat.match(ln):
                idx = i
                break
        if idx is None:
            print("cannot locate", target)
            return
        have = cur[target]
        delta = want - have
        if delta > 0:
            indent = re.match(r"^(\s*)", lines[idx]).group(1)
            pad = [indent + "#"] * delta
            lines[idx:idx] = pad
        elif delta < 0:
            # remove preceding blank/comment-only lines
            need = -delta
            j = idx - 1
            removed = 0
            while removed < need and j >= 0:
                s = lines[j].strip()
                if s == "" or s.startswith("#"):
                    del lines[j]
                    removed += 1
                    j -= 1
                else:
                    break
            if removed != need:
                print(f"WARN: could not shrink {target} by {need} (removed {removed})")
                return
        src = "\n".join(lines)

    open(RECON, "w", encoding="utf-8", newline="\n").write(src)
    cur = measure(src)
    print("== def line check ==")
    bad = 0
    for name in sorted(TARGET, key=lambda n: TARGET[n]):
        got = cur.get(name)
        flag = "ok " if got == TARGET[name] else "BAD"
        if got != TARGET[name]:
            bad += 1
        print(f"  {flag} {name:<50} want={TARGET[name]:>4} got={got}")
    print("== first statement line check ==")
    for name, want in FIRST_STMT.items():
        got = first_stmt_line(src, name)
        flag = "ok " if got == want else "BAD"
        if got != want:
            bad += 1
        print(f"  {flag} {name:<50} want={want:>4} got={got}")
    print("total lines:", len(src.split("\n")))
    print("bad:", bad)


if __name__ == "__main__":
    main()
