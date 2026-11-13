"""Generate _reconstructed/matrix2.py with exact original line numbers.

Statement line numbers come from the original bytecode line table
(_tools/matrix2_disasm.txt).  Each body entry may carry a leading marker
`@N|` meaning "this statement must be emitted on source line N"; the writer
emits blank lines as needed.  All indentation is explicit in the literals.
"""
import io
import re
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

OUT = r"C:\Users\DREAM\Downloads\C++课程设计\_reconstructed\matrix2.py"

HELP = ('\n【游戏目标】\n通过行变换将右侧的单位矩阵变为左侧的目标矩阵（随机生成的可逆矩阵）。\n\n'
        '【界面布局】\n• 左侧：目标矩阵（可独立重置）\n• 右侧：当前矩阵（可独立重置为单位矩阵）\n'
        '• 矩阵阶数由外部控制（每通关一次增加一阶）。\n\n【选择行】（当前矩阵）\n'
        '• 鼠标单击某行 → 选中（绿色）\n• Ctrl + 数字键（1~当前阶数）→ 选中对应行\n\n'
        '【行操作】（需先选中当前行）\n• w / s   : 与上一行/下一行交换\n'
        '• r       : 当前行与上一次选中的行交换\n• q       : 当前行减去上一次选中的行\n'
        '• e       : 当前行加上上一次选中的行\n'
        '• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...\n'
        '• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...\n'
        '• f       : 当前行取负（乘以 -1）\n\n【撤销/恢复】\n• z       : 撤销上一步\n'
        '• x       : 恢复（重做）\n\n【重置功能】\n'
        '• 每个矩阵左上角都有 ↺ 按钮，分别重置对应矩阵（目标矩阵重新随机生成，当前矩阵恢复为单位矩阵）。\n\n'
        '【提示】\n• 上一次选中的行显示为黄色，当前行绿色。\n'
        '• 右上角“?”按钮可随时查看此说明。\n• 右下角“返回主界面”按钮可随时退出。\n        ')

# ---------------------------------------------------------------- method blocks
# (def_line, [signature lines, already indented], [body entries])
B = []


def m(def_line, sig, body):
    B.append((def_line, sig, body))


m(22, ['def __init__(self, master, n=2):'], [
    '@23|' + r'"""\nmaster: 游戏窗口（Toplevel）\nn: 矩阵阶数（1~15）\n"""',
    "@27|self.master = master",
    "@28|self.n = n",
    "@29|master.title(f'复原模式 - {n}阶矩阵恢复目标矩阵')",
    "@30|master.configure(bg='white')",
    "@31|master.bind_all('<Key>', self.on_key_press)",
    "@34|self.left_frame = tk.Frame(master, bg='white')",
    "@35|self.left_frame.pack(side='left', padx=20, pady=20, expand=True, fill='both')",
    "@36|self.right_frame = tk.Frame(master, bg='white')",
    "@37|self.right_frame.pack(side='right', padx=20, pady=20, expand=True, fill='both')",
    "@40|self.target_frame = tk.Frame(self.left_frame, bg='white')",
    "@41|self.target_frame.pack()",
    "@42|self.target_reset_button = tk.Button(",
    "@43|    self.target_frame, text='↺', font=('Arial', 14), command=self.reset_target,",
    "@44|    bg='white', fg='black', bd=1)",
    "@45|self.target_reset_button.pack(anchor='nw')",
    "@46|self.target_matrix_display = tk.Frame(self.left_frame, bg='white')",
    "@47|self.target_matrix_display.pack(pady=10)",
    "@49|self.current_frame = tk.Frame(self.right_frame, bg='white')",
    "@50|self.current_frame.pack()",
    "@51|self.current_reset_button = tk.Button(",
    "@52|    self.current_frame, text='↺', font=('Arial', 14), command=self.reset_current,",
    "@53|    bg='white', fg='black', bd=1)",
    "@54|self.current_reset_button.pack(anchor='nw')",
    "@55|self.current_matrix_display = tk.Frame(self.right_frame, bg='white')",
    "@56|self.current_matrix_display.pack(pady=10)",
    "@58|self.target_matrix = []",
    "@59|self.matrix = []",
    "@60|self.current_row = None",
    "@61|self.last_row = None",
    "@62|self.history = []",
    "@63|self.redo_stack = []",
    "@66|self.last_op_type = None",
    "@67|self.last_op_factor = None",
    "@68|self.last_op_row = None",
    "@71|self.last_target_matrix = None",
    "@74|self.back_button = tk.Button(",
    "@75|    master, text='返回主界面', font=('Arial', 9), command=self.back_to_main,",
    "@76|    bg='#cccccc', fg='black')",
    "@77|self.back_button.place(relx=0.95, rely=0.95, anchor='se')",
    "@79|self.new_game()",
    "@82|self.help_button = tk.Button(",
    "@83|    master, text='?', font=('Arial', 14), command=self.open_help,",
    "@84|    bg='white', fg='black', bd=1)",
    "@85|self.help_button.place(relx=1.0, x=-30, y=10, anchor='ne')",
    "@86|self.help_button.lift()",
    "@88|self.adjust_window_size()",
    "@89|self.help_button.lift()",
])

m(91, ['def adjust_window_size(self):',
       '    """根据阶数动态调整窗口大小，确保高阶矩阵不溢出"""'], [
    "@94|cell_width_px = 30",
    "@95|cell_height_px = 25",
    "@96|margin_x = 200",
    "@97|margin_y = 150",
    "@98|win_width = self.n * cell_width_px * 2 + margin_x",
    "@99|win_height = self.n * cell_height_px + margin_y",
    "@101|win_width = max(500, win_width)",
    "@102|win_height = max(400, win_height)",
    "@104|screen_width = self.master.winfo_screenwidth()",
    "@105|screen_height = self.master.winfo_screenheight()",
    "@106|if win_width > screen_width:",
    "@107|    win_width = screen_width - 50",
    "@108|if win_height > screen_height:",
    "@109|    win_height = screen_height - 50",
    "@110|self.master.geometry(f'{win_width}x{win_height}')",
])

m(113, ['def new_game(self):',
        '    """重新生成随机可逆目标矩阵（确保与上一次不同），当前矩阵重置为单位矩阵"""'], [
    "@116|while True:",
    "@117|    new_target = generate_invertible_matrix(self.n)",
    "@118|    if self.last_target_matrix is not None and matrices_equal(new_target, self.last_target_matrix):",
    "@119|        continue",
    "@120|    self.target_matrix = new_target",
    "@121|    self.last_target_matrix = copy.deepcopy(new_target)",
    "@123|    break",
    "@124|self.matrix = create_identity(self.n)",
    "@125|self.current_row = None",
    "@126|self.last_row = None",
    "@127|self.history.clear(); self.redo_stack.clear()",
    "@128|self.reset_a_d_record(); self.refresh_display()",
])

m(129, ['def reset_target(self):',
        '    """重置目标矩阵（重新生成随机可逆矩阵，确保与当前不同）"""'], [
    "@131|while True:",
    "@132|    new_target = generate_invertible_matrix(self.n)",
    "@133|    if matrices_equal(new_target, self.target_matrix):",
    "@134|        continue",
    "@135|    self.target_matrix = new_target",
    "@136|    self.last_target_matrix = copy.deepcopy(new_target)",
    "@137|    break",
    "@138|self.refresh_display()",
])

m(139, ['def reset_current(self):',
        '    """重置当前矩阵（恢复为单位矩阵）"""'], [
    "@141|self.matrix = create_identity(self.n)",
    "@142|self.current_row = None",
    "@143|self.last_row = None",
    "@144|self.history.clear(); self.redo_stack.clear()",
    "@145|self.reset_a_d_record()",
    "@146|self.refresh_display()",
])

m(147, ['def check_win(self):',
        '    """通关检测，若胜利则返回 True（由外部处理进度）"""'], [
    "@149|if matrices_equal(self.matrix, self.target_matrix):",
    "@150|    messagebox.showinfo('胜利', f'恭喜！{self.n}阶矩阵已复原为目标矩阵。')",
    "@151|    return True",
    "@152|return False",
])

m(157, ['def swap_rows(self, i, j):'], ["@158|swap_rows(self.matrix, i, j)"])
m(160, ['def row_add(self, target, src, factor=1):'],
  ["@161|row_add(self.matrix, target, src, factor)"])
m(163, ['def row_sub(self, target, src, factor=1):'],
  ["@164|row_sub(self.matrix, target, src, factor)"])
m(166, ['def row_scale(self, row, factor):'], ["@167|row_scale(self.matrix, row, factor)"])
m(169, ['def row_divide(self, row, divisor):'], ["@170|row_divide(self.matrix, row, divisor)"])
m(172, ['def row_negate(self, row):'], ["@173|row_negate(self.matrix, row)"])

m(176, ['def reset_a_d_record(self):'], [
    "@177|self.last_op_type = None",
    "@178|self.last_op_factor = None",
    "@179|self.last_op_row = None",
])

m(181, ['def handle_a_key(self):'], [
    "@182|if self.current_row is None:",
    "@183|    return",
    "@184|self.save_state()",
    "@185|same_row = self.last_op_row == self.current_row",
    "@186|if self.last_op_type == 'a' and same_row and self.last_op_factor is not None:",
    "@187|    divisor = self.last_op_factor",
    "@188|    self.row_scale(self.current_row, divisor)",
    "@189|    new_factor = divisor + 1",
    "@191|else:",
    "@192|    new_factor = 2",
    "@193|self.row_divide(self.current_row, new_factor)",
    "@195|self.last_op_type = 'a'; self.last_op_factor = new_factor",
    "@196|self.last_op_row = self.current_row",
    "@197|self.refresh_display()",
    "@198|self.check_win()",
])

m(199, ['def handle_d_key(self):'], [
    "@200|if self.current_row is None:",
    "@201|    return",
    "@202|self.save_state()",
    "@203|same_row = self.last_op_row == self.current_row",
    "@204|if self.last_op_type == 'd' and same_row and self.last_op_factor is not None:",
    "@205|    factor = self.last_op_factor",
    "@206|    self.row_divide(self.current_row, factor)",
    "@207|    new_factor = factor + 1",
    "@209|else:",
    "@210|    new_factor = 2",
    "@211|self.row_scale(self.current_row, new_factor)",
    "@213|self.last_op_type = 'd'; self.last_op_factor = new_factor",
    "@214|self.last_op_row = self.current_row",
    "@215|self.refresh_display()",
    "@216|self.check_win()",
])

m(217, ['def handle_f_key(self):'], [
    "@218|if self.current_row is None:",
    "@219|    return",
    "@220|self.save_state()",
    "@221|self.row_negate(self.current_row)",
    "@222|self.reset_a_d_record()",
    "@223|self.refresh_display()",
    "@224|self.check_win()",
])

m(227, ['def save_state(self):'], [
    "@228|self.history.append(copy.deepcopy(self.matrix))",
    "@229|self.redo_stack.clear()",
    "@230|if len(self.history) > 100:",
    "@231|    self.history.pop(0)",
])

m(233, ['def undo(self):'], [
    "@234|if self.history:",
    "@235|    self.redo_stack.append(copy.deepcopy(self.matrix))",
    "@236|    self.matrix = self.history.pop()",
    "@237|    self.refresh_display()",
    "@238|    self.reset_a_d_record()",
])

m(240, ['def redo(self):'], [
    "@241|if self.redo_stack:",
    "@242|    self.history.append(copy.deepcopy(self.matrix))",
    "@243|    self.matrix = self.redo_stack.pop()",
    "@244|    self.refresh_display()",
    "@245|    self.reset_a_d_record()",
])

m(248, ['def on_key_press(self, event):'], [
    "@249|if event.state & 4:",
    "@250|    if event.keysym in [str(i) for i in range(1, self.n + 1)]:",
    "@251|        row = int(event.keysym) - 1",
    "@252|        self.select_row(row, from_mouse=False)",
    "@253|        return",
    "@255|key = event.keysym.lower()",
    "@256|if key == 'w':",
    "@257|    self.move_up(); return",
    "@258|if key == 's':",
    "@259|    self.move_down(); return",
    "@260|if key == 'r':",
    "@261|    self.swap_with_last(); return",
    "@262|if key == 'q':",
    "@263|    self.subtract_last(); return",
    "@264|if key == 'e':",
    "@265|    self.add_last(); return",
    "@266|if key == 'a':",
    "@267|    self.handle_a_key(); return",
    "@268|if key == 'd':",
    "@269|    self.handle_d_key(); return",
    "@270|if key == 'f':",
    "@271|    self.handle_f_key(); return",
    "@272|if key == 'z':",
    "@273|    self.undo(); return",
    "@274|if key == 'x':",
    "@275|    self.redo(); return",
    "@277|self.reset_a_d_record()",
])

m(279, ['def move_up(self):'], [
    "@280|if self.current_row is None or self.current_row == 0:",
    "@281|    return",
    "@282|self.save_state()",
    "@283|self.swap_rows(self.current_row, self.current_row - 1)",
    "@284|self.current_row -= 1",
    "@285|self.reset_a_d_record()",
    "@286|self.refresh_display()",
    "@287|self.check_win()",
])

m(289, ['def move_down(self):'], [
    "@290|if self.current_row is None or self.current_row == self.n - 1:",
    "@291|    return",
    "@292|self.save_state()",
    "@293|self.swap_rows(self.current_row, self.current_row + 1)",
    "@294|self.current_row += 1",
    "@295|self.reset_a_d_record()",
    "@296|self.refresh_display()",
    "@297|self.check_win()",
])

m(299, ['def swap_with_last(self):'], [
    "@300|if self.current_row is None or self.last_row is None or self.current_row == self.last_row:",
    "@301|    return",
    "@302|self.save_state()",
    "@303|self.swap_rows(self.current_row, self.last_row)",
    "@304|new_cur = self.last_row",
    "@305|new_last = self.current_row",
    "@306|self.current_row, self.last_row = new_cur, new_last",
    "@307|self.reset_a_d_record()",
    "@308|self.refresh_display()",
    "@309|self.check_win()",
])

m(311, ['def subtract_last(self):'], [
    "@312|if self.current_row is None or self.last_row is None:",
    "@313|    return",
    "@314|self.save_state()",
    "@315|self.row_sub(self.current_row, self.last_row)",
    "@316|self.reset_a_d_record()",
    "@317|self.refresh_display()",
    "@318|self.check_win()",
])

m(320, ['def add_last(self):'], [
    "@321|if self.current_row is None or self.last_row is None:",
    "@322|    return",
    "@323|self.save_state()",
    "@324|self.row_add(self.current_row, self.last_row)",
    "@325|self.reset_a_d_record()",
    "@326|self.refresh_display()",
    "@327|self.check_win()",
])

m(329, ['def select_row(self, row_idx, from_mouse=True):'], [
    "@330|if row_idx < 0 or row_idx >= self.n:",
    "@331|    return",
    "@332|if self.current_row is not None and row_idx != self.current_row:",
    "@333|    self.reset_a_d_record()",
    "@334|    self.last_row = self.current_row",
    "@335|    self.current_row = row_idx",
    "@336|elif self.current_row is None:",
    "@337|    self.current_row = row_idx",
    "@338|self.refresh_display()",
])

m(341, ['def display_matrix(self, parent, matrix,',
        '                   current_row=None, last_row=None, is_target=False):',
        '    """动态缩放单元格大小以适应高阶矩阵"""'], [
    "@344|cell_width = max(3, 8 - self.n // 3)",
    "@345|cell_height = 1",
    "@346|font_size = max(9, 12 - self.n // 5)",
    "@347|for i in range(self.n):",
    "@348|    for j in range(self.n):",
    "@349|        val = matrix[i][j]",
    "@350|        if val.denominator == 1:",
    "@351|            text = f'{val.numerator}'",
    "@352|        else:",
    "@353|            text = f'{val.numerator}/{val.denominator}'",
    "@354|        label = tk.Label(parent, text=text, width=cell_width, height=cell_height,",
    "@355|                         borderwidth=1, relief='solid', font=('Arial', font_size),",
    "@356|                         bg='white', fg='black')",
    "@357|        label.grid(row=i, column=j, padx=1, pady=1)",
    "@358|        if is_target: continue",
    "@359|        label.bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))",
    "@360|        if current_row is not None and i == current_row:",
    "@361|            label.config(bg='lightgreen')",
    "@362|        elif last_row is not None and i == last_row:",
    "@363|            label.config(bg='lightyellow')",
])

m(365, ['def refresh_display(self):'], [
    "@366|for widget in self.current_matrix_display.winfo_children():",
    "@367|    widget.destroy()",
    "@368|for widget in self.target_matrix_display.winfo_children():",
    "@369|    widget.destroy()",
    "@371|self.display_matrix(self.target_matrix_display, self.target_matrix, is_target=True)",
    "@372|self.display_matrix(self.current_matrix_display, self.matrix,",
    "@373|                    current_row=self.current_row, last_row=self.last_row, is_target=False)",
])

m(376, ['def back_to_main(self):'], ["@377|self.master.destroy()"])

m(380, ['def open_help(self):'], [
    "@381|help_win = Toplevel(self.master)",
    "@382|help_win.title('操作说明')",
    "@383|help_win.geometry('450x550')",
    "@384|help_win.configure(bg='white')",
    "@387|text = tk.Text(help_win,",
    "@388|                bg='white', fg='black',",
    "@389|                wrap='word', font=('Arial', 10))",
    "@390|text.pack(fill='both', expand=True, padx=10, pady=10)",
    "@391|instructions = " + repr(HELP),
    "@423|text.insert('1.0', instructions)",
    "@424|text.config(state='disabled')",
])

CLASS_LINE = 21
GUARD_LINE = 427

HEADER = [
    "# matrix2.py —— 游戏模式 2：复原模式（由字节码逆向还原）",
    "#",
    "# 行号与原始字节码记录的行号一致，便于与反汇编逐条对照。",
    "# 还原来源：_tools/matrix2_disasm.txt（PyInstaller 打包的 Python 3.14 代码对象）",
    "# 玩法：给出随机可逆的“目标矩阵”，玩家只用初等行变换把单位矩阵变成它。",
    "",
    "import tkinter as tk",
    "from tkinter import messagebox, Toplevel",
    "import copy",
    "",
    "# 公开接口：tk / messagebox / Toplevel / copy 以及 common 中的行变换原语。",
    "# 说明：本文件的行号与原始字节码一一对应，行首的 @N 注释标明该语句",
    "#       在原始源码中的行号；标注 # ?AMBIGUOUS 之处表示按行号约束",
    "#       反推的写法（字节码本身不含缩进与空行信息）。",
    "#",
    "from common import (create_identity, generate_invertible_matrix, is_invertible,",
    "                    matrices_equal, swap_rows, row_add, row_sub, row_scale,",
    "                    row_divide, row_negate)",
    "",
    "",
    "class LinearAlgebraGame:",
]

TAIL = [
    "",
    "",
    "if __name__ == '__main__':",
    "    root = tk.Tk()",
    "    game = LinearAlgebraGame(root, n=2)",
    "    root.mainloop()",
]


def build():
    out = list(HEADER)
    if len(out) != CLASS_LINE:
        raise SystemExit(f"header {len(out)} != {CLASS_LINE}")
    for def_line, sig, body in B:
        out.extend([""] * (def_line - (len(out) + 1)))
        out.extend("    " + ln for ln in sig)
        for item in body:
            mt = re.match(r"^@(\d+)\|(.*)$", item)
            target, text = (int(mt.group(1)), mt.group(2)) if mt else (None, item)
            if target is not None:
                gap = target - (len(out) + 1)
                if gap < 0:
                    raise SystemExit(f"stmt {target} overshoot {-gap}: {text}")
                out.extend([""] * gap)
            out.append("        " + text)
    out.extend([""] * (GUARD_LINE - (len(out) + 1)))
    out.extend(TAIL)
    return out


def main():
    lines = build()
    with open(OUT, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines) + "\n")
    print("wrote", OUT, len(lines) + 1, "lines")


if __name__ == "__main__":
    main()
