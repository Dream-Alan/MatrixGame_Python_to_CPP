"""探明 sympy 的显示与解析规则，作为 C++ 符号运算实现的对照依据。"""
import sys

sys.path.insert(0, r"C:\Users\DREAM\Downloads\C++课程设计\_pylibs")

from sympy import Integer, Rational, Symbol, sympify, simplify, Matrix, srepr  # noqa: E402

a, b, c, x, y = Symbol('a'), Symbol('b'), Symbol('c'), Symbol('x'), Symbol('y')

print("=== 1. str() 的项排序 ===")
cases = [
    "1 + a",
    "a + 1",
    "2*a + 1",
    "1 + 2*a",
    "a + b",
    "b + a",
    "a*b + a + b + 1",
    "a**2 + a + 1",
    "a**2 + a*b + b**2",
    "2*a*b/3",
    "a/2",
    "-a/2",
    "3*a/2 + 1/2",
    "a*b*c",
    "c*a*b",
    "x*y + x + y",
    "-a - b",
    "a - b",
    "2*a**2*b/3 + a*b**2/6",
    "(a+1)/(b+2)",
    "a/(a+1)",
    "1/(a+1)",
    "(2*a+2)/(4*b+4)",
    "a**2 - b**2",
    "(a+b)*(a-b)",
    "2**3",
    "a**0",
    "(a**2)**3",
    "a**-1",
    "a**2*b**2",
    "-1",
    "0",
    "5",
    "1/3",
    "-2/3",
]
for src in cases:
    v = sympify(src, locals={"a": a, "b": b, "c": c, "x": x, "y": y})
    print(f"  {src!r:28} -> {str(v)!r}")

print("\n=== 2. 有理数打印 ===")
for v in [Integer(5), Rational(1, 2), Rational(-3, 4), Rational(6, 3), Rational(0, 5)]:
    print(f"  {v!r:24} -> str={str(v)!r}  p={v.p} q={v.q} is_Integer={v.is_Integer} is_Rational={v.is_Rational}")

print("\n=== 3. 与符号相乘的有理数 ===")
for v in [Rational(1, 2) * a, Rational(-1, 2) * a, Rational(2, 3) * a * b,
          Rational(3, 2) * a + Rational(1, 2), a / 2, -a / 2, (2 * a) / 3]:
    print(f"  -> {str(v)!r}")

print("\n=== 4. 幂的打印 ===")
for v in [a ** 2, a ** 3, a ** 2 * b, (a * b) ** 2, a ** 1, a ** -1, a ** 0]:
    print(f"  -> {str(v)!r}")

print("\n=== 5. parse 行为（sympify）===")
tests = ["2", "-3", "-3/4", "3/2", "2*a+1", "a", "-b/3", "  a + 1 ", "a*b",
         "a**2", "a^2", "2a", "a b", "", "abc", "x1", "1.5", "sqrt(2)", "pi",
         "sin(x)", "2*", "(a+1", "a/0"]
for src in tests:
    try:
        v = sympify(src, locals={})
        print(f"  {src!r:12} -> {str(v)!r:20} is_Integer={v.is_Integer} is_Rational={v.is_Rational} free={sorted(str(s) for s in v.free_symbols)}")
    except Exception as e:  # noqa: BLE001
        print(f"  {src!r:12} -> EXC {type(e).__name__}: {str(e)[:60]}")

print("\n=== 6. rank / is_invertible ===")
mats = [
    [[Integer(1), Integer(2)], [Integer(3), Integer(4)]],
    [[Integer(1), Integer(2)], [Integer(2), Integer(4)]],
    [[a, b], [Integer(1), Integer(2)]],
    [[a, a], [Integer(1), Integer(1)]],
    [[a, b], [a, b]],
    [[a, Integer(0)], [Integer(0), b]],
    [[a + 1, a], [a, a - 1]],
    [[Integer(0), Integer(0)], [Integer(0), Integer(0)]],
]
for m in mats:
    M = Matrix(m)
    print(f"  {str(M).replace(chr(10), ' ; '):40} rank={M.rank()}")

print("\n=== 7. simplify 的零判定 ===")
pairs = [
    ("a + 1", "a + 1"),
    ("(a+1)**2", "a**2 + 2*a + 1"),
    ("(a+b)*(a-b)", "a**2 - b**2"),
    ("a/2", "a*1/2"),
    ("2*a/4", "a/2"),
]
for p, q in pairs:
    P = sympify(p, locals={"a": a, "b": b})
    Q = sympify(q, locals={"a": a, "b": b})
    print(f"  simplify({p} - {q}) = {simplify(P - Q)}  -> equal={simplify(P - Q) == 0}")

print("\n=== 8. 分母归一 ===")
for src in ["(2*a+2)/(4*b+4)", "(a*b)/(a*c)", "(-a)/b", "a/(-b)", "2*a/4"]:
    v = sympify(src, locals={"a": a, "b": b, "c": c})
    print(f"  {src!r:20} -> {str(v)!r:16} = {v!r}")
