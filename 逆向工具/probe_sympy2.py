"""第二轮探针：项排序规则与分式归一化规则。"""
import sys

sys.path.insert(0, r"C:\Users\DREAM\Downloads\C++课程设计\_pylibs")

from sympy import Symbol, sympify  # noqa: E402

a, b, c, x, y, z = (Symbol(s) for s in "abcxyz")
L = {"a": a, "b": b, "c": c, "x": x, "y": y, "z": z}


def s(src):
    return str(sympify(src, locals=L))


print("=== 项排序：总次数优先 还是 纯字典序？ ===")
for src in ["a**2 + b**3", "b**3 + a**2", "a**3 + a**2*b", "a**2*b + a**3",
            "a*b**2 + a**2*b", "a + b**2", "b**2 + a", "x**2 + y", "a**2 + b + c**3",
            "a*b*c + a**2", "a**2 + a*b*c", "1 + a**2 + a"]:
    print(f"  {src:22} -> {s(src)}")

print("\n=== 分式归一化 ===")
for src in ["(2*a*b)/(4*c)", "(2*a+2)/(4*b+4)", "1/(-a+1)", "1/(1-a)",
            "(a*b)/(a*c)", "(a*b)/(b*a)", "(-2*a)/(4*b)", "(a+1)/(a+1)",
            "(a*b)/(c*d)", "2/4", "a/a", "(a*b*c)/(a*b)", "-1/(a)", "1/(-2*a)",
            "(3*a*b)/(6*a*c)", "(-a-b)/(a+b)"]:
    print(f"  {src:20} -> {s(src)}")

print("\n=== 多次项排序（混合次数）===")
for src in ["a**2 + b**3 + c", "c + b**3 + a**2", "a**10 + b**2", "b**2 + a**10"]:
    print(f"  {src:22} -> {s(src)}")

print("\n=== 系数与单项式 ===")
for src in ["(1/2)*a*b", "(2/3)*a", "(-1/2)*a", "(1/2)", "(-3/4)*a*b*c",
            "a*(1/2)", "(2*a)/3", "2*a/3", "-2*a/3", "(-2/3)"]:
    print(f"  {src:20} -> {s(src)}")

print("\n=== 幂与乘号省略 ===")
for src in ["a**2*b**3", "a**1", "a**0", "1*a", "0*a", "a*(b*c)", "(a*b)*c",
            "a**2*a**3", "a**2/a", "a/a**2"]:
    print(f"  {src:16} -> {s(src)}")
