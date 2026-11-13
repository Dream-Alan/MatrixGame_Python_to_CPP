"""第三轮探针：正负项在 Add 中的排列顺序。"""
import sys

sys.path.insert(0, r"C:\Users\DREAM\Downloads\C++课程设计\_pylibs")

from sympy import Symbol, sympify, default_sort_key  # noqa: E402

a, b, c = (Symbol(s) for s in "abc")
L = {"a": a, "b": b, "c": c}


def s(src):
    return str(sympify(src, locals=L))


print("=== Add 的项顺序 ===")
for src in ["a + 1", "1 + a", "-a + 1", "1 - a", "a - 1", "-a - 1",
            "a + b", "-a + b", "a - b", "-a - b", "b - a",
            "a**2 - 1", "1 - a**2", "-a**2 + 1",
            "a - 2*b", "2*b - a", "-a + 2*b", "2*b + a",
            "a*b - 1", "1 - a*b",
            "a**2 + a + 1", "-a**2 + a + 1", "a**2 - a + 1", "a**2 + a - 1",
            "1 - a + a**2"]:
    v = sympify(src, locals=L)
    args = list(v.args) if v.is_Add else [v]
    print(f"  {src:16} -> {s(src):20} args={[str(t) for t in args]}")

print("\n=== default_sort_key 顺序 ===")
for t in [sympify("1", locals=L), sympify("a", locals=L), sympify("-a", locals=L),
          sympify("2*a", locals=L), sympify("a*b", locals=L), sympify("a**2", locals=L),
          sympify("b", locals=L), sympify("-1", locals=L)]:
    print(f"  {str(t):8} key={default_sort_key(t)}")
