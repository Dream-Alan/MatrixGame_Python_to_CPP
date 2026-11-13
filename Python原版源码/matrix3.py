# matrix3.py —— 游戏模式 3：自定义矩阵求逆（由字节码逆向还原）
#
# 行号尽量与原始字节码记录的行号一致，便于与反汇编对照。
# 还原来源：_tools/matrix3_disasm.txt（PyInstaller 打包的 Python 3.14 代码对象）
# 玩法：左侧为待求逆矩阵（默认为单位阵，可由用户自定义），右侧为单位阵；
#       每次初等行变换同时作用于左右两个矩阵，左侧化为单位阵即胜利。
# 注意：除标注 # ?AMBIGUOUS 之处外，字符串、数字、颜色、字体与控件参数
#       均逐字取自原始常量表。

import tkinter as tk
from tkinter import messagebox, Toplevel, simpledialog
import copy
from fractions import Fraction

# 公共工具函数（分数矩阵的行变换原语）
from common import create_identity, is_invertible, is_identity, swap_rows, row_add, row_sub, row_scale, row_divide, row_negate


# ---------------------------------------------------------------------------
# 左侧矩阵只显示、不可点击；所有操作都通过右侧矩阵的行选中后触发。
# ---------------------------------------------------------------------------
class CustomMatrixGame:
    def __init__(self, master, n, main_window=None):
        """
        master: 游戏窗口（Toplevel）
        n: 矩阵阶数（1~15）
        main_window: 主窗口（用于返回时恢复显示）
        """
        self.master = master
        self.n = n
        self.main_window = main_window
        master.title(f'求逆模式 - {n}阶矩阵求逆')
        master.configure(bg='white')
        master.bind_all('<Key>', self.on_key_press)

        # ---------- 矩阵状态 ----------
        self.left_matrix = []
        self.right_matrix = []
        self.current_row = None
        self.last_row = None
        self.history = []
        self.redo_stack = []

        # ---------- a / d 连击记录 ----------
        self.last_op_type = None
        self.last_op_factor = None
        self.last_op_row = None

        # ---------- 操作步骤文字记录 ----------
        self.operations = []

        # ---------- 左右两栏 ----------
        self.left_frame = tk.Frame(master, bg='white')
        self.left_frame.pack(side='left', padx=20, pady=20, expand=True, fill='both')
        self.right_frame = tk.Frame(master, bg='white')
        self.right_frame.pack(side='right', padx=20, pady=20, expand=True, fill='both')

        # ---------- 左侧：待求逆矩阵 + 自定义按钮 ----------
        self.left_display_frame = tk.Frame(self.left_frame, bg='white')
        self.left_display_frame.pack()
        self.customize_button = tk.Button(self.left_frame, text='自定义矩阵', font=('Arial', 10),
                                          command=self.customize_matrix, bg='white', fg='black')
        self.customize_button.pack(pady=5)

        # ---------- 右侧：工作矩阵 + 重置按钮 ----------
        self.right_display_frame = tk.Frame(self.right_frame, bg='white')
        self.right_display_frame.pack()
        self.reset_button = tk.Button(self.right_frame, text='重置', font=('Arial', 10),
                                      command=self.reset_to_custom, bg='white', fg='black')
        self.reset_button.pack(pady=5)

        # ---------- 右上角：帮助 ----------
        self.help_button = tk.Button(master, text='?', font=('Arial', 14),
                                     command=self.open_help, bg='white', fg='black', bd=1)
        self.help_button.place(relx=1.0, x=-10, y=10, anchor='ne')

        # ---------- 右下角：返回主界面 ----------
        self.back_button = tk.Button(master, text='返回主界面', font=('Arial', 9),
                                     command=self.back_to_main, bg='#cccccc', fg='black')
        self.back_button.place(relx=0.95, rely=0.95, anchor='se')

        # ---------- 初始状态：左侧为单位阵（即默认自定义矩阵） ----------
        self.default_left = create_identity(self.n)
        self.left_matrix = copy.deepcopy(self.default_left)
        self.right_matrix = create_identity(self.n)
        self.operations.clear()
        self.refresh_display()

        # 按阶数自适应窗口尺寸
        self.adjust_window_size()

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


    def check_win(self):
        """检查左侧矩阵是否为单位阵，若是则弹出胜利信息"""
        if is_identity(self.left_matrix):
            op_text = '\n'.join(self.operations) if self.operations else '无操作'
            msg = f'左侧矩阵已化为单位阵！\n\n操作步骤：\n{op_text}\n\n右侧矩阵即为原矩阵的逆矩阵：'
            inv_str = '\n'.join(['  '.join(str(self.right_matrix[i][j]) for j in range(self.n)) for i in range(self.n)])
            messagebox.showinfo('胜利', f'{msg}\n{inv_str}')
            return True
        return False


    def apply_to_both(self, func, *args):
        """对左右矩阵同时应用某个操作函数"""
        func(self.left_matrix, *args)
        func(self.right_matrix, *args)


    def save_state(self):
        self.history.append((copy.deepcopy(self.left_matrix), copy.deepcopy(self.right_matrix)))
        self.redo_stack.clear()
        if len(self.history) > 100:
            self.history.pop(0)

    def undo(self):
        if self.history:
            self.redo_stack.append((copy.deepcopy(self.left_matrix), copy.deepcopy(self.right_matrix)))
            self.left_matrix, self.right_matrix = copy.deepcopy(self.history.pop())
            self.refresh_display()
            self.reset_a_d_record()

    def redo(self):
        if self.redo_stack:
            self.history.append((copy.deepcopy(self.left_matrix), copy.deepcopy(self.right_matrix)))
            self.left_matrix, self.right_matrix = copy.deepcopy(self.redo_stack.pop())
            self.refresh_display()
            self.reset_a_d_record()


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
            self.apply_to_both(row_scale, self.current_row, divisor)
            new_factor = divisor + 1
        else:
            new_factor = 2
        self.apply_to_both(row_divide, self.current_row, new_factor)
        self.last_op_type = 'a'
        self.last_op_factor = new_factor
        self.last_op_row = self.current_row
        self.operations.append(f'第 {len(self.operations) + 1} 步：除以 {new_factor} (行 {self.current_row + 1})')
        self.refresh_display()
        self.check_win()

    def handle_d_key(self):
        if self.current_row is None:
            return
        self.save_state()
        same_row = (self.last_op_row == self.current_row)
        if self.last_op_type == 'd' and same_row and self.last_op_factor is not None:
            factor = self.last_op_factor
            self.apply_to_both(row_divide, self.current_row, factor)
            new_factor = factor + 1
        else:
            new_factor = 2
        self.apply_to_both(row_scale, self.current_row, new_factor)
        self.last_op_type = 'd'
        self.last_op_factor = new_factor
        self.last_op_row = self.current_row
        self.operations.append(f'第 {len(self.operations) + 1} 步：乘以 {new_factor} (行 {self.current_row + 1})')
        self.refresh_display()
        self.check_win()

    def handle_f_key(self):
        if self.current_row is None:
            return
        self.save_state()
        self.apply_to_both(row_negate, self.current_row)
        self.reset_a_d_record()
        self.operations.append(f'第 {len(self.operations) + 1} 步：取负 (行 {self.current_row + 1})')
        self.refresh_display()
        self.check_win()


    def move_up(self):
        if self.current_row is None or self.current_row == 0:
            return
        self.save_state()
        self.apply_to_both(swap_rows, self.current_row, self.current_row - 1)
        self.current_row -= 1
        self.reset_a_d_record()
        self.operations.append(f'第 {len(self.operations) + 1} 步：交换行 {self.current_row + 1} 与 {self.current_row + 2}')
        self.refresh_display()
        self.check_win()

    def move_down(self):
        if self.current_row is None or self.current_row == self.n - 1:
            return
        self.save_state()
        self.apply_to_both(swap_rows, self.current_row, self.current_row + 1)
        self.current_row += 1
        self.reset_a_d_record()
        self.operations.append(f'第 {len(self.operations) + 1} 步：交换行 {self.current_row} 与 {self.current_row + 1}')
        self.refresh_display()
        self.check_win()

    def swap_with_last(self):
        if self.current_row is None or self.last_row is None or self.current_row == self.last_row:
            return
        self.save_state()
        self.apply_to_both(swap_rows, self.current_row, self.last_row)
        new_cur = self.last_row
        new_last = self.current_row
        self.current_row, self.last_row = new_cur, new_last
        self.reset_a_d_record()
        self.operations.append(f'第 {len(self.operations) + 1} 步：交换当前行 {self.current_row + 1} 与上一次行 {self.last_row + 1}')
        self.refresh_display()
        self.check_win()

    def subtract_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.apply_to_both(row_sub, self.current_row, self.last_row)
        self.reset_a_d_record()
        self.operations.append(f'第 {len(self.operations) + 1} 步：行 {self.current_row + 1} 减去行 {self.last_row + 1}')
        self.refresh_display()
        self.check_win()

    def add_last(self):
        if self.current_row is None or self.last_row is None:
            return
        self.save_state()
        self.apply_to_both(row_add, self.current_row, self.last_row)
        self.reset_a_d_record()
        self.operations.append(f'第 {len(self.operations) + 1} 步：行 {self.current_row + 1} 加上行 {self.last_row + 1}')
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


    def customize_matrix(self):
        """打开窗口编辑左侧矩阵"""
        win = Toplevel(self.master)
        win.title('自定义矩阵')
        win.configure(bg='white')
        entries = []
        for i in range(self.n):
            row_entries = []
            for j in range(self.n):
                val = self.left_matrix[i][j]
                if val.denominator == 1:
                    default = str(val.numerator)
                else:
                    default = f'{val.numerator}/{val.denominator}'
                e = tk.Entry(win, width=8, font=('Arial', 12))
                e.insert(0, default)
                e.grid(row=i, column=j, padx=2, pady=2)
                row_entries.append(e)
            entries.append(row_entries)

        def save_matrix():
            try:
                new_mat = []
                for i in range(self.n):
                    row = []
                    for j in range(self.n):
                        text = entries[i][j].get().strip()
                        if '/' in text:
                            num, den = text.split('/')
                            val = Fraction(int(num), int(den))
                        else:
                            val = Fraction(int(text))
                        row.append(val)
                    new_mat.append(row)
                if not is_invertible(new_mat):
                    messagebox.showerror('错误', '矩阵不可逆，请重新输入')
                    return
                self.default_left = new_mat
                self.reset_to_custom()
                win.destroy()
            except Exception as e:
                messagebox.showerror('错误', f'输入无效: {e}')

        tk.Button(win, text='保存', command=save_matrix).grid(row=self.n, column=0, columnspan=self.n, pady=10)

    def reset_to_custom(self):
        """重置左侧矩阵为用户自定义矩阵，右侧为单位阵"""
        self.left_matrix = copy.deepcopy(self.default_left)
        self.right_matrix = create_identity(self.n)
        self.current_row = None
        self.last_row = None
        self.history.clear()
        self.redo_stack.clear()
        self.reset_a_d_record()
        self.operations.clear()
        self.refresh_display()


    def back_to_main(self):
        """关闭当前窗口并恢复主窗口"""
        self.master.destroy()
        if self.main_window:
            self.main_window.deiconify()


    def on_key_press(self, event):
        if event.state & 4:
            if event.keysym in [str(i) for i in range(1, self.n + 1)]:
                row = int(event.keysym) - 1
                self.select_row(row, from_mouse=False)
                return

        key = event.keysym.lower()  # ?AMBIGUOUS: 各分支若原文写作 elif 链，字节码与此完全一致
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


    def display_matrix(self, parent, matrix, current_row=None, last_row=None, is_target=False):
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
        for widget in self.left_display_frame.winfo_children():
            widget.destroy()
        for widget in self.right_display_frame.winfo_children():
            widget.destroy()

        self.display_matrix(self.left_display_frame, self.left_matrix, is_target=True)
        self.display_matrix(self.right_display_frame, self.right_matrix,
                            current_row=self.current_row, last_row=self.last_row, is_target=False)


    def open_help(self):
        help_win = Toplevel(self.master)
        help_win.title('操作说明')
        help_win.geometry('500x600')
        help_win.configure(bg='white')
        help_win.transient(self.master)
        text = tk.Text(help_win, bg='white', fg='black', wrap='word', font=('Arial', 10))
        text.pack(fill='both', expand=True, padx=10, pady=10)
        instructions = """
【游戏目标】
通过行变换将左侧矩阵化为单位阵，右侧矩阵将同步记录变换过程，最终成为原矩阵的逆矩阵。
（这是线性代数中求逆矩阵的标准方法）

【初始设置】
• 打开程序后，首先输入矩阵阶数 n（1~15）。
• 左侧矩阵初始为单位阵，您可以点击“自定义矩阵”按钮，在弹出窗口中输入任意可逆矩阵的元素（支持整数和分数，如 3/2）。
• 右侧矩阵为单位阵。

【操作方式】（作用于右侧矩阵，同时影响左侧）
• 鼠标单击右侧某行 → 选中（绿色）
• Ctrl + 数字键（1~当前阶数）→ 选中对应行

【行操作】（需先选中右侧行）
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

【重置】
• 点击右侧“重置”按钮，将左侧矩阵恢复为用户自定义的矩阵，右侧恢复为单位阵，并清空操作记录。

【胜利条件】
• 当左侧矩阵化为单位阵时，弹出窗口显示所有操作步骤以及右侧矩阵（即逆矩阵）。

【提示】
• 左侧矩阵不可直接点击，只能通过右侧操作间接改变。
• 操作步骤会按顺序记录，帮助您回顾求解过程。
• 右上角“?”按钮可随时查看此说明。
• 右下角“返回主界面”按钮可随时退出。
        """
        text.insert('1.0', instructions)
        text.config(state='disabled')


def start_custom_game(main_window=None):
    """启动自定义矩阵求逆游戏，main_window 为主窗口（用于返回时恢复）"""
    root = tk.Tk()
    root.withdraw()
    n = simpledialog.askinteger('阶数', '请输入矩阵阶数 (1~15):', minvalue=1, maxvalue=15, parent=root)
    if n is None:
        root.destroy()
        if main_window:
            main_window.deiconify()
        return
    root.deiconify()
    game = CustomMatrixGame(root, n, main_window)
    root.mainloop()


if __name__ == '__main__':
    # 直接运行本模块时启动游戏（不带主窗口参数）
    start_custom_game()
