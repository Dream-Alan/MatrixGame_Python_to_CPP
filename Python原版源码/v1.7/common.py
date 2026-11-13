# common.py
# 线性代数小游戏 - 公共工具函数与基类 (v1.7)
# 提供矩阵生成、行变换、可逆性判断、窗口尺寸计算，以及游戏基类。
# author: hhjjyy
# version: 1.7
# date: 2026-06-21
# license: MIT
# requires: Python 3.6+, fractions, tkinter, sympy, help_texts

import random
import copy
import tkinter as tk
from tkinter import messagebox, Toplevel

from sympy import Integer, Rational, Symbol, simplify, sympify, Matrix as SymMatrix

from help_texts import show_help


# ---------- 符号运算兼容层 ----------
def fmt(val):
    """将 sympy 数值格式化为显示字符串（支持整数、分数、符号表达式）"""
    if val.is_Integer:
        return str(val.p)
    if val.is_Rational:
        if val.q == 1:
            return str(val.p)
        return f"{val.p}/{val.q}"
    # 对于符号表达式，转为字符串
    return str(val)


def parse_expr(expr_str, variables=None):
    """解析数学表达式字符串为 sympy 对象。
    expr_str: 如 "2", "-3/4", "x+1", "2*a-b/3"
    variables: 可选，允许的符号名字典 {"a": Symbol('a'), ...}
    返回 sympy 表达式。
    """
    expr_str = expr_str.strip()
    if not expr_str:
        raise ValueError("表达式不能为空")
    # 使用 sympify 解析，传入已知符号
    local_dict = {}
    if variables:
        local_dict.update(variables)
    try:
        result = sympify(expr_str, locals=local_dict)
        # 对于纯数值结果，确保是 Integer 或 Rational 类型
        if result.is_Integer:
            return Integer(result)
        if result.is_Rational:
            return Rational(result)
        return result
    except Exception as e:
        raise ValueError(f"无法解析表达式 '{expr_str}': {e}")


def is_symbolic(val):
    """判断值是否包含符号（非纯数值）"""
    return not (val.is_Integer or val.is_Rational)


# ---------- 矩阵运算函数 ----------
def create_identity(n):
    """生成 n 阶单位矩阵"""
    return [[Integer(1) if i == j else Integer(0) for j in range(n)] for i in range(n)]


def is_identity(mat):
    """判断矩阵是否为单位矩阵（支持符号表达式）"""
    n = len(mat)
    for i in range(n):
        for j in range(n):
            diff = simplify(mat[i][j] - (1 if i == j else 0))
            if diff != 0:
                return False
    return True


def is_invertible(mat):
    """判断矩阵是否可逆（使用 sympy 秩判断，支持符号矩阵）"""
    try:
        m = SymMatrix(mat)
        return m.rank() == len(mat)
    except Exception:
        return False


def generate_invertible_matrix(n):
    """生成 n×n 可逆整数矩阵（元素范围 -3..3），若不可逆则重试"""
    while True:
        mat = [[Integer(random.randint(-3, 3)) for _ in range(n)] for _ in range(n)]
        if is_invertible(mat):
            return mat


def matrices_equal(mat1, mat2):
    """判断两个矩阵是否相等（支持符号表达式）"""
    n = len(mat1)
    for i in range(n):
        for j in range(n):
            if simplify(mat1[i][j] - mat2[i][j]) != 0:
                return False
    return True


# ---------- 行操作函数 ----------
def swap_rows(mat, i, j):
    mat[i], mat[j] = mat[j], mat[i]


def row_add(mat, target, src, factor=1):
    n = len(mat)
    for k in range(n):
        mat[target][k] += factor * mat[src][k]


def row_sub(mat, target, src, factor=1):
    n = len(mat)
    for k in range(n):
        mat[target][k] -= factor * mat[src][k]


def row_scale(mat, row, factor):
    n = len(mat)
    for k in range(n):
        mat[row][k] *= factor


def row_divide(mat, row, divisor):
    n = len(mat)
    for k in range(n):
        mat[row][k] /= divisor


def row_negate(mat, row):
    n = len(mat)
    for k in range(n):
        mat[row][k] = -mat[row][k]


# ---------- 界面辅助函数（优化显示尺寸）----------
def get_cell_size(n):
    """根据阶数返回单元格宽度（字符数）和字体大小（增大显示）"""
    cell_width = max(5, 10 - n // 2)   # 对于10阶：max(5, 10-5)=5
    font_size = max(10, 14 - n // 2)   # 对于10阶：max(10, 14-5)=9? 实际14-5=9，取10
    if font_size < 10:
        font_size = 10
    return cell_width, font_size


def adjust_single_window(master, n):
    """调整单矩阵模式窗口大小（化简模式）"""
    cell_width_px = 80
    cell_height_px = 45
    margin = 60
    win_width = max(450, n * cell_width_px + margin)
    win_height = max(450, n * cell_height_px + margin + 80)
    master.geometry(f"{win_width}x{win_height}")


def adjust_double_window(master, n):
    """调整双矩阵模式窗口大小（复原/求逆模式）"""
    cell_width_px = 50
    cell_height_px = 40
    margin_x = 250
    margin_y = 180
    win_width = n * cell_width_px * 2 + margin_x
    win_height = n * cell_height_px + margin_y
    win_width = max(600, win_width)
    win_height = max(500, win_height)
    screen_width = master.winfo_screenwidth()
    screen_height = master.winfo_screenheight()
    if win_width > screen_width:
        win_width = screen_width - 50
    if win_height > screen_height:
        win_height = screen_height - 50
    master.geometry(f"{win_width}x{win_height}")


# ---------- 游戏基类 ----------
class GameBase:
    """游戏基类，封装公共键盘事件、连续操作、历史记录等逻辑"""

    def __init__(self, master, n, settings=None, help_mode="main"):
        self.master = master
        self.n = min(n, 10)          # 最高 10 阶
        self.settings = settings if settings else {"show_border": True}
        self.help_mode = help_mode   # 帮助文本模式标识
        self.current_row = None
        self.last_row = None
        self.history = []
        self.redo_stack = []

        # a/d 连续操作记录
        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None

        # 绑定键盘事件
        master.bind_all('<Key>', self.on_key_press)

        # 添加帮助按钮（子类中可重写位置）
        self.help_button = tk.Button(master, text="?", font=("Arial", 14),
                                     command=self.open_help, bg='white', fg='black', bd=1)
        self.help_button.place(relx=1.0, x=-30, y=10, anchor='ne')
        self.help_button.lift()

        # 添加返回按钮（子类中可重写）
        self.back_button = tk.Button(master, text="返回主界面", font=("Arial", 9),
                                     command=self.back_to_main, bg='#cccccc', fg='black')
        self.back_button.place(relx=0.95, rely=0.95, anchor='se')

        # 子类必须实现的方法
        self.after_init()   # 钩子，让子类完成界面布局和初始化

    # ---------- 子类需重写的方法 ----------
    def after_init(self):
        raise NotImplementedError

    def check_win(self):
        raise NotImplementedError

    def refresh_display(self):
        """完全重建界面（用于窗口大小变化等）"""
        raise NotImplementedError

    def update_cell(self, i, j):
        """仅更新一个单元格的文本和颜色（子类实现）"""
        raise NotImplementedError

    def get_matrix_to_operate(self):
        raise NotImplementedError

    def apply_to_matrix(self, func, *args):
        raise NotImplementedError

    # ---------- 公共键盘事件 ----------
    def on_key_press(self, event):
        if event.state & 0x4:
            if event.keysym in [str(i) for i in range(1, 10)]:
                row = int(event.keysym) - 1
                if row < self.n:
                    self.select_row(row, from_mouse=False)
                    return
            elif event.keysym == '0' and self.n >= 10:
                self.select_row(9, from_mouse=False)
                return

        key = event.keysym.lower()
        if key == 'w':
            self.move_up()
        elif key == 's':
            self.move_down()
        elif key == 'r':
            self.swap_with_last()
        elif key == 'q':
            self.subtract_last()
        elif key == 'e':
            self.add_last()
        elif key == 'a':
            self.handle_a_key()
        elif key == 'd':
            self.handle_d_key()
        elif key == 'f':
            self.handle_f_key()
        elif key == 'z':
            self.undo()
        elif key == 'x':
            self.redo()
        else:
            self.reset_a_d_record()

    # ---------- 行操作（调用子类的 apply_to_matrix）----------
    def swap_rows(self, i, j):
        self.apply_to_matrix(swap_rows, i, j)

    def row_add(self, target, src, factor=1):
        self.apply_to_matrix(row_add, target, src, factor)

    def row_sub(self, target, src, factor=1):
        self.apply_to_matrix(row_sub, target, src, factor)

    def row_scale(self, row, factor):
        self.apply_to_matrix(row_scale, row, factor)

    def row_divide(self, row, divisor):
        self.apply_to_matrix(row_divide, row, divisor)

    def row_negate(self, row):
        self.apply_to_matrix(row_negate, row)

    # ---------- a/d 连续操作 ----------
    def reset_a_d_record(self):
        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None

    def handle_a_key(self):
        if self.current_row is None:
            return
        self.save_state()
        same_row = (self.last_op_row == self.current_row)
        if self.last_op_type == 'a' and same_row and self.last_op_factor is not None:
            divisor = self.last_op_factor
            self.row_scale(self.current_row, divisor)
            new_factor = divisor + 1
        else:
            new_factor = 2
        self.row_divide(self.current_row, new_factor)
        self.last_op_type = 'a'
        self.last_op_factor = new_factor
        self.last_op_row = self.current_row
        # 仅更新当前行所有单元格
        for j in range(self.n):
            self.update_cell(self.current_row, j)
        self.check_win()

    def handle_d_key(self):
        if self.current_row is None:
            return
        self.save_state()
        same_row = (self.last_op_row == self.current_row)
        if self.last_op_type == 'd' and same_row and self.last_op_factor is not None:
            factor = self.last_op_factor
            self.row_divide(self.current_row, factor)
            new_factor = factor + 1
        else:
            new_factor = 2
        self.row_scale(self.current_row, new_factor)
        self.last_op_type = 'd'
        self.last_op_factor = new_factor
        self.last_op_row = self.current_row
        for j in range(self.n):
            self.update_cell(self.current_row, j)
        self.check_win()

    def handle_f_key(self):
        if self.current_row is None:
            return
        self.save_state()
        self.row_negate(self.current_row)
        self.reset_a_d_record()
        for j in range(self.n):
            self.update_cell(self.current_row, j)
        self.check_win()

    # ---------- 其他行操作 ----------
    def move_up(self):
        if self.current_row is None or self.current_row == 0:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row - 1)
        self.current_row -= 1
        self.reset_a_d_record()
        # 交换两行，需要更新这两行所有单元格
        for j in range(self.n):
            self.update_cell(self.current_row, j)
            self.update_cell(self.current_row + 1, j)
        self.check_win()

    def move_down(self):
        if self.current_row is None or self.current_row == self.n - 1:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row + 1)
        self.current_row += 1
        self.reset_a_d_record()
        for j in range(self.n):
            self.update_cell(self.current_row - 1, j)
            self.update_cell(self.current_row, j)
        self.check_win()

    def swap_with_last(self):
        if self.current_row is None or self.last_row is None or self.current_row == self.last_row:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.last_row)
        new_cur = self.last_row
        new_last = self.current_row
        self.current_row, self.last_row = new_cur, new_last
        self.reset_a_d_record()
        # 更新两行所有单元格
        for j in range(self.n):
            self.update_cell(self.current_row, j)
            self.update_cell(self.last_row, j)
        self.check_win()

    def subtract_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_sub(self.current_row, self.last_row)
        self.reset_a_d_record()
        for j in range(self.n):
            self.update_cell(self.current_row, j)
        self.check_win()

    def add_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_add(self.current_row, self.last_row)
        self.reset_a_d_record()
        for j in range(self.n):
            self.update_cell(self.current_row, j)
        self.check_win()

    # ---------- 选择行（修复多行标黄问题）----------
    def select_row(self, row_idx, from_mouse=True):
        if row_idx < 0 or row_idx >= self.n:
            return
        if self.current_row is not None and row_idx != self.current_row:
            self.reset_a_d_record()
            old_current = self.current_row
            old_last = self.last_row
            self.last_row = self.current_row   # 原来的当前行变成上一次行
            self.current_row = row_idx
            # 需要更新的行：原来的当前行（变为黄色）、新当前行（变为绿色）、原来的上一次行（变为白色）
            rows_to_update = {old_current, self.current_row}
            if old_last is not None and old_last != old_current and old_last != self.current_row:
                rows_to_update.add(old_last)
            for r in rows_to_update:
                for j in range(self.n):
                    self.update_cell(r, j)
        elif self.current_row is None:
            self.current_row = row_idx
            for j in range(self.n):
                self.update_cell(self.current_row, j)
        # 如果点击同一行，不做任何变化

    # ---------- 历史记录 ----------
    def save_state(self):
        raise NotImplementedError

    def undo(self):
        if self.history:
            self.redo_stack.append(self.get_current_state())
            self.restore_state(self.history.pop())
            self.refresh_display()   # 撤销后完全重建，简单可靠
            self.reset_a_d_record()

    def redo(self):
        if self.redo_stack:
            self.history.append(self.get_current_state())
            self.restore_state(self.redo_stack.pop())
            self.refresh_display()
            self.reset_a_d_record()

    def get_current_state(self):
        raise NotImplementedError

    def restore_state(self, state):
        raise NotImplementedError

    # ---------- 返回主界面 ----------
    def back_to_main(self):
        self.master.destroy()

    # ---------- 帮助窗口 ----------
    def open_help(self):
        show_help(self.master, self.help_mode)