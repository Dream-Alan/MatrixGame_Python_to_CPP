"""Verify _reconstructed/matrix1.py against _tools/matrix1_disasm.txt.

Checks per code object (matched by qualname):
  * non-int constants (str/float/None/bool/tuple) -- exact multiset
  * co_names / co_varnames / arg names
  * the set of source line numbers that carry instructions
Note: the disassembly comes from CPython 3.14, the verification interpreter is
3.12, so small ints live in co_consts here but are LOAD_SMALL_INT there, and the
class body gains 3.14-only names (__firstlineno__, ...).  Those are whitelisted.
"""
import ast
import io
import re
import sys
from collections import Counter

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

DISASM = r"C:\Users\DREAM\Downloads\C++课程设计\_tools\matrix1_disasm.txt"
RECON = r"C:\Users\DREAM\Downloads\C++课程设计\_reconstructed\matrix1.py"

INSTR = re.compile(r"^\s*(\d+|--)\s+([A-Z_][A-Z0-9_]*)\s*(.*)$")


def parse(path):
    code = {}
    cur = None
    section = None
    for raw in open(path, encoding="utf-8"):
        line = raw.rstrip("\n")
        if "CODE OBJECT: " in line:
            cur = line.split("CODE OBJECT: ")[1].strip()
            code[cur] = {"consts": {}, "names": None, "varnames": None,
                         "args": None, "cellvars": None, "freevars": None,
                         "lines": [], "ops": []}
            section = None
            continue
        if cur is None:
            continue
        d = code[cur]
        s = line.strip()
        if s.startswith("args="):
            d["args"] = ast.literal_eval(s.split("args=", 1)[1].split(" posonly")[0])
            continue
        if s.startswith("varnames="):
            d["varnames"] = ast.literal_eval(s.split("varnames=", 1)[1])
            continue
        if s.startswith("cellvars="):
            d["cellvars"] = ast.literal_eval(s.split("cellvars=", 1)[1].split(" freevars=")[0])
            d["freevars"] = ast.literal_eval(s.split("freevars=", 1)[1])
            continue
        if s.startswith("consts:"):
            section = "consts"
            continue
        if s.startswith("names="):
            d["names"] = ast.literal_eval(s.split("names=", 1)[1])
            section = "names"
            continue
        if s.startswith("---"):
            section = "code"
            continue
        if section == "consts":
            m = re.match(r"^\[(\d+)\] (\w+) = (.*)$", s)
            if m:
                d["consts"][int(m.group(1))] = (m.group(2), m.group(3))
            elif s.startswith("[") and "<code " in s:
                d["consts"][int(s[1:s.index("]")])] = ("code", s)
            continue
        if section == "code":
            m = INSTR.match(line)
            if m:
                if m.group(1) != "--":
                    d["lines"].append(int(m.group(1)))
                d["ops"].append(m.group(2))
    return code


def walk(co, acc):
    acc[co.co_qualname] = co
    for k in co.co_consts:
        if hasattr(k, "co_code"):
            walk(k, acc)
    return acc


def norm(q):
    return q.split(".", 1)[1] if q.startswith("<module>.") else q


CLASS_314_ONLY = {"__firstlineno__", "__static_attributes__", "__classdictcell__"}
# 3.14-only artifact: the tuple stored in __static_attributes__ by the class body
STATIC_ATTRS = ('back_button', 'current_row', 'help_button', 'history', 'last_op_factor',
                'last_op_row', 'last_op_type', 'last_row', 'master', 'matrix', 'matrix_frame',
                'n', 'redo_stack', 'reset_button')


def val(t, r):
    """Normalise a constant entry from the dump to a comparable value."""
    if t in ("int", "bool", "NoneType", "str", "float", "tuple"):
        return (t, ast.literal_eval(r))
    return (t, r)


def main():
    orig = parse(DISASM)
    src = open(RECON, encoding="utf-8").read()
    recon = walk(compile(src, "matrix1.py", "exec"), {})
    recon = {norm(k): v for k, v in recon.items()}

    problems = 0
    for q, d in orig.items():
        if q == "<module>":
            key = "<module>"
        else:
            key = q
        if key not in recon:
            print(f"[MISSING] {key}")
            problems += 1
            continue
        co = recon[key]
        # ---- constants (skip ints: LOAD_SMALL_INT in 3.14) ----
        want = Counter()
        for i, (t, r) in d["consts"].items():
            if t in ("code", "int"):
                continue
            v = val(t, r)
            if key == "LinearAlgebraGame" and v == ("tuple", STATIC_ATTRS):
                continue  # 3.14 __static_attributes__ artifact
            want[v] += 1
        got = Counter()
        for k in co.co_consts:
            if hasattr(k, "co_code") or isinstance(k, int) and not isinstance(k, bool):
                continue
            if "<lambda>" in key and k is None:
                continue  # 3.14 keeps no docstring slot for lambdas
            got[(type(k).__name__, k)] += 1
        miss, extra = want - got, got - want
        if miss:
            problems += 1
            print(f"[{key}] consts MISSING: {list(miss.elements())}")
        if extra:
            problems += 1
            print(f"[{key}] consts EXTRA:   {list(extra.elements())}")
        # ---- names ----
        if d["names"] is not None:
            na, nb = list(d["names"]), list(co.co_names)
            if key == "LinearAlgebraGame":
                # 3.14 emits these compiler-generated names in the class body
                na = [n for n in na if n not in CLASS_314_ONLY]
                nb = [n for n in nb if n not in CLASS_314_ONLY]
            if na != nb:
                problems += 1
                print(f"[{key}] names differ:\n   orig={na}\n   recon={nb}")
        # ---- varnames / args ----
        if d["varnames"] is not None and list(d["varnames"]) != list(co.co_varnames):
            problems += 1
            print(f"[{key}] varnames differ: orig={d['varnames']} recon={co.co_varnames}")
        if d["args"] is not None and list(d["args"]) != list(co.co_varnames[:co.co_argcount]):
            problems += 1
            print(f"[{key}] args differ: orig={d['args']} recon={co.co_varnames[:co.co_argcount]}")
        # ---- line numbers carrying instructions ----
        la = sorted(set(d["lines"]) - {0})
        lb = sorted({i.positions.lineno for i in __import__("dis").get_instructions(co)
                     if i.positions and i.positions.lineno} - {0})
        if la != lb:
            problems += 1
            print(f"[{key}] lines differ:\n   only orig ={sorted(set(la)-set(lb))}"
                  f"\n   only recon={sorted(set(lb)-set(la))}")
    extra_keys = sorted(set(recon) - set(orig))
    if extra_keys:
        print("EXTRA code objects in reconstruction:", extra_keys)
    print("\nRESULT:", "MATCH" if problems == 0 else f"{problems} problem(s)")
    return 0 if problems == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
