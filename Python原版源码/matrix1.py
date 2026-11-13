# matrix1.py —— 游戏模式 1：化简模式（由字节码逆向还原）
# 来源：_tools/matrix1_disasm.txt（PyInstaller 打包的 Python 3.14 代码对象）
# 玩法：用初等行变换把随机生成的可逆矩阵化为单位矩阵。
# 说明：行号与原字节码记录的行号保持一致；字符串、颜色、字体、控件参数
#       均逐字取自常量表，未做任何翻译或改写。
#       无法从字节码唯一确定之处以 # ?AMBIGUOUS 标注。



import tkinter as tk
from tkinter import messagebox, Toplevel
import copy
from fractions import Fraction


from common import generate_invertible_matrix, is_identity, swap_rows, row_add, row_sub, row_scale, row_divide, row_negate


# ---------------------------------------------------------------------------
# 游戏模式 1：化简模式（简化版界面，只有一个矩阵）
# ---------------------------------------------------------------------------
class LinearAlgebraGame:
    def __init__(self, master, n=2):
        """
master: 游戏窗口（Toplevel）
n: 矩阵阶数（1~15）
"""
        self.master = master
        self.n = n
        master.title(f'化简模式 - {n}阶矩阵化为单位矩阵')
        master.configure(bg='white')
        master.bind_all('<Key>', self.on_key_press)

        # ---------- 左上角：重置当前关卡 ----------
        self.reset_button = tk.Button(master, text='↺', font=('Arial', 14),
                                      command=self.reset_level, bg='white', fg='black', bd=1)
        self.reset_button.place(relx=0, x=10, y=10, anchor='nw')

        # ---------- 右上角：操作说明 ----------
        self.help_button = tk.Button(master, text='?', font=('Arial', 14),
                                     command=self.open_help, bg='white', fg='black', bd=1)
        self.help_button.place(relx=1.0, x=-10, y=10, anchor='ne')

        # ---------- 数据状态 ----------
        self.matrix = []
        self.current_row = None
        self.last_row = None
        self.history = []
        self.redo_stack = []

        # a / d 连续按键记录
        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None

        # ---------- 矩阵显示容器 ----------
        self.matrix_frame = tk.Frame(master, bg='white')
        self.matrix_frame.pack(pady=30, padx=20, expand=True)

        # ---------- 右下角：返回主界面 ----------
        self.back_button = tk.Button(master, text='返回主界面', font=('Arial', 9),
                                     command=self.back_to_main, bg='#cccccc', fg='black')
        self.back_button.place(relx=0.95, rely=0.95, anchor='se')

        # ---------- 开始游戏 ----------
        self.new_game()

        # 根据阶数调整窗口大小
        self.adjust_window_size()

    def adjust_window_size(self):
        """根据矩阵阶数调整窗口大小，避免溢出"""
        cell_width = 70
        cell_height = 40
        margin = 50
        win_width = max(400, self.n * cell_width + margin)
        win_height = max(400, self.n * cell_height + margin + 80)
        self.master.geometry(f'{win_width}x{win_height}')


    def reset_level(self):
        """重置当前关卡（重新生成同阶矩阵）"""
        self.new_game()

    def new_game(self):
        """重新生成随机可逆矩阵，重置所有状态"""
        self.matrix = generate_invertible_matrix(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.refresh_display()

    def check_win(self):
        """通关检测，若胜利则返回 True（由外部处理进度）"""
        if is_identity(self.matrix):
            messagebox.showinfo('胜利', f'恭喜！{self.n}阶矩阵已化为单位矩阵。')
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
        self.last_op_type = 'a'
        self.last_op_factor = new_factor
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
        self.last_op_type = 'd'
        self.last_op_factor = new_factor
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
        # Ctrl + 数字键选择行
        if event.state & 4:
            if event.keysym in [str(i) for i in range(1, self.n + 1)]:
                row = int(event.keysym) - 1
                self.select_row(row, from_mouse=False)
                return
        # ?AMBIGUOUS: 键分支中“调用语句”与 return 共享同一行号；if / elif 写法编译结果相同，无法区分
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


    def refresh_display(self):
        for widget in self.matrix_frame.winfo_children():
            widget.destroy()

        cell_width = max(6, 8 - self.n // 5)
        cell_height = 2

        for i in range(self.n):
            for j in range(self.n):
                val = self.matrix[i][j]
                if val.denominator == 1:
                    text = f'{val.numerator}'
                else:
                    text = f'{val.numerator}/{val.denominator}'
                label = tk.Label(self.matrix_frame, text=text, width=cell_width, height=cell_height,
                                 borderwidth=1, relief='solid', font=('Arial', 12),
                                 bg='white', fg='black')
                label.grid(row=i, column=j, padx=1, pady=1)
                label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))
                if self.current_row is not None and i == self.current_row:
                    label.config(bg='lightgreen')
                elif self.last_row is not None and i == self.last_row:
                    label.config(bg='lightyellow')


    def back_to_main(self):
        self.master.destroy()


    def open_help(self):
        help_win = Toplevel(self.master)
        help_win.title('操作说明')
        help_win.geometry('400x500')
        help_win.configure(bg='white')
        help_win.transient(self.master)
        text = tk.Text(help_win, bg='white', fg='black', wrap='word', font=('Arial', 10))
        text.pack(fill='both', expand=True, padx=10, pady=10)
        instructions = '''
【游戏目标】
通过行变换将随机矩阵化为单位矩阵。

【选择行】
• 鼠标单击某行 → 选中（绿色）
• Ctrl + 数字键（1~当前阶数）→ 选中对应行

【行操作】（需先选中当前行）
• w / s   : 与上一行/下一行交换
• r       : 当前行与上一次选中的行交换
• q       : 当前行减去上一次选中的行
• e       : 当前行加上上一次选中的行
• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...
• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...
• f       : 当前行取负（乘以 -1）

【撤销/恢复】
• z       : 撤销上一步
• x       : 恢复（重做）

【特殊规则】
• 乘除操作连续按同一键时因子递增；按其他键或鼠标点击不同行则重置为从2开始。
• 每通关一次，矩阵阶数+1（由外部控制，本窗口仅显示当前关卡）。

【提示】
• 上一次选中的行显示为黄色，当前行绿色。
• 右上角“?”按钮可随时查看此说明。
• 右下角“返回主界面”按钮可随时退出。
        '''
        text.insert('1.0', instructions)
        text.config(state='disabled')


if __name__ == '__main__':
    root = tk.Tk()
    game = LinearAlgebraGame(root, n=2)
    root.mainloop()
