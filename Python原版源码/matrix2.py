# matrix2.py —— 游戏模式 2：复原模式（由字节码逆向还原）
#
# 行号与原始字节码记录的行号一致，便于与反汇编逐条对照。
# 还原来源：_tools/matrix2_disasm.txt（PyInstaller 打包的 Python 3.14 代码对象）
# 玩法：给出随机可逆的“目标矩阵”，玩家只用初等行变换把单位矩阵变成它。

import tkinter as tk
from tkinter import messagebox, Toplevel
import copy

# 公开接口：tk / messagebox / Toplevel / copy 以及 common 中的行变换原语。
# 说明：本文件的行号与原始字节码一一对应，行首的 @N 注释标明该语句
#       在原始源码中的行号；标注 # ?AMBIGUOUS 之处表示按行号约束
#       反推的写法（字节码本身不含缩进与空行信息）。
#
from common import (create_identity, generate_invertible_matrix, is_invertible,
                    matrices_equal, swap_rows, row_add, row_sub, row_scale,
                    row_divide, row_negate)


class LinearAlgebraGame:
    def __init__(self, master, n=2):
        """\nmaster: 游戏窗口（Toplevel）\nn: 矩阵阶数（1~15）\n"""



        self.master = master
        self.n = n
        master.title(f'复原模式 - {n}阶矩阵恢复目标矩阵')
        master.configure(bg='white')
        master.bind_all('<Key>', self.on_key_press)


        self.left_frame = tk.Frame(master, bg='white')
        self.left_frame.pack(side='left', padx=20, pady=20, expand=True, fill='both')
        self.right_frame = tk.Frame(master, bg='white')
        self.right_frame.pack(side='right', padx=20, pady=20, expand=True, fill='both')


        self.target_frame = tk.Frame(self.left_frame, bg='white')
        self.target_frame.pack()
        self.target_reset_button = tk.Button(
            self.target_frame, text='↺', font=('Arial', 14), command=self.reset_target,
            bg='white', fg='black', bd=1)
        self.target_reset_button.pack(anchor='nw')
        self.target_matrix_display = tk.Frame(self.left_frame, bg='white')
        self.target_matrix_display.pack(pady=10)

        self.current_frame = tk.Frame(self.right_frame, bg='white')
        self.current_frame.pack()
        self.current_reset_button = tk.Button(
            self.current_frame, text='↺', font=('Arial', 14), command=self.reset_current,
            bg='white', fg='black', bd=1)
        self.current_reset_button.pack(anchor='nw')
        self.current_matrix_display = tk.Frame(self.right_frame, bg='white')
        self.current_matrix_display.pack(pady=10)

        self.target_matrix = []
        self.matrix = []
        self.current_row = None
        self.last_row = None
        self.history = []
        self.redo_stack = []


        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None


        self.last_target_matrix = None


        self.back_button = tk.Button(
            master, text='返回主界面', font=('Arial', 9), command=self.back_to_main,
            bg='#cccccc', fg='black')
        self.back_button.place(relx=0.95, rely=0.95, anchor='se')

        self.new_game()


        self.help_button = tk.Button(
            master, text='?', font=('Arial', 14), command=self.open_help,
            bg='white', fg='black', bd=1)
        self.help_button.place(relx=1.0, x=-30, y=10, anchor='ne')
        self.help_button.lift()

        self.adjust_window_size()
        self.help_button.lift()

    def adjust_window_size(self):
        """根据阶数动态调整窗口大小，确保高阶矩阵不溢出"""

        cell_width_px = 30
        cell_height_px = 25
        margin_x = 200
        margin_y = 150
        win_width = self.n * cell_width_px * 2 + margin_x
        win_height = self.n * cell_height_px + margin_y

        win_width = max(500, win_width)
        win_height = max(400, win_height)

        screen_width = self.master.winfo_screenwidth()
        screen_height = self.master.winfo_screenheight()
        if win_width > screen_width:
            win_width = screen_width - 50
        if win_height > screen_height:
            win_height = screen_height - 50
        self.master.geometry(f'{win_width}x{win_height}')


    def new_game(self):
        """重新生成随机可逆目标矩阵（确保与上一次不同），当前矩阵重置为单位矩阵"""

        while True:
            new_target = generate_invertible_matrix(self.n)
            if self.last_target_matrix is not None and matrices_equal(new_target, self.last_target_matrix):
                continue
            self.target_matrix = new_target
            self.last_target_matrix = copy.deepcopy(new_target)

            break
        self.matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear(); self.redo_stack.clear()
        self.reset_a_d_record(); self.refresh_display()
    def reset_target(self):
        """重置目标矩阵（重新生成随机可逆矩阵，确保与当前不同）"""
        while True:
            new_target = generate_invertible_matrix(self.n)
            if matrices_equal(new_target, self.target_matrix):
                continue
            self.target_matrix = new_target
            self.last_target_matrix = copy.deepcopy(new_target)
            break
        self.refresh_display()
    def reset_current(self):
        """重置当前矩阵（恢复为单位矩阵）"""
        self.matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear(); self.redo_stack.clear()
        self.reset_a_d_record()
        self.refresh_display()
    def check_win(self):
        """通关检测，若胜利则返回 True（由外部处理进度）"""
        if matrices_equal(self.matrix, self.target_matrix):
            messagebox.showinfo('胜利', f'恭喜！{self.n}阶矩阵已复原为目标矩阵。')
            return True
        return False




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


    def reset_a_d_record(self):
        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None

    def handle_a_key(self):
        if self.current_row is None:
            return
        self.save_state()
        same_row = self.last_op_row == self.current_row
        if self.last_op_type == 'a' and same_row and self.last_op_factor is not None:
            divisor = self.last_op_factor
            self.row_scale(self.current_row, divisor)
            new_factor = divisor + 1

        else:
            new_factor = 2
        self.row_divide(self.current_row, new_factor)

        self.last_op_type = 'a'; self.last_op_factor = new_factor
        self.last_op_row = self.current_row
        self.refresh_display()
        self.check_win()
    def handle_d_key(self):
        if self.current_row is None:
            return
        self.save_state()
        same_row = self.last_op_row == self.current_row
        if self.last_op_type == 'd' and same_row and self.last_op_factor is not None:
            factor = self.last_op_factor
            self.row_divide(self.current_row, factor)
            new_factor = factor + 1

        else:
            new_factor = 2
        self.row_scale(self.current_row, new_factor)

        self.last_op_type = 'd'; self.last_op_factor = new_factor
        self.last_op_row = self.current_row
        self.refresh_display()
        self.check_win()
    def handle_f_key(self):
        if self.current_row is None:
            return
        self.save_state()
        self.row_negate(self.current_row)
        self.reset_a_d_record()
        self.refresh_display()
        self.check_win()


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


    def on_key_press(self, event):
        if event.state & 4:
            if event.keysym in [str(i) for i in range(1, self.n + 1)]:
                row = int(event.keysym) - 1
                self.select_row(row, from_mouse=False)
                return

        key = event.keysym.lower()
        if key == 'w':
            self.move_up(); return
        if key == 's':
            self.move_down(); return
        if key == 'r':
            self.swap_with_last(); return
        if key == 'q':
            self.subtract_last(); return
        if key == 'e':
            self.add_last(); return
        if key == 'a':
            self.handle_a_key(); return
        if key == 'd':
            self.handle_d_key(); return
        if key == 'f':
            self.handle_f_key(); return
        if key == 'z':
            self.undo(); return
        if key == 'x':
            self.redo(); return

        self.reset_a_d_record()

    def move_up(self):
        if self.current_row is None or self.current_row == 0:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row - 1)
        self.current_row -= 1
        self.reset_a_d_record()
        self.refresh_display()
        self.check_win()

    def move_down(self):
        if self.current_row is None or self.current_row == self.n - 1:
            return
        self.save_state()
        self.swap_rows(self.current_row, self.current_row + 1)
        self.current_row += 1
        self.reset_a_d_record()
        self.refresh_display()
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
        self.refresh_display()
        self.check_win()

    def subtract_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_sub(self.current_row, self.last_row)
        self.reset_a_d_record()
        self.refresh_display()
        self.check_win()

    def add_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.row_add(self.current_row, self.last_row)
        self.reset_a_d_record()
        self.refresh_display()
        self.check_win()

    def select_row(self, row_idx, from_mouse=True):
        if row_idx < 0 or row_idx >= self.n:
            return
        if self.current_row is not None and row_idx != self.current_row:
            self.reset_a_d_record()
            self.last_row = self.current_row
            self.current_row = row_idx
        elif self.current_row is None:
            self.current_row = row_idx
        self.refresh_display()


    def display_matrix(self, parent, matrix,
                       current_row=None, last_row=None, is_target=False):
        """动态缩放单元格大小以适应高阶矩阵"""
        cell_width = max(3, 8 - self.n // 3)
        cell_height = 1
        font_size = max(9, 12 - self.n // 5)
        for i in range(self.n):
            for j in range(self.n):
                val = matrix[i][j]
                if val.denominator == 1:
                    text = f'{val.numerator}'
                else:
                    text = f'{val.numerator}/{val.denominator}'
                label = tk.Label(parent, text=text, width=cell_width, height=cell_height,
                                 borderwidth=1, relief='solid', font=('Arial', font_size),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                if is_target: continue
                label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))
                if current_row is not None and i == current_row:
                    label.config(bg='lightgreen')
                elif last_row is not None and i == last_row:
                    label.config(bg='lightyellow')

    def refresh_display(self):
        for widget in self.current_matrix_display.winfo_children():
            widget.destroy()
        for widget in self.target_matrix_display.winfo_children():
            widget.destroy()

        self.display_matrix(self.target_matrix_display, self.target_matrix, is_target=True)
        self.display_matrix(self.current_matrix_display, self.matrix,
                            current_row=self.current_row, last_row=self.last_row, is_target=False)


    def back_to_main(self):
        self.master.destroy()


    def open_help(self):
        help_win = Toplevel(self.master)
        help_win.title('操作说明')
        help_win.geometry('450x550')
        help_win.configure(bg='white')


        text = tk.Text(help_win,
                        bg='white', fg='black',
                        wrap='word', font=('Arial', 10))
        text.pack(fill='both', expand=True, padx=10, pady=10)
        instructions = '\n【游戏目标】\n通过行变换将右侧的单位矩阵变为左侧的目标矩阵（随机生成的可逆矩阵）。\n\n【界面布局】\n• 左侧：目标矩阵（可独立重置）\n• 右侧：当前矩阵（可独立重置为单位矩阵）\n• 矩阵阶数由外部控制（每通关一次增加一阶）。\n\n【选择行】（当前矩阵）\n• 鼠标单击某行 → 选中（绿色）\n• Ctrl + 数字键（1~当前阶数）→ 选中对应行\n\n【行操作】（需先选中当前行）\n• w / s   : 与上一行/下一行交换\n• r       : 当前行与上一次选中的行交换\n• q       : 当前行减去上一次选中的行\n• e       : 当前行加上上一次选中的行\n• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...\n• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...\n• f       : 当前行取负（乘以 -1）\n\n【撤销/恢复】\n• z       : 撤销上一步\n• x       : 恢复（重做）\n\n【重置功能】\n• 每个矩阵左上角都有 ↺ 按钮，分别重置对应矩阵（目标矩阵重新随机生成，当前矩阵恢复为单位矩阵）。\n\n【提示】\n• 上一次选中的行显示为黄色，当前行绿色。\n• 右上角“?”按钮可随时查看此说明。\n• 右下角“返回主界面”按钮可随时退出。\n        '































        text.insert('1.0', instructions)
        text.config(state='disabled')




if __name__ == '__main__':
    root = tk.Tk()
    game = LinearAlgebraGame(root, n=2)
    root.mainloop()
