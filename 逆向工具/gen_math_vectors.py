"""生成数学内核的对照测试向量。

参照实现是 Python原版源码/common.py（v1.4） —— 它已经验证为与原 exe 中的字节码逐条
指令完全一致，因此可以作为「事实标准」。生成的文件由 cpp/tests/test_math.cpp
读取并回放，从而证明 C++ 版 Fraction / Matrix 的行为与 Python 版完全等价。
"""
import random
import sys

sys.path.insert(0, r"C:\Users\DREAM\Downloads\C++课程设计\Python原版源码")
import common  # noqa: E402
from fractions import Fraction  # noqa: E402

OUT = r"C:\Users\DREAM\Downloads\C++课程设计\cpp\tests\math_vectors.txt"


def fmt(f):
    return f"{f.numerator}/{f.denominator}"


def fmt_mat(m):
    return " ".join(fmt(x) for row in m for x in row)


def main():
    rng = random.Random(20240607)
    lines = []

    # ---- 第一部分：Fraction 四则运算 -------------------------------------
    lines.append("# FRACTION <a.num> <a.den> <op> <b.num> <b.den> <r.num> <r.den>")
    for _ in range(400):
        an, ad = rng.randint(-12, 12), rng.randint(1, 9)
        bn, bd = rng.randint(-12, 12), rng.randint(1, 9)
        a, b = Fraction(an, ad), Fraction(bn, bd)
        for op, res in (("+", a + b), ("-", a - b), ("*", a * b)):
            lines.append(f"FRACTION {fmt(a)} {op} {fmt(b)} {fmt(res)}")
        if b != 0:
            lines.append(f"FRACTION {fmt(a)} / {fmt(b)} {fmt(a / b)}")
        for op, res in (("<", a < b), ("<=", a <= b), ("==", a == b), ("!=", a != b)):
            lines.append(f"COMPARE {fmt(a)} {op} {fmt(b)} {1 if res else 0}")

    # ---- 第二部分：矩阵初等行变换 ----------------------------------------
    # 行格式：MATRIX <n> <init n*n> <result n*n> <inv> <ident> <opcount> <ops>
    # 每个 op 形如 "swap_rows,1,2"，多个 op 用 '|' 分隔（字段内不含空格）。
    ops = [
        "swap_rows", "row_add", "row_sub", "row_scale", "row_divide", "row_negate",
    ]

    lines.append("# MATRIX <n> <init n*n> <result n*n> <inv> <ident> <opcount> <ops>")
    for _ in range(160):
        n = rng.randint(1, 6)
        src = [[Fraction(rng.randint(-4, 4)) for _ in range(n)] for _ in range(n)]
        mat = [row[:] for row in src]
        recorded = []
        for _ in range(rng.randint(1, 8)):
            name = ops[rng.randrange(len(ops))]
            if name == "swap_rows":
                i, j = rng.randrange(n), rng.randrange(n)
                common.swap_rows(mat, i, j)
                recorded.append(f"{name},{i},{j}")
            elif name in ("row_add", "row_sub"):
                t, s, f = rng.randrange(n), rng.randrange(n), Fraction(rng.randint(-3, 3))
                if name == "row_add":
                    common.row_add(mat, t, s, f)
                else:
                    common.row_sub(mat, t, s, f)
                recorded.append(f"{name},{t},{s},{fmt(f)}")
            elif name == "row_scale":
                rw, f = rng.randrange(n), Fraction(rng.randint(-3, 3), rng.randint(1, 3))
                common.row_scale(mat, rw, f)
                recorded.append(f"{name},{rw},{fmt(f)}")
            elif name == "row_divide":
                rw, d = rng.randrange(n), Fraction(rng.randint(1, 4))
                common.row_divide(mat, rw, d)
                recorded.append(f"{name},{rw},{fmt(d)}")
            else:
                rw = rng.randrange(n)
                common.row_negate(mat, rw)
                recorded.append(f"{name},{rw}")

        lines.append("MATRIX {} {} {} {} {} {} {}".format(
            n, fmt_mat(src), fmt_mat(mat),
            "1" if common.is_invertible(src) else "0",
            "1" if common.is_identity(mat) else "0",
            len(recorded), "|".join(recorded)))

    # ---- 第三部分：单位矩阵与相等判断 ------------------------------------
    lines.append("# EQUAL <n> <m1 n*n> <m2 n*n> <result>")
    for _ in range(60):
        n = rng.randint(1, 5)
        a = [[Fraction(rng.randint(-2, 2)) for _ in range(n)] for _ in range(n)]
        b = [row[:] for row in a]
        if rng.random() < 0.5:
            b[rng.randrange(n)][rng.randrange(n)] += Fraction(1)
        lines.append(f"EQUAL {n} {fmt_mat(a)} {fmt_mat(b)} {1 if common.matrices_equal(a, b) else 0}")

    with open(OUT, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    print(f"wrote {len(lines)} lines -> {OUT}")


if __name__ == "__main__":
    main()
