# restore_mode.py
# 复原模式 - 将单位矩阵变为随机目标矩阵 (v1.7)
# 逆向思维训练，强化行变换的逆操作。
# author: hhjjyy
# version: 1.7
# date: 2026-06-21
# license: MIT
# requires: Python 3.6+, tkinter, fractions, common, help_texts

import tkinter as tk
from tkinter import messagebox, Toplevel
import copy

from common import (
    create_identity, generate_invertible_matrix, matrices_equal,
    get_cell_size, adjust_double_window, GameBase, fmt
)


class RestoreGame(GameBase):
    def __init__(self, master, n=2, settings=None, practice=False):
        self.practice = practice
        super().__init__(master, n, settings, help_mode="restore")
        
    def after_init(self):
        # 创建垂直居中容器
        container = tk.Frame(self.master, bg='white')
        container.place(relx=0.5, rely=0.5, anchor='center')

        # 创建左右两个框架（放入容器）
        self.left_frame = tk.Frame(container, bg='white', bd=0, highlightthickness=0)
        self.left_frame.pack(side='left', padx=20, pady=10)
        self.right_frame = tk.Frame(container, bg='white', bd=0, highlightthickness=0)
        self.right_frame.pack(side='left', padx=20, pady=10)

        # 目标矩阵区域（左侧）
        self.target_frame = tk.Frame(self.left_frame, bg='white')
        self.target_frame.pack()
        self.target_reset_button = tk.Button(self.target_frame, text="↺", font=("Arial", 14),
                                             command=self.reset_target, bg='white', fg='black', bd=1)
        self.target_reset_button.pack(anchor='nw')
        self.target_matrix_display = tk.Frame(self.left_frame, bg='white')
        self.target_matrix_display.pack(pady=10)

        # 当前矩阵区域（右侧）
        self.current_frame = tk.Frame(self.right_frame, bg='white')
        self.current_frame.pack()
        self.current_reset_button = tk.Button(self.current_frame, text="↺", font=("Arial", 14),
                                              command=self.reset_current, bg='white', fg='black', bd=1)
        self.current_reset_button.pack(anchor='nw')
        self.current_matrix_display = tk.Frame(self.right_frame, bg='white')
        self.current_matrix_display.pack(pady=10)

        # 游戏状态
        self.target_matrix = None
        self.matrix = None
        self.last_target_matrix = None

        # 存储 Label 对象
        self.target_labels = []
        self.current_labels = []

        self.new_game()
        adjust_double_window(self.master, self.n)

        # 确保按钮在最上层
        self.help_button.lift()
        self.back_button.lift()

    # ---------- 以下方法保持不变 ----------
    def new_game(self):
        while True:
            new_target = generate_invertible_matrix(self.n)
            if self.last_target_matrix is None or not matrices_equal(new_target, self.last_target_matrix):
                self.target_matrix = new_target
                self.last_target_matrix = copy.deepcopy(new_target)
                break
        self.matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.refresh_display()

    def reset_target(self):
        while True:
            new_target = generate_invertible_matrix(self.n)
            if not matrices_equal(new_target, self.target_matrix):
                self.target_matrix = new_target
                self.last_target_matrix = copy.deepcopy(new_target)
                break
        self.refresh_display()

    def reset_current(self):
        self.matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.refresh_display()

    def check_win(self):
        if matrices_equal(self.matrix, self.target_matrix):
            messagebox.showinfo("胜利", f"恭喜！{self.n}阶矩阵已复原为目标矩阵。")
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
        # 完全重建两个矩阵
        for widget in self.current_matrix_display.winfo_children():
            widget.destroy()
        for widget in self.target_matrix_display.winfo_children():
            widget.destroy()

        cell_width, font_size = get_cell_size(self.n)
        cell_height = 2   # 统一为 2 行高
        border = 1 if self.settings.get("show_border", True) else 0
        relief = "solid" if self.settings.get("show_border", True) else "flat"

        # 目标矩阵（不可交互）
        self.target_labels = []
        for i in range(self.n):
            row_labels = []
            for j in range(self.n):
                val = self.target_matrix[i][j]
                text = fmt(val)
                label = tk.Label(self.target_matrix_display, text=text,
                                 width=cell_width, height=cell_height,
                                 borderwidth=border, relief=relief,
                                 font=("Arial", font_size),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                row_labels.append(label)
            self.target_labels.append(row_labels)

        # 当前矩阵（可交互）
        self.current_labels = []
        for i in range(self.n):
            row_labels = []
            for j in range(self.n):
                val = self.matrix[i][j]
                text = fmt(val)
                label = tk.Label(self.current_matrix_display, text=text,
                                 width=cell_width, height=cell_height,
                                 borderwidth=border, relief=relief,
                                 font=("Arial", font_size),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))
                row_labels.append(label)
            self.current_labels.append(row_labels)

        # 应用高亮
        if self.current_row is not None:
            for j in range(self.n):
                self.current_labels[self.current_row][j].config(bg='lightgreen')
        if self.last_row is not None:
            for j in range(self.n):
                self.current_labels[self.last_row][j].config(bg='lightyellow')

    def update_cell(self, i, j):
        """仅更新当前矩阵中的一个单元格（因为目标矩阵不变）"""
        if i < 0 or i >= self.n or j < 0 or j >= self.n:
            return
        val = self.matrix[i][j]
        text = fmt(val)
        label = self.current_labels[i][j]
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
    game = RestoreGame(root, n=2)
    root.mainloop()