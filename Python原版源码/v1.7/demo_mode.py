# demo_mode.py
# 演示模式 - 自由矩阵行变换练习 (v1.7)
# 支持任意 m×n 矩阵，无通关要求，可自定义、保存、加载矩阵。
# author: hhjjyy
# version: 1.7
# date: 2026-06-21
# license: MIT
# requires: Python 3.6+, tkinter, fractions, common, help_texts

import tkinter as tk
from tkinter import messagebox, Toplevel, simpledialog
import copy
import json
import os
import sys

from sympy import Integer, Symbol, sympify

from common import (
    swap_rows, row_add, row_sub, row_scale, row_divide, row_negate,
    get_cell_size, fmt, parse_expr
)
from help_texts import show_help


class DemoGame:
    def __init__(self, master, rows, cols, settings=None, main_window=None):
        """
        master: 游戏窗口（Toplevel）
        rows, cols: 矩阵行数、列数（1~10）
        settings: 设置字典（fullscreen, show_border）
        main_window: 主窗口（用于返回时恢复）
        """
        self.master = master
        self.rows = rows
        self.cols = cols
        self.active_cols = min(rows, cols)  # 方阵部分列数
        self.settings = settings if settings else {"show_border": True}
        self.main_window = main_window
        self.matrix = []               # 当前矩阵（sympy 数值对象）
        self.current_row = None        # 当前选中行索引（绿色）
        self.last_row = None           # 上一次选中行索引（黄色）
        self.history = []              # 撤销栈
        self.redo_stack = []           # 恢复栈

        # a/d 连续操作记录
        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None

        # 界面设置
        master.title(f"演示模式 - {rows}×{cols} 矩阵")
        master.configure(bg='white')
        master.bind_all('<Key>', self.on_key_press)

        # 窗口关闭事件处理
        master.protocol("WM_DELETE_WINDOW", self.on_close)

        # 创建主框架
        self.main_frame = tk.Frame(master, bg='white')
        self.main_frame.pack(fill='both', expand=True, padx=20, pady=20)

        # 矩阵显示区域
        self.matrix_frame = tk.Frame(self.main_frame, bg='white')
        self.matrix_frame.pack(expand=True)

        # 按钮框架
        self.button_frame = tk.Frame(self.main_frame, bg='white')
        self.button_frame.pack(pady=10)

        self.custom_btn = tk.Button(self.button_frame, text="自定义矩阵", font=("Arial", 10),
                                    command=self.customize_matrix, bg='#e0e0e0')
        self.custom_btn.pack(side='left', padx=5)

        self.save_btn = tk.Button(self.button_frame, text="保存矩阵", font=("Arial", 10),
                                  command=self.save_matrix, bg='#e0e0e0')
        self.save_btn.pack(side='left', padx=5)

        self.archive_btn = tk.Button(self.button_frame, text="存档界面", font=("Arial", 10),
                                     command=self.open_archive, bg='#e0e0e0')
        self.archive_btn.pack(side='left', padx=5)

        # 右上角问号按钮
        self.help_button = tk.Button(master, text="?", font=("Arial", 14),
                                     command=self.open_help, bg='white', fg='black', bd=1)
        self.help_button.place(relx=1.0, x=-30, y=10, anchor='ne')
        self.help_button.lift()

        # 返回按钮（右下角）
        self.back_button = tk.Button(master, text="返回主界面", font=("Arial", 9),
                                     command=self.back_to_main, bg='#cccccc', fg='black')
        self.back_button.place(relx=0.95, rely=0.95, anchor='se')

        # 初始化矩阵（随机整数 -3~3）
        self.new_random_matrix()

        # 动态调整窗口大小
        self.adjust_window_size()
        self.refresh_display()

    # ---------- 窗口关闭与返回 ----------
    def on_close(self):
        """窗口关闭时恢复主窗口并最大化"""
        if self.main_window:
            self.main_window.deiconify()
            self.main_window.update_idletasks()
            self.main_window.state('zoomed')
        self.master.destroy()

    def back_to_main(self):
        if self.main_window:
            self.main_window.deiconify()
            self.main_window.update_idletasks()
            self.main_window.state('zoomed')
        self.master.destroy()

    # ---------- 矩阵初始化 ----------
    def new_random_matrix(self):
        """生成随机整数矩阵（元素范围 -3~3）"""
        import random
        self.matrix = [[Integer(random.randint(-3, 3)) for _ in range(self.cols)] for _ in range(self.rows)]
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()

    def load_matrix(self, mat):
        """加载矩阵（行列必须匹配）"""
        if len(mat) != self.rows or len(mat[0]) != self.cols:
            messagebox.showerror("错误", "矩阵尺寸不匹配，无法加载")
            return False
        self.matrix = copy.deepcopy(mat)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.refresh_display()
        return True

    # ---------- 自定义矩阵 ----------
    def customize_matrix(self):
        """打开窗口编辑当前矩阵（支持符号表达式如 x, 2*a+1, -b/3）"""
        win = Toplevel(self.master)
        win.title("自定义矩阵（支持符号: a, b, x, y 等）")
        win.configure(bg='white')
        entries = []
        for i in range(self.rows):
            row_entries = []
            for j in range(self.cols):
                val = self.matrix[i][j]
                default = fmt(val)
                e = tk.Entry(win, width=10, font=("Arial", 12))
                e.insert(0, default)
                e.grid(row=i, column=j, padx=2, pady=2)
                row_entries.append(e)
            entries.append(row_entries)
        # 提示标签
        tk.Label(win, text="可输入整数、分数(如-3/4)或含字母表达式(如2*a+1)。字母自动识别为符号。",
                 font=("Arial", 9), bg='white', fg='gray').grid(
                     row=self.rows, column=0, columnspan=self.cols, pady=(10, 0))

        def save_custom():
            try:
                new_mat = []
                for i in range(self.rows):
                    row = []
                    for j in range(self.cols):
                        text = entries[i][j].get().strip()
                        val = parse_expr(text)
                        row.append(val)
                    new_mat.append(row)
                self.matrix = new_mat
                self.current_row = None
                self.last_row = None
                self.history.clear()
                self.redo_stack.clear()
                self.reset_a_d_record()
                self.refresh_display()
                win.destroy()
            except Exception as e:
                messagebox.showerror("错误", f"输入无效: {e}")

        tk.Button(win, text="保存", command=save_custom).grid(
            row=self.rows + 1, column=0, columnspan=self.cols, pady=10)

    # ---------- 保存矩阵到 JSON ----------
    def get_save_path(self):
        """获取存档文件路径（与进度文件同目录）"""
        if getattr(sys, 'frozen', False):
            base_dir = os.path.dirname(sys.executable)
        else:
            base_dir = os.path.dirname(os.path.abspath(__file__))
        return os.path.join(base_dir, "saved_matrices.json")

    def save_matrix_to_file(self, name):
        """将当前矩阵保存到 JSON 文件"""
        path = self.get_save_path()
        data = []
        if os.path.exists(path):
            try:
                with open(path, 'r', encoding='utf-8') as f:
                    data = json.load(f)
            except:
                pass
        # 转换分数为字符串
        mat_str = [[str(self.matrix[i][j]) for j in range(self.cols)] for i in range(self.rows)]
        # 检查名称是否已存在
        for item in data:
            if item.get("name") == name:
                if messagebox.askyesno("覆盖", f"矩阵 '{name}' 已存在，是否覆盖？"):
                    item["rows"] = self.rows
                    item["cols"] = self.cols
                    item["matrix"] = mat_str
                    break
                else:
                    return
        else:
            data.append({"name": name, "rows": self.rows, "cols": self.cols, "matrix": mat_str})
        with open(path, 'w', encoding='utf-8') as f:
            json.dump(data, f, ensure_ascii=False, indent=2)
        messagebox.showinfo("成功", f"矩阵 '{name}' 已保存")

    def save_matrix(self):
        """保存当前矩阵，弹出名称输入框"""
        name = simpledialog.askstring("保存矩阵", "请输入矩阵名称:", parent=self.master)
        if name and name.strip():
            self.save_matrix_to_file(name.strip())
        elif name is not None:
            messagebox.showwarning("警告", "名称不能为空")

    # ---------- 存档界面 ----------
    def open_archive(self):
        """打开存档管理窗口"""
        path = self.get_save_path()
        if not os.path.exists(path):
            messagebox.showinfo("提示", "暂无保存的矩阵")
            return
        try:
            with open(path, 'r', encoding='utf-8') as f:
                data = json.load(f)
        except:
            messagebox.showerror("错误", "无法读取存档文件")
            return

        win = Toplevel(self.master)
        win.title("存档管理")
        win.geometry("500x400")
        win.configure(bg='white')

        # 列表框架
        list_frame = tk.Frame(win, bg='white')
        list_frame.pack(fill='both', expand=True, padx=10, pady=10)

        # 滚动条
        scrollbar = tk.Scrollbar(list_frame)
        scrollbar.pack(side='right', fill='y')
        listbox = tk.Listbox(list_frame, yscrollcommand=scrollbar.set, font=("Arial", 10))
        listbox.pack(side='left', fill='both', expand=True)
        scrollbar.config(command=listbox.yview)

        # 存储每个项对应的数据
        items = []
        for idx, item in enumerate(data):
            name = item.get("name", "未命名")
            rows = item.get("rows", 0)
            cols = item.get("cols", 0)
            display = f"{name}  ({rows}×{cols})"
            listbox.insert(tk.END, display)
            items.append((idx, item))

        def rename_matrix():
            selection = listbox.curselection()
            if not selection:
                messagebox.showwarning("警告", "请先选择一个矩阵")
                return
            idx = selection[0]
            old_name = items[idx][1].get("name", "")
            new_name = simpledialog.askstring("重命名", "请输入新名称:", initialvalue=old_name, parent=win)
            if new_name and new_name.strip():
                items[idx][1]["name"] = new_name.strip()
                listbox.delete(idx)
                listbox.insert(idx, f"{new_name.strip()}  ({items[idx][1]['rows']}×{items[idx][1]['cols']})")
                # 保存到文件
                with open(path, 'w', encoding='utf-8') as f:
                    json.dump([it[1] for it in items], f, ensure_ascii=False, indent=2)
                messagebox.showinfo("成功", "已重命名")
            elif new_name is not None:
                messagebox.showwarning("警告", "名称不能为空")

        def delete_matrix():
            selection = listbox.curselection()
            if not selection:
                messagebox.showwarning("警告", "请先选择一个矩阵")
                return
            idx = selection[0]
            name = items[idx][1].get("name", "")
            if messagebox.askyesno("确认删除", f"确定要删除矩阵 '{name}' 吗？"):
                del items[idx]
                listbox.delete(idx)
                with open(path, 'w', encoding='utf-8') as f:
                    json.dump([it[1] for it in items], f, ensure_ascii=False, indent=2)
                messagebox.showinfo("成功", "已删除")

        def load_matrix():
            selection = listbox.curselection()
            if not selection:
                messagebox.showwarning("警告", "请先选择一个矩阵")
                return
            idx = selection[0]
            item = items[idx][1]
            rows = item.get("rows", 0)
            cols = item.get("cols", 0)
            mat_str = item.get("matrix", [])
            if rows != self.rows or cols != self.cols:
                messagebox.showerror("错误", f"矩阵尺寸不匹配！当前窗口为 {self.rows}×{self.cols}，保存的为 {rows}×{cols}。\n请先关闭当前窗口，重新选择匹配尺寸。")
                return
            try:
                new_mat = []
                for i in range(rows):
                    row = []
                    for j in range(cols):
                        val = parse_expr(mat_str[i][j])
                        row.append(val)
                    new_mat.append(row)
                self.load_matrix(new_mat)
                win.destroy()
                messagebox.showinfo("成功", "已加载矩阵")
            except Exception as e:
                messagebox.showerror("错误", f"加载失败: {e}")

        # 按钮框架
        btn_frame = tk.Frame(win, bg='white')
        btn_frame.pack(pady=10)
        tk.Button(btn_frame, text="重命名", command=rename_matrix, width=10).pack(side='left', padx=5)
        tk.Button(btn_frame, text="删除", command=delete_matrix, width=10).pack(side='left', padx=5)
        tk.Button(btn_frame, text="加载", command=load_matrix, width=10).pack(side='left', padx=5)
        tk.Button(btn_frame, text="关闭", command=win.destroy, width=10).pack(side='left', padx=5)

    # ---------- 行操作 ----------
    def swap_rows(self, i, j):
        swap_rows(self.matrix, i, j)

    def row_add(self, target, src, factor=1):
        row_add(self.matrix, target, src, factor)

    def row_sub(self, target, src, factor=1):
        row_sub(self.matrix, target, src, factor)

    def row_scale(self, row, factor):
        row_scale(self.matrix, row, factor)

    def row_divide(self, row, divisor):
        row_divide(self.matrix, row, divisor)

    def row_negate(self, row):
        row_negate(self.matrix, row)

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
        self.refresh_display()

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
        self.refresh_display()

    def handle_f_key(self):
        if self.current_row is None:
            return
        self.save_state()
        self.row_negate(self.current_row)
        self.reset_a_d_record()
        self.refresh_display()

    # ---------- 其他行操作 ----------
    def move_up(self):
        if self.current_row is None or self.current_row == 0:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row-1)
        self.current_row -= 1
        self.reset_a_d_record()
        self.refresh_display()

    def move_down(self):
        if self.current_row is None or self.current_row == self.rows-1:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row+1)
        self.current_row += 1
        self.reset_a_d_record()
        self.refresh_display()

    def swap_with_last(self):
        if self.current_row is None or self.last_row is None or self.current_row == self.last_row:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.last_row)
        new_cur = self.last_row
        new_last = self.current_row
        self.current_row, self.last_row = new_cur, new_last
        self.reset_a_d_record()
        self.refresh_display()

    def subtract_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_sub(self.current_row, self.last_row)
        self.reset_a_d_record()
        self.refresh_display()

    def add_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_add(self.current_row, self.last_row)
        self.reset_a_d_record()
        self.refresh_display()

    # ---------- 选择行 ----------
    def select_row(self, row_idx, from_mouse=True):
        if row_idx < 0 or row_idx >= self.rows:
            return
        if self.current_row is not None and row_idx != self.current_row:
            self.reset_a_d_record()
            self.last_row = self.current_row
            self.current_row = row_idx
        elif self.current_row is None:
            self.current_row = row_idx
        self.refresh_display()

    # ---------- 历史记录 ----------
    def save_state(self):
        self.history.append(copy.deepcopy(self.matrix))
        self.redo_stack.clear()
        if len(self.history) > 100:
            self.history.pop(0)

    def undo(self):
        if self.history:
            self.redo_stack.append(copy.deepcopy(self.matrix))
            self.matrix = self.history.pop()
            self.refresh_display()
            self.reset_a_d_record()

    def redo(self):
        if self.redo_stack:
            self.history.append(copy.deepcopy(self.matrix))
            self.matrix = self.redo_stack.pop()
            self.refresh_display()
            self.reset_a_d_record()

    # ---------- 键盘事件 ----------
    def on_key_press(self, event):
        if event.state & 0x4:
            if event.keysym in [str(i) for i in range(1, 10)]:
                row = int(event.keysym) - 1
                if row < self.rows:
                    self.select_row(row, from_mouse=False)
                    return
            elif event.keysym == '0' and self.rows >= 10:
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

    # ---------- 界面显示 ----------
    def adjust_window_size(self):
        """根据行列数动态调整窗口大小"""
        cell_width_px = 50
        cell_height_px = 40
        margin_x = 200
        margin_y = 150
        win_width = self.cols * cell_width_px + margin_x
        win_height = self.rows * cell_height_px + margin_y
        win_width = max(500, win_width)
        win_height = max(400, win_height)
        screen_width = self.master.winfo_screenwidth()
        screen_height = self.master.winfo_screenheight()
        if win_width > screen_width:
            win_width = screen_width - 50
        if win_height > screen_height:
            win_height = screen_height - 50
        self.master.geometry(f"{win_width}x{win_height}")

    def refresh_display(self):
        """刷新矩阵显示（列数>行数时，额外列灰色显示）"""
        for widget in self.matrix_frame.winfo_children():
            widget.destroy()

        self.active_cols = min(self.rows, self.cols)  # 方阵部分的列数

        cell_width = max(5, 10 - self.cols // 2)
        font_size = max(10, 14 - max(self.rows, self.cols) // 2)
        cell_height = 2
        border = 1 if self.settings.get("show_border", True) else 0
        relief = "solid" if self.settings.get("show_border", True) else "flat"

        for i in range(self.rows):
            for j in range(self.cols):
                val = self.matrix[i][j]
                text = fmt(val)
                # 额外列 (j >= active_cols) 使用浅灰背景
                bg_color = '#f0f0f0' if j >= self.active_cols else 'white'
                label = tk.Label(self.matrix_frame, text=text,
                                 width=cell_width, height=cell_height,
                                 borderwidth=border, relief=relief,
                                 font=("Arial", font_size),
                                 bg=bg_color, fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))
                if self.current_row is not None and i == self.current_row:
                    label.config(bg='lightgreen')
                elif self.last_row is not None and i == self.last_row:
                    label.config(bg='lightyellow')

    # ---------- 帮助窗口 ----------
    def open_help(self):
        show_help(self.master, "demo")


def start_demo_mode(main_window=None, settings=None):
    """启动演示模式，要求用户输入矩阵行列数"""
    root = tk.Tk()
    root.withdraw()
    rows = simpledialog.askinteger("行数", "请输入矩阵行数 (1~10):", minvalue=1, maxvalue=10, parent=root)
    if rows is None:
        root.destroy()
        if main_window:
            main_window.deiconify()
            main_window.update_idletasks()
            main_window.state('zoomed')
        return
    cols = simpledialog.askinteger("列数", "请输入矩阵列数 (1~10):", minvalue=1, maxvalue=10, parent=root)
    if cols is None:
        root.destroy()
        if main_window:
            main_window.deiconify()
            main_window.update_idletasks()
            main_window.state('zoomed')
        return
    if cols > rows:
        messagebox.showinfo("提示", f"列数({cols})大于行数({rows})，行变换仅对前{rows}列方阵部分有意义。\n其余列会跟随变化，但以灰色显示。")
    root.deiconify()
    if main_window:
        main_window.withdraw()
    game = DemoGame(root, rows, cols, settings, main_window)
    if settings and settings.get("fullscreen", False):
        root.attributes('-fullscreen', True)
        root.bind('<Escape>', lambda e: root.attributes('-fullscreen', False))
    else:
        root.update_idletasks()
        root.state('zoomed')
    root.mainloop()


if __name__ == "__main__":
    start_demo_mode()