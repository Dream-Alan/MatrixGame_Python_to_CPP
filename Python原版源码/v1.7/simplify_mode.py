# simplify_mode.py
# 化简模式 - 将随机矩阵化为单位矩阵 (v1.7)
# 通过行变换练习矩阵化简为标准型。
# author: hhjjyy
# version: 1.7
# date: 2026-06-21
# license: MIT
# requires: Python 3.6+, tkinter, fractions, common, help_texts

import tkinter as tk
from tkinter import messagebox, Toplevel
import copy

from common import (
    generate_invertible_matrix, is_identity,
    get_cell_size, adjust_single_window, GameBase, fmt
)


class SimplifyGame(GameBase):
    def __init__(self, master, n=2, settings=None, practice=False):
        self.practice = practice
        super().__init__(master, n, settings, help_mode="simplify")

    def after_init(self):
        # 左上角重置按钮
        self.reset_button = tk.Button(self.master, text="↺", font=("Arial", 14),
                                      command=self.reset_level, bg='white', fg='black', bd=1)
        self.reset_button.place(relx=0, x=10, y=10, anchor='nw')

        # 矩阵显示区域
        self.matrix_frame = tk.Frame(self.master, bg='white')
        self.matrix_frame.pack(pady=30, padx=20, expand=True)

        # 游戏状态
        self.matrix = None
        self.cell_labels = []   # 存储每个单元格的 Label 对象，用于增量更新
        self.new_game()
        adjust_single_window(self.master, self.n)

    # ---------- 矩阵操作核心 ----------
    def reset_level(self):
        self.new_game()

    def new_game(self):
        self.matrix = generate_invertible_matrix(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.refresh_display()   # 完全重建

    def check_win(self):
        if is_identity(self.matrix):
            messagebox.showinfo("胜利", f"恭喜！{self.n}阶矩阵已化为单位矩阵。")
            return True
        return False

    # ---------- 实现基类抽象方法 ----------
    def get_matrix_to_operate(self):
        return self.matrix

    def apply_to_matrix(self, func, *args):
        func(self.matrix, *args)

    def save_state(self):
        self.history.append(copy.deepcopy(self.matrix))
        self.redo_stack.clear()
        if len(self.history) > 100:
            self.history.pop(0)

    def get_current_state(self):
        return copy.deepcopy(self.matrix)

    def restore_state(self, state):
        self.matrix = state

    def refresh_display(self):
        # 完全重建（用于初始化或撤销/恢复后）
        for widget in self.matrix_frame.winfo_children():
            widget.destroy()
        self.cell_labels = []
        cell_width, font_size = get_cell_size(self.n)
        cell_height = 2  # 统一为 2 行高
        border = 1 if self.settings.get("show_border", True) else 0
        relief = "solid" if self.settings.get("show_border", True) else "flat"
        for i in range(self.n):
            row_labels = []
            for j in range(self.n):
                val = self.matrix[i][j]
                text = fmt(val)
                label = tk.Label(self.matrix_frame, text=text,
                                 width=cell_width, height=cell_height,
                                 borderwidth=border, relief=relief,
                                 font=("Arial", font_size),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))
                row_labels.append(label)
            self.cell_labels.append(row_labels)
        # 应用当前高亮
        if self.current_row is not None:
            for j in range(self.n):
                self.cell_labels[self.current_row][j].config(bg='lightgreen')
        if self.last_row is not None:
            for j in range(self.n):
                self.cell_labels[self.last_row][j].config(bg='lightyellow')

    def update_cell(self, i, j):
        """仅更新一个单元格的文本和背景色"""
        if i < 0 or i >= self.n or j < 0 or j >= self.n:
            return
        val = self.matrix[i][j]
        text = fmt(val)
        label = self.cell_labels[i][j]
        label.config(text=text)
        # 更新背景色
        if self.current_row is not None and i == self.current_row:
            label.config(bg='lightgreen')
        elif self.last_row is not None and i == self.last_row:
            label.config(bg='lightyellow')
        else:
            label.config(bg='white')


if __name__ == "__main__":
    root = tk.Tk()
    game = SimplifyGame(root, n=2)
    root.mainloop()