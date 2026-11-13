"""从 sympy 生成符号运算的对照测试向量。

输出格式（字段之间用 TAB 分隔，表达式内部不会出现 TAB）：
    EXPR<TAB>输入<TAB>sympy 的 str() 结果
    ARITH<TAB>a<TAB>op<TAB>b<TAB>结果
    ZERO<TAB>a<TAB>b<TAB>1/0        （a - b 是否恒等于 0）
    RANK<TAB>行数<TAB>列数<TAB>元素(用 ; 分隔)<TAB>秩
    PARSEFAIL<TAB>输入
"""
import os
import random
import sys

# 依赖真实的 sympy（仅用于生成测试向量，不进入交付物）。
# 若 _pylibs 不存在，先运行：
#     python 逆向工具\fetch_wheels.py sympy
# 它会绕过 pip 的临时目录限制，把 sympy 与 mpmath 解压到 _pylibs\。
ROOT = r"C:\Users\DREAM\Downloads\C++课程设计"
sys.path.insert(0, os.path.join(ROOT, "_pylibs"))

from sympy import Matrix, Symbol, sympify, S  # noqa: E402

a, b, c, d, x, y = (Symbol(s) for s in "abcdxy")
LOCALS = {"a": a, "b": b, "c": c, "d": d, "x": x, "y": y}


def usable(expr):
    """剔除 sympy 能算但本实现刻意不支持的结果（复数无穷 zoo、nan）。

    本项目只依赖有理函数域；随机生成器偶尔会造出 x/0 这类式子，
    sympy 会得到 zoo，而 C++ 侧会明确报错，这属于"设计上不支持"，
    不作为对照用例。
    """
    try:
        return not (expr.has(S.ComplexInfinity) or expr.has(S.NaN))
    except Exception:  # noqa: BLE001
        return False

OUT = os.path.join(ROOT, "cpp", "tests", "expr_vectors.txt")

# 展示形式的固定用例（都是本实现声称与 sympy 一致的形态）
DISPLAY_CASES = [
    "0", "1", "-1", "5", "-7", "1/2", "-3/4", "6/3", "0/5",
    "a", "-a", "a + 1", "1 + a", "2*a + 1", "1 + 2*a", "a - 1", "-a + 1",
    "a + b", "b + a", "-a + b", "b - a", "a - b", "-a - b",
    "a*b", "b*a", "a*b*c", "c*a*b", "2*a*b", "a*b/2", "2*a*b/3", "-3*a*b*c/4",
    "a/2", "-a/2", "a/3 + 1/2", "3*a/2 + 1/2",
    "a**2", "a**3", "a**2*b", "(a*b)**2", "a**1", "a**0", "a**2*a**3",
    "a**2 + a + 1", "a**2 - a + 1", "a**2 + a - 1", "a**2 - 1", "1 - a**2",
    "a**2 + b**3", "a**10 + b**2", "a**2 + b + c**3",
    "a*b + a + b + 1", "x*y + x + y", "a*b*c + a**2", "a**2 + a*b*c",
    "2*a**2*b/3 + a*b**2/6",
    "a/b", "a/b/2", "2*a/b", "a/(2*b)", "-a/(2*b)", "a*b/(2*c*d)",
    "(a+1)/(b+2)", "a/(a+1)", "1/(a+1)", "(2*a+2)/(4*b+4)",
    "a**2/b", "a/b**2", "2*a**2/(3*b)",
    "a/(-b)", "(-a)/b", "a/a", "(a*b)/(a*c)", "(a*b*c)/(a*b)", "(a*b)/(b*a)",
    "(3*a*b)/(6*a*c)", "(2*a*b)/(4*c*d)", "-2*a/(4*b)", "1/(-2*a)",
    "a**2/a", "a/a**2", "a**2/a**3", "(a**2*b)/(a*b**2)",
    "(a+b)/(c+d)", "(a+1)/(a+1)", "(2*a+2*b)/(2*a+2*b)",
    "1/(1-a)", "1/(a-1)", "1/(2-a)", "1/(a-2)", "1/(b-a)", "1/(-a-b)",
    "a/(1-a)", "1/(-a+1)",
]


def s(expr):
    return str(expr)


def rand_expr(rng, depth=0):
    """随机生成一个有理表达式源码"""
    if depth > 2 or rng.random() < 0.35:
        r = rng.random()
        if r < 0.4:
            return str(rng.randint(-4, 4))
        if r < 0.55:
            return f"{rng.randint(-4, 4)}/{rng.randint(1, 4)}"
        return rng.choice("abcdxy")
    r = rng.random()
    if r < 0.30:
        return f"({rand_expr(rng, depth + 1)} + {rand_expr(rng, depth + 1)})"
    if r < 0.55:
        return f"({rand_expr(rng, depth + 1)} - {rand_expr(rng, depth + 1)})"
    if r < 0.85:
        return f"({rand_expr(rng, depth + 1)})*({rand_expr(rng, depth + 1)})"
    # 分母必须是"合法的非零有理表达式"，否则会造出 sympy 的 zoo/nan，
    # 而本实现刻意不支持这类值，不应作为对照用例
    for _ in range(30):
        numerator = rand_expr(rng, depth + 1)
        denominator = rand_expr(rng, depth + 1)
        try:
            dv = sympify(denominator, locals=LOCALS)
        except Exception:  # noqa: BLE001
            continue
        if usable(dv) and dv != 0:
            return f"({numerator})/({denominator})"
    return f"({rand_expr(rng, depth + 1)})*(1)"


def main():
    rng = random.Random(20260621)
    lines = []

    for src in DISPLAY_CASES:
        try:
            value = sympify(src, locals=LOCALS)
        except Exception:  # noqa: BLE001
            continue
        if not usable(value):
            continue
        lines.append(f"EXPR\t{src}\t{s(value)}")

    # 随机算术：a op b
    for _ in range(400):
        sa = rand_expr(rng)
        sb = rand_expr(rng)
        try:
            va = sympify(sa, locals=LOCALS)
            vb = sympify(sb, locals=LOCALS)
        except Exception:  # noqa: BLE001
            continue
        if not (usable(va) and usable(vb)):
            continue
        for op in "+-*/":
            if op == "/" and vb == 0:
                continue
            try:
                if op == "+": r = va + vb
                elif op == "-": r = va - vb
                elif op == "*": r = va * vb
                else: r = va / vb
            except Exception:  # noqa: BLE001
                continue
            if not usable(r):
                continue
            lines.append(f"ARITH\t{sa}\t{op}\t{sb}\t{s(r)}")

    # 等价判定：a - b 是否恒为 0
    for _ in range(200):
        sa = rand_expr(rng)
        try:
            va = sympify(sa, locals=LOCALS)
        except Exception:  # noqa: BLE001
            continue
        if not usable(va):
            continue
        # 造一个恒等的另一半：把它整体乘以 2 再除以 2，或直接复制
        variant = rng.random()
        if variant < 0.5:
            sb = f"({sa})"
        elif variant < 0.75:
            sb = f"0 + ({sa})"
        else:
            sb = "(" + sa + ") + 0*a"
        try:
            vb = sympify(sb, locals=LOCALS)
        except Exception:  # noqa: BLE001
            continue
        if not usable(vb):
            continue
        same = 1 if (va - vb).simplify() == 0 else 0
        lines.append(f"ZERO\t{sa}\t{sb}\t{same}")

    # 秩
    for _ in range(150):
        rows = rng.randint(1, 4)
        cols = rng.randint(1, 4)
        entries = []
        for _i in range(rows):
            for _j in range(cols):
                entries.append(rand_expr(rng, depth=1))
        try:
            parsed = [sympify(e, locals=LOCALS) for e in entries]
            if not all(usable(e) for e in parsed):
                continue
            rank = Matrix(rows, cols, parsed).rank()
        except Exception:  # noqa: BLE001
            continue
        lines.append(f"RANK\t{rows}\t{cols}\t{';'.join(entries)}\t{rank}")

    # 解析失败用例
    for src in ["", "2a", "a b", "2*", "(a+1", "a/0", "sin(x)", "sqrt(2)", "pi", "1.5"]:
        try:
            sympify(src, locals=LOCALS)
            ok = True
        except Exception:  # noqa: BLE001
            ok = False
        if not ok:
            lines.append(f"PARSEFAIL\t{src}")

    with open(OUT, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    print(f"写出 {len(lines)} 条向量 -> {OUT}")


if __name__ == "__main__":
    main()
