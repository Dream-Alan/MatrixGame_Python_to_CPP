# common.py —— 线性代数公共工具模块（由字节码逆向还原）
#
# 行号尽量与原始字节码中记录的行号保持一致，便于与反汇编对照。
#
# 本模块提供三种游戏模式共用的精确有理数矩阵工具：
#   * create_identity(n)             生成 n 阶单位矩阵
#   * is_identity(mat)               判断是否为单位矩阵
#   * is_invertible(mat)             高斯消元判可逆
#   * generate_invertible_matrix(n)  随机生成元素在 -3..3 的可逆整数矩阵
#   * matrices_equal(a, b)           矩阵逐元素相等
#   * swap_rows / row_add / row_sub / row_scale / row_divide / row_negate
#                                    六种初等行变换（原地修改）
#
# 所有元素都是 fractions.Fraction，保证运算过程中不出现浮点误差。

import random
from fractions import Fraction


def create_identity(n):
    """生成 n 阶单位矩阵"""
    return [[Fraction(1) if i == j else Fraction(0) for j in range(n)]
            for i in range(n)]


def is_identity(mat):
    """判断矩阵是否为单位矩阵"""
    n = len(mat)
    for i in range(n):
        for j in range(n):
            if i == j:
                if mat[i][j] != 1:
                    return False
            else:
                if mat[i][j] != 0:
                    return False
    return True


def is_invertible(mat):
    """判断矩阵是否可逆（高斯消元，检查秩）"""
    n = len(mat)
    a = [row[:] for row in mat]
    for col in range(n):
        pivot = -1
        for row in range(col, n):
            if a[row][col] != 0:
                pivot = row
                break
        if pivot == -1:
            return False
        a[col], a[pivot] = a[pivot], a[col]
        for row in range(col + 1, n):
            factor = a[row][col] / a[col][col]
            for k in range(col, n):
                a[row][k] -= factor * a[col][k]
    return True


def generate_invertible_matrix(n):
    """生成 n×n 可逆整数矩阵（元素范围 -3..3），若不可逆则重试"""
    while True:
        mat = [[Fraction(random.randint(-3, 3)) for _ in range(n)]
               for _ in range(n)]
        if is_invertible(mat):
            return mat


def matrices_equal(mat1, mat2):
    """判断两个矩阵是否相等"""
    n = len(mat1)
    for i in range(n):
        for j in range(n):
            if mat1[i][j] != mat2[i][j]:
                return False
    return True


def swap_rows(mat, i, j):
    """交换矩阵的两行"""
    mat[i], mat[j] = mat[j], mat[i]


def row_add(mat, target, src, factor=1):
    """目标行 += factor * 源行"""
    n = len(mat)
    for k in range(n):
        mat[target][k] += factor * mat[src][k]


def row_sub(mat, target, src, factor=1):
    """目标行 -= factor * 源行"""
    n = len(mat)
    for k in range(n):
        mat[target][k] -= factor * mat[src][k]


def row_scale(mat, row, factor):
    """行乘以 factor"""
    n = len(mat)
    for k in range(n):
        mat[row][k] *= factor


def row_divide(mat, row, divisor):
    """行除以 divisor"""
    n = len(mat)
    for k in range(n):
        mat[row][k] /= divisor


def row_negate(mat, row):
    """行取负"""
    n = len(mat)
    for k in range(n):
        mat[row][k] = -mat[row][k]
