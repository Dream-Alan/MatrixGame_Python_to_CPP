"""第四轮探针：乘除归一化的边界情形。"""
import sys

sys.path.insert(0, r"C:\Users\DREAM\Downloads\C++课程设计\_pylibs")

from sympy import Symbol, sympify  # noqa: E402

a, b, c, d = (Symbol(s) for s in "abcd")
L = {"a": a, "b": b, "c": c, "d": d}


def s(src):
    return str(sympify(src, locals=L))


print("=== 加法的乘除是否分配 ===")
for src in ["(2*a+2*b)/4", "(a+b)/2", "(2*a+2)/(2)", "(a+1)*2/2", "2*(a+1)/2",
            "(2*a*b)/(4*c+4*d)", "(2*a+2*b)/(4*c)", "(a*b+a*c)/(a*d)",
            "(a+1)**2/(a+1)", "(a+1)/((a+1)**2)", "(2*a+2*b)/(2*a+2*b)"]:
    print(f"  {src:26} -> {s(src)}")

print("\n=== 单单项式相除 ===")
for src in ["(2*a*b)/(4*c*d)", "(a*b)/(c*d)", "(-2*a)/(4*b)", "(3*a*b)/(6*a*c)",
            "a/(2*b)", "(-a)/(2*b)", "(2*a)/(b)", "a*b/(2*c*d*e)"]:
    print(f"  {src:22} -> {s(src)}")

print("\n=== 幂 ===")
for src in ["a**2/a", "a/a**2", "a**2/a**3", "(a**2*b)/(a*b**2)", "1/a/a", "a**-2"]:
    print(f"  {src:20} -> {s(src)}")

print("\n=== 分母为多顶式时的符号 ===")
for src in ["1/(1-a)", "1/(-a+1)", "1/(a-1)", "1/(-2*a)", "-1/(2*a)", "1/(2-a)",
            "1/(a-2)", "a/(-a+1)", "1/(-a-b)", "1/(a+b)", "1/(b-a)"]:
    print(f"  {src:16} -> {s(src)}")

print("\n=== 复杂一点的 ===")
for src in ["(a+b)*(c+d)", "(a+b)/(c+d)", "((a+b)*(c+d))/(a+b)",
            "2*(a+b)/(3*(c+d))", "(a+b)/(c+d)/(a+b)"]:
    print(f"  {src:24} -> {s(src)}")
