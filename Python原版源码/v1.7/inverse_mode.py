# inverse_mode.py
# 求逆模式 - 通过行变换求解逆矩阵 (v1.7)
# 自定义矩阵，同步记录变换过程，输出逆矩阵与操作步骤。
# author: hhjjyy
# version: 1.7
# date: 2026-06-21
# license: MIT
# requires: Python 3.6+, tkinter, fractions, common, help_texts

import tkinter as tk
from tkinter import messagebox, Toplevel, simpledialog
import copy

from common import (
    create_identity, is_invertible, is_identity, fmt, parse_expr,
    swap_rows, row_add, row_sub, row_scale, row_divide, row_negate,
    get_cell_size, adjust_double_window, GameBase, generate_invertible_matrix
)


class InverseGame(GameBase):
    def __init__(self, master, n, main_window=None, settings=None):
        self.main_window = main_window
        super().__init__(master, n, settings, help_mode="inverse")

    def after_init(self):
        self.master.configure(bg='white')

        # 创建垂直居中容器
        container = tk.Frame(self.master, bg='white')
        container.place(relx=0.5, rely=0.5, anchor='center')

        # 创建左右两个框架（放入容器）
        self.left_frame = tk.Frame(container, bg='white', bd=0, highlightthickness=0)
        self.left_frame.pack(side='left', padx=20, pady=10)
        self.right_frame = tk.Frame(container, bg='white', bd=0, highlightthickness=0)
        self.right_frame.pack(side='left', padx=20, pady=10)

        # 左侧矩阵显示区域
        self.left_display_frame = tk.Frame(self.left_frame, bg='white', bd=0, highlightthickness=0)
        self.left_display_frame.pack()
        # 按钮框架
        self.left_btn_frame = tk.Frame(self.left_frame, bg='white')
        self.left_btn_frame.pack(pady=5)
        self.customize_button = tk.Button(self.left_btn_frame, text="自定义矩阵", font=("Arial", 10),
                                          command=self.customize_matrix, bg='white', fg='black', bd=1)
        self.customize_button.pack(side='left', padx=5)
        self.random_button = tk.Button(self.left_btn_frame, text="随机矩阵", font=("Arial", 10),
                                       command=self.random_matrix, bg='white', fg='black', bd=1)
        self.random_button.pack(side='left', padx=5)

        # 右侧矩阵显示区域
        self.right_display_frame = tk.Frame(self.right_frame, bg='white', bd=0, highlightthickness=0)
        self.right_display_frame.pack()
        self.reset_button = tk.Button(self.right_frame, text="重置", font=("Arial", 10),
                                      command=self.reset_to_custom, bg='white', fg='black', bd=1)
        self.reset_button.pack(pady=5)

        # 游戏状态
        self.left_matrix = None
        self.right_matrix = None
        self.operations = []
        self.default_left = None

        # 初始化：随机生成一个可逆矩阵
        self.random_matrix(init=True)

        self.refresh_display()
        adjust_double_window(self.master, self.n)

        self.help_button.lift()
        self.back_button.lift()

        # 窗口关闭协议
        self.master.protocol("WM_DELETE_WINDOW", self.on_close)

    def on_close(self):
        """窗口关闭时恢复主窗口并最大化"""
        self.back_to_main()

    # ---------- 矩阵操作核心 ----------
    def random_matrix(self, init=False):
        """生成随机可逆矩阵，并设为左侧矩阵，右侧重置为单位阵"""
        new_left = generate_invertible_matrix(self.n)
        self.left_matrix = copy.deepcopy(new_left)
        self.right_matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.operations.clear()
        if not init:
            self.default_left = copy.deepcopy(new_left)
        else:
            self.default_left = copy.deepcopy(new_left)
        self.refresh_display()
        messagebox.showinfo("提示", "已生成随机可逆矩阵。")

    def check_win(self):
        if is_identity(self.left_matrix):
            op_text = self.format_operations()
            msg = f"左侧矩阵已化为单位阵！\n\n操作步骤：\n{op_text}\n\n右侧矩阵即为原矩阵的逆矩阵："
            inv_str = "\n".join(["  ".join(fmt(self.right_matrix[i][j]) for j in range(self.n)) for i in range(self.n)])
            messagebox.showinfo("胜利", f"{msg}\n{inv_str}")
            return True
        return False

    def format_operations(self):
        """将结构化操作记录格式化为显示文本（动态计算步骤编号）"""
        if not self.operations:
            return "无操作"
        lines = []
        for idx, op in enumerate(self.operations, 1):
            t = op["type"]
            if t == "swap":
                lines.append(f"第 {idx} 步：交换行 {op['row1']} 与 {op['row2']}")
            elif t == "divide":
                lines.append(f"第 {idx} 步：行 {op['row']} 除以 {op['factor']}")
            elif t == "multiply":
                lines.append(f"第 {idx} 步：行 {op['row']} 乘以 {op['factor']}")
            elif t == "negate":
                lines.append(f"第 {idx} 步：行 {op['row']} 取负")
            elif t == "add":
                lines.append(f"第 {idx} 步：行 {op['row']} 加上行 {op['other']}")
            elif t == "subtract":
                lines.append(f"第 {idx} 步：行 {op['row']} 减去行 {op['other']}")
        return "\n".join(lines)

    # ---------- 行操作（同时作用于左右矩阵）----------
    def apply_to_both(self, func, *args):
        func(self.left_matrix, *args)
        func(self.right_matrix, *args)

    def apply_to_matrix(self, func, *args):
        self.apply_to_both(func, *args)

    def save_state(self):
        self.history.append((
            copy.deepcopy(self.left_matrix),
            copy.deepcopy(self.right_matrix),
            copy.deepcopy(self.operations)
        ))
        self.redo_stack.clear()
        if len(self.history) > 100:
            self.history.pop(0)

    def get_current_state(self):
        return (
            copy.deepcopy(self.left_matrix),
            copy.deepcopy(self.right_matrix),
            copy.deepcopy(self.operations)
        )

    def restore_state(self, state):
        self.left_matrix, self.right_matrix, self.operations = state

    def swap_rows(self, i, j):
        self.apply_to_both(swap_rows, i, j)

    def row_add(self, target, src, factor=1):
        self.apply_to_both(row_add, target, src, factor)

    def row_sub(self, target, src, factor=1):
        self.apply_to_both(row_sub, target, src, factor)

    def row_scale(self, row, factor):
        self.apply_to_both(row_scale, row, factor)

    def row_divide(self, row, divisor):
        self.apply_to_both(row_divide, row, divisor)

    def row_negate(self, row):
        self.apply_to_both(row_negate, row)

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
        self.operations.append({"type": "divide", "factor": new_factor, "row": self.current_row + 1})
        for j in range(self.n):
            self.update_cell(self.current_row, j, is_left=True)
            self.update_cell(self.current_row, j, is_left=False)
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
        self.operations.append({"type": "multiply", "factor": new_factor, "row": self.current_row + 1})
        for j in range(self.n):
            self.update_cell(self.current_row, j, is_left=True)
            self.update_cell(self.current_row, j, is_left=False)
        self.check_win()

    def handle_f_key(self):
        if self.current_row is None:
            return
        self.save_state()
        self.row_negate(self.current_row)
        self.reset_a_d_record()
        self.operations.append({"type": "negate", "row": self.current_row + 1})
        for j in range(self.n):
            self.update_cell(self.current_row, j, is_left=True)
            self.update_cell(self.current_row, j, is_left=False)
        self.check_win()

    def move_up(self):
        if self.current_row is None or self.current_row == 0:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row - 1)
        self.current_row -= 1
        self.reset_a_d_record()
        self.operations.append({"type": "swap", "row1": self.current_row + 1, "row2": self.current_row + 2})
        for row in (self.current_row, self.current_row + 1):
            for j in range(self.n):
                self.update_cell(row, j, is_left=True)
                self.update_cell(row, j, is_left=False)
        self.check_win()

    def move_down(self):
        if self.current_row is None or self.current_row == self.n - 1:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row + 1)
        self.current_row += 1
        self.reset_a_d_record()
        self.operations.append({"type": "swap", "row1": self.current_row, "row2": self.current_row + 1})
        for row in (self.current_row - 1, self.current_row):
            for j in range(self.n):
                self.update_cell(row, j, is_left=True)
                self.update_cell(row, j, is_left=False)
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
        self.operations.append({"type": "swap", "row1": self.current_row + 1, "row2": self.last_row + 1})
        for row in (self.current_row, self.last_row):
            for j in range(self.n):
                self.update_cell(row, j, is_left=True)
                self.update_cell(row, j, is_left=False)
        self.check_win()

    def subtract_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_sub(self.current_row, self.last_row)
        self.reset_a_d_record()
        self.operations.append({"type": "subtract", "row": self.current_row + 1, "other": self.last_row + 1})
        for j in range(self.n):
            self.update_cell(self.current_row, j, is_left=True)
            self.update_cell(self.current_row, j, is_left=False)
        self.check_win()

    def add_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_add(self.current_row, self.last_row)
        self.reset_a_d_record()
        self.operations.append({"type": "add", "row": self.current_row + 1, "other": self.last_row + 1})
        for j in range(self.n):
            self.update_cell(self.current_row, j, is_left=True)
            self.update_cell(self.current_row, j, is_left=False)
        self.check_win()

    # ---------- 自定义矩阵功能 ----------
    def customize_matrix(self):
        win = Toplevel(self.master)
        win.title("自定义矩阵（支持符号: a, b, x, y 等）")
        win.configure(bg='white')
        entries = []
        for i in range(self.n):
            row_entries = []
            for j in range(self.n):
                val = self.left_matrix[i][j]
                default = fmt(val)
                e = tk.Entry(win, width=10, font=("Arial", 12))
                e.insert(0, default)
                e.grid(row=i, column=j, padx=2, pady=2)
                row_entries.append(e)
            entries.append(row_entries)
        # 提示标签
        tk.Label(win, text="可输入整数、分数(如-3/4)或含字母表达式(如2*a+1)。字母自动识别为符号。",
                 font=("Arial", 9), bg='white', fg='gray').grid(
                     row=self.n, column=0, columnspan=self.n, pady=(10, 0))

        def save_custom():
            try:
                new_mat = []
                for i in range(self.n):
                    row = []
                    for j in range(self.n):
                        text = entries[i][j].get().strip()
                        val = parse_expr(text)
                        row.append(val)
                    new_mat.append(row)
                if not is_invertible(new_mat):
                    messagebox.showerror("错误", "矩阵不可逆，请重新输入")
                    return
                self.default_left = new_mat
                self.reset_to_custom()
                win.destroy()
            except Exception as e:
                messagebox.showerror("错误", f"输入无效: {e}")

        tk.Button(win, text="保存", command=save_custom).grid(
            row=self.n + 1, column=0, columnspan=self.n, pady=10)

    def reset_to_custom(self):
        self.left_matrix = copy.deepcopy(self.default_left)
        self.right_matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.operations.clear()
        self.refresh_display()

    # ---------- 界面显示 ----------
    def refresh_display(self):
        for widget in self.left_display_frame.winfo_children():
            widget.destroy()
        for widget in self.right_display_frame.winfo_children():
            widget.destroy()

        cell_width, font_size = get_cell_size(self.n)
        cell_height = 2
        border = 1 if self.settings.get("show_border", True) else 0
        relief = "solid" if self.settings.get("show_border", True) else "flat"

        self.left_labels = []
        for i in range(self.n):
            row_labels = []
            for j in range(self.n):
                val = self.left_matrix[i][j]
                text = fmt(val)
                label = tk.Label(self.left_display_frame, text=text,
                                 width=cell_width, height=cell_height,
                                 borderwidth=border, relief=relief,
                                 font=("Arial", font_size),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                row_labels.append(label)
            self.left_labels.append(row_labels)

        self.right_labels = []
        for i in range(self.n):
            row_labels = []
            for j in range(self.n):
                val = self.right_matrix[i][j]
                text = fmt(val)
                label = tk.Label(self.right_display_frame, text=text,
                                 width=cell_width, height=cell_height,
                                 borderwidth=border, relief=relief,
                                 font=("Arial", font_size),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))
                row_labels.append(label)
            self.right_labels.append(row_labels)

        if self.current_row is not None:
            for j in range(self.n):
                self.right_labels[self.current_row][j].config(bg='lightgreen')
        if self.last_row is not None:
            for j in range(self.n):
                self.right_labels[self.last_row][j].config(bg='lightyellow')

    def update_cell(self, i, j, is_left):
        if is_left:
            matrix = self.left_matrix
            labels = self.left_labels
        else:
            matrix = self.right_matrix
            labels = self.right_labels
        if i < 0 or i >= self.n or j < 0 or j >= self.n:
            return
        val = matrix[i][j]
        text = fmt(val)
        label = labels[i][j]
        label.config(text=text)
        if not is_left:
            if self.current_row is not None and i == self.current_row:
                label.config(bg='lightgreen')
            elif self.last_row is not None and i == self.last_row:
                label.config(bg='lightyellow')
            else:
                label.config(bg='white')

    # ---------- 重写 select_row 以避免基类调用 update_cell 缺少参数，并修复多行高亮问题 ----------
    def select_row(self, row_idx, from_mouse=True):
        if row_idx < 0 or row_idx >= self.n:
            return
        if self.current_row is not None and row_idx != self.current_row:
            self.reset_a_d_record()
            old_row = self.current_row
            old_last = self.last_row   # 保存原来的上一次行
            self.last_row = self.current_row
            self.current_row = row_idx
            # 更新旧当前行和新当前行
            for j in range(self.n):
                self.update_cell(old_row, j, is_left=False)
                self.update_cell(self.current_row, j, is_left=False)
            # 更新原来的上一次行（如果存在且不等于新旧行）
            if old_last is not None and old_last != old_row and old_last != self.current_row:
                for j in range(self.n):
                    self.update_cell(old_last, j, is_left=False)
        elif self.current_row is None:
            self.current_row = row_idx
            for j in range(self.n):
                self.update_cell(self.current_row, j, is_left=False)

    # ---------- 返回主界面 ----------
    def back_to_main(self):
        self.master.destroy()
        if self.main_window:
            self.main_window.deiconify()
            self.main_window.update_idletasks()
            self.main_window.state('zoomed')


def start_custom_game(main_window=None, settings=None):
    root = tk.Tk()
    root.withdraw()
    n = simpledialog.askinteger("阶数", "请输入矩阵阶数 (1~10):", minvalue=1, maxvalue=10, parent=root)
    if n is None:
        root.destroy()
        if main_window:
            main_window.deiconify()
        return
    root.deiconify()
    game = InverseGame(root, n, main_window, settings)
    if settings and settings.get("fullscreen", False):
        root.attributes('-fullscreen', True)
    else:
        root.update_idletasks()
        root.state('zoomed')
    root.mainloop()


if __name__ == "__main__":
    start_custom_game()