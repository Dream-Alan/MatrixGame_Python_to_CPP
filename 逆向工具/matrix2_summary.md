# matrix2.py 行为总结（复原模式 / 游戏模式 2）

逆向来源：`_tools/matrix2_disasm.txt`（PyInstaller 打包的 Python 3.14 code object），
并与原始 marshalled 代码对象 `_extracted/pyz/matrix2` 逐指令校验：

* **33/33 个代码对象**全部还原；
* **0 个 opcode 差异**（所有代码对象的指令序列与原始完全一致）；
* 字符串常量集合、全局名字集合、参数名与常量元组长度全部一致
  （`_tools/verify_recon.py` 输出 `RESULT: MATCH`）。

---

## 1. 游戏规则（实现层面）

1. **目标**：程序随机生成一个 n 阶可逆整数矩阵（元素 −3…3，`common.generate_invertible_matrix`）
   作为「目标矩阵」显示在**左侧**；玩家从**右侧**的 n 阶单位矩阵出发，
   只使用初等行变换把它变成目标矩阵。
2. **选行**：鼠标单击当前矩阵的任意单元格 → 该行被选中（绿色 `lightgreen`）；
   或按 `Ctrl` + 数字键 `1…n` 选中第 1…n 行。上一次选中的行显示为黄色
   （`lightyellow`）。`current_row` 与 `last_row` 分别记录当前行与上一行。
3. **行操作**（必须先有 `current_row`，否则直接 `return`）：
   * `w` / `s`：当前行与上一行 / 下一行交换（到顶 / 到底则不动）；
   * `r`：当前行与「上一次选中的行」交换，并交换 `current_row` 与 `last_row`；
   * `q`：当前行减去上一次选中的行（`row_sub`，factor 默认 1）；
   * `e`：当前行加上上一次选中的行（`row_add`，factor 默认 1）；
   * `a`：当前行 ÷ 2；**连按**时先撤销上一次的除法（乘以旧因子），再除以 3、4、5…
   * `d`：当前行 × 2；**连按**时先撤销上一次的乘法（除以旧因子），再乘以 3、4、5…
   * `f`：当前行取负（乘以 −1）。
4. **连续 a/d 的语义**（核心细节）：`handle_a_key` / `handle_d_key` 比较
   `last_op_type`（`'a'`/`'d'`）、`last_op_row == current_row`、且 `last_op_factor is not None`；
   三个条件同时成立时先把上一次的缩放反过来，`new_factor = 旧因子 + 1`，
   否则 `new_factor = 2`。任何其他键（或换行）都会调用 `reset_a_d_record()`
   把这三个记录清空，从而中断连按序列。
5. **撤销 / 重做**：每次会改变矩阵的操作前都调用 `save_state()`，把
   `copy.deepcopy(self.matrix)` 压入 `history` 并清空 `redo_stack`；
   `history` 超过 100 项时弹出最旧的一项。`z` = 撤销（把当前矩阵压入
   `redo_stack`，从 `history` 弹回快照）；`x` = 重做（反向操作）。
6. **重置**：每个矩阵左上角各有一个 `↺` 按钮。左侧按钮 `reset_target`
   重新随机生成目标矩阵（循环直到与当前目标矩阵不同）；右侧按钮
   `reset_current` 把当前矩阵恢复为单位矩阵。两者都会清空历史 / 重做栈
   并重置 a/d 记录。
7. **通关判定**：每个改矩阵的操作之后都调用 `check_win()`，
   用 `matrices_equal(self.matrix, self.target_matrix)` 判断；
   相等则弹出 `messagebox.showinfo('胜利', f'恭喜！{n}阶矩阵已复原为目标矩阵。')`
   并返回 `True`（注释说明“由外部处理进度”，即模式 2 自己不推进关卡）。

---

## 2. 窗口布局与控件表

窗口标题（`master.title`）：`复原模式 - {n}阶矩阵恢复目标矩阵`；
`master.configure(bg='white')`；绑定 `<Key>` → `on_key_press`。

### 2.1 主容器

| 控件 | 类型 | 父容器 | 布局 |
|---|---|---|---|
| `master` | `Toplevel`（由外部传入） | — | 白底，标题见上 |
| `left_frame` | `tk.Frame` | `master` | `pack(side='left', padx=20, pady=20, expand=True, fill='both')`，bg `white` |
| `right_frame` | `tk.Frame` | `master` | `pack(side='right', padx=20, pady=20, expand=True, fill='both')`，bg `white` |

### 2.2 左侧（目标矩阵）

| 控件 | 类型 | 文本 | 位置 / 布局 | 回调 |
|---|---|---|---|---|
| `target_frame` | `tk.Frame` | — | 在 `left_frame` 内 `pack()`，bg `white` | — |
| `target_reset_button` | `tk.Button` | `↺` | 在 `target_frame` 内 `pack(anchor='nw')`；font `('Arial', 14)`，bg `white`，fg `black`，bd `1` | `self.reset_target` |
| `target_matrix_display` | `tk.Frame` | — | 在 `left_frame` 内 `pack(pady=10)`，bg `white` | — |

### 2.3 右侧（当前矩阵）

| 控件 | 类型 | 文本 | 位置 / 布局 | 回调 |
|---|---|---|---|---|
| `current_frame` | `tk.Frame` | — | 在 `right_frame` 内 `pack()`，bg `white` | — |
| `current_reset_button` | `tk.Button` | `↺` | 在 `current_frame` 内 `pack(anchor='nw')`；font `('Arial', 14)`，bg `white`，fg `black`，bd `1` | `self.reset_current` |
| `current_matrix_display` | `tk.Frame` | — | 在 `right_frame` 内 `pack(pady=10)`，bg `white` | — |

### 2.4 浮动按钮

| 控件 | 类型 | 文本 | 位置 / 布局 | 回调 |
|---|---|---|---|---|
| `back_button` | `tk.Button` | `返回主界面` | 直接在 `master` 上 `place(relx=0.95, rely=0.95, anchor='se')`（右下）；font `('Arial', 9)`，bg `#cccccc`，fg `black` | `self.back_to_main` |
| `help_button` | `tk.Button` | `?` | 直接在 `master` 上 `place(relx=1.0, x=-30, y=10, anchor='ne')`（右上）；font `('Arial', 14)`，bg `white`，fg `black`，bd `1` | `self.open_help` |

`help_button` 在创建后立即 `lift()`，并在 `adjust_window_size()` 之后**再次** `lift()`，
以确保它不被矩阵控件遮挡（`__init__` 中先 `new_game()` 再建帮助按钮）。

### 2.5 矩阵单元格（`display_matrix`）

对 `i, j in range(n)` 逐个创建 `tk.Label`：

| 属性 | 值 |
|---|---|
| 文本 | 元素为整数（`val.denominator == 1`）时 `f'{val.numerator}'`，否则 `f'{val.numerator}/{val.denominator}'` |
| `width` / `height` | `cell_width = max(3, 8 - self.n // 3)` / `cell_height = 1` |
| `borderwidth` / `relief` | `1` / `'solid'` |
| `font` | `('Arial', font_size)`，其中 `font_size = max(9, 12 - self.n // 5)` |
| `bg` / `fg` | `'white'` / `'black'` |
| 网格 | `grid(row=i, column=j, padx=1, pady=1)` |
| 事件 | 非目标矩阵时 `bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))` |
| 高亮 | 当前行 → `config(bg='lightgreen')`；否则上一行 → `config(bg='lightyellow')` |
| 目标矩阵 | `is_target=True` 时**跳过**绑定与高亮（`continue`） |

`refresh_display()` 先销毁 `current_matrix_display` 与 `target_matrix_display` 的
全部子控件，再用 `display_matrix` 重建：先画目标矩阵（`is_target=True`），
再画当前矩阵并传入 `current_row` / `last_row`。

### 2.6 操作说明窗口（`open_help`）

| 控件 | 值 |
|---|---|
| 窗口 | `Toplevel(self.master)  # help_win` |
| 标题 | `操作说明` |
| 几何 | `450x550` |
| 背景 | `white` |
| `tk.Text` | `bg='white', fg='black', wrap='word', font=('Arial', 10)`；`pack(fill='both', expand=True, padx=10, pady=10)` |
| 内容 | 常量 `instructions`（见第 4 节全文），`text.insert('1.0', instructions)` 后 `text.config(state='disabled')` |

`back_to_main()` 只做 `self.master.destroy()`（关闭本模式窗口，返回主界面）。

---

## 3. 谜题生成与胜利判定

* **生成**：`new_game()` 在 `while True` 循环里调用
  `generate_invertible_matrix(self.n)`，只要
  `self.last_target_matrix is not None and matrices_equal(new_target, self.last_target_matrix)`
  就 `continue` 重新抽（保证与上一局不同）；否则写入 `self.target_matrix`
  并把深拷贝存进 `self.last_target_matrix`，然后 `break`。
* 随后把 `self.matrix` 重置为 `create_identity(self.n)`，清空
  `current_row` / `last_row` / `history` / `redo_stack` 并调用
  `reset_a_d_record()`、`refresh_display()`。
* **reset_target()** 结构相同，但比较对象是当前的 `self.target_matrix`
  （即“确保与当前不同”），并且**不动**玩家矩阵。
* **胜利判定**：`check_win()` 用 `matrices_equal(self.matrix, self.target_matrix)`；
  成立时弹 `showinfo('胜利', '恭喜！{n}阶矩阵已复原为目标矩阵。')` 并 `return True`，
  否则 `return False`。所有修改矩阵的入口（`handle_a/d/f_key`、`move_up/down`、
  `swap_with_last`、`subtract_last`、`add_last`）末尾都会调用它。
  注意：`check_win` 只弹提示、不推进关卡、不销毁窗口。
* **窗口尺寸**：`adjust_window_size()` 以
  `cell_width_px=30, cell_height_px=25, margin_x=200, margin_y=150` 计算
  `win_width = n*30*2 + 200`、`win_height = n*25 + 150`，
  取下限 `max(500, …)` / `max(400, …)`，若超过屏幕宽 / 高则改用
  `屏幕尺寸 - 50`，最后 `master.geometry(f'{win_width}x{win_height}')`。

---

## 4. 用户可见字符串（按出现顺序）

| # | 位置 | 字符串（逐字） |
|---|---|---|
| 1 | `__init__` 标题 | `复原模式 - ` + `{n}` + `阶矩阵恢复目标矩阵`（f-string，三段 `BUILD_STRING`） |
| 2 | 左上 ↺ 按钮 | `↺` |
| 3 | 右上 ↺ 按钮 | `↺` |
| 4 | 右下按钮 | `返回主界面` |
| 5 | 右上帮助按钮 | `?` |
| 6 | 胜利对话框标题 | `胜利` |
| 7 | 胜利对话框正文 | `恭喜！{n}阶矩阵已复原为目标矩阵。`（f-string） |
| 8 | 帮助窗口标题 | `操作说明` |
| 9 | 帮助窗口几何 | `450x550` |
| 10 | 帮助正文 | 见下方全文 |
| 11 | `insert` 位置 | `1.0` |
| 12 | Text 状态 | `disabled` |

单元格文本：`{val.numerator}` 或 `{val.numerator}/{val.denominator}`（`/` 为字面量）。

主程序入口（`__main__`）：`root = tk.Tk()`，`game = LinearAlgebraGame(root, n=2)`，
`root.mainloop()`。

### 帮助正文（`instructions`，逐字，共一段 `\n` 转义字符串）

```
\n【游戏目标】\n通过行变换将右侧的单位矩阵变为左侧的目标矩阵（随机生成的可逆矩阵）。\n\n【界面布局】\n• 左侧：目标矩阵（可独立重置）\n• 右侧：当前矩阵（可独立重置为单位矩阵）\n• 矩阵阶数由外部控制（每通关一次增加一阶）。\n\n【选择行】（当前矩阵）\n• 鼠标单击某行 → 选中（绿色）\n• Ctrl + 数字键（1~当前阶数）→ 选中对应行\n\n【行操作】（需先选中当前行）\n• w / s   : 与上一行/下一行交换\n• r       : 当前行与上一次选中的行交换\n• q       : 当前行减去上一次选中的行\n• e       : 当前行加上上一次选中的行\n• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...\n• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...\n• f       : 当前行取负（乘以 -1）\n\n【撤销/恢复】\n• z       : 撤销上一步\n• x       : 恢复（重做）\n\n【重置功能】\n• 每个矩阵左上角都有 ↺ 按钮，分别重置对应矩阵（目标矩阵重新随机生成，当前矩阵恢复为单位矩阵）。\n\n【提示】\n• 上一次选中的行显示为黄色，当前行绿色。\n• 右上角“?”按钮可随时查看此说明。\n• 右下角“返回主界面”按钮可随时退出。\n        
```

（末尾为 8 个空格，与常量表一致。）

---

## 5. 方法一览

| 方法 | 作用 |
|---|---|
| `__init__(self, master, n=2)` | 建窗、建两栏与两个矩阵区、建 ↺/返回/帮助按钮、初始化全部状态、开局 |
| `adjust_window_size(self)` | 按阶数计算并设置窗口宽高（含屏幕上限保护） |
| `new_game(self)` | 随机生成与上一局不同的目标矩阵，并把玩家矩阵重置为单位矩阵 |
| `reset_target(self)` | 重新随机目标矩阵（与当前不同），只刷新显示 |
| `reset_current(self)` | 当前矩阵恢复为单位矩阵，清空历史 |
| `check_win(self)` | 与目标矩阵比较，相等则弹「胜利」提示并返回 `True` |
| `swap_rows(self, i, j)` | 转发到 `common.swap_rows(self.matrix, i, j)` |
| `row_add(self, target, src, factor=1)` | 转发到 `common.row_add` |
| `row_sub(self, target, src, factor=1)` | 转发到 `common.row_sub` |
| `row_scale(self, row, factor)` | 转发到 `common.row_scale` |
| `row_divide(self, row, divisor)` | 转发到 `common.row_divide` |
| `row_negate(self, row)` | 转发到 `common.row_negate` |
| `reset_a_d_record(self)` | 清空 `last_op_type` / `last_op_factor` / `last_op_row` |
| `handle_a_key(self)` | 「÷ factor」连按语义：先撤销上次除法，factor 递增，再除 |
| `handle_d_key(self)` | 「× factor」连按语义：先撤销上次乘法，factor 递增，再乘 |
| `handle_f_key(self)` | 当前行取负，并清空 a/d 记录 |
| `save_state(self)` | 当前矩阵深拷贝入 `history`，清空 `redo_stack`，>100 时丢最旧 |
| `undo(self)` | 撤销一步（当前入 `redo_stack`，从 `history` 弹回） |
| `redo(self)` | 重做一步（当前入 `history`，从 `redo_stack` 弹回） |
| `on_key_press(self, event)` | 键位分发：Ctrl+数字选行；w/s/r/q/e/a/d/f/z/x |
| `move_up(self)` | 当前行与上一行交换并把 `current_row` 减 1 |
| `move_down(self)` | 当前行与下一行交换并把 `current_row` 加 1 |
| `swap_with_last(self)` | 当前行与上一次选中的行交换，并互换两个记录 |
| `subtract_last(self)` | 当前行 = 当前行 − 上次选中的行 |
| `add_last(self)` | 当前行 = 当前行 + 上次选中的行 |
| `select_row(self, row_idx, from_mouse=True)` | 选行：更新 `last_row`/`current_row` 并清 a/d 记录、刷新 |
| `display_matrix(self, parent, matrix, current_row=None, last_row=None, is_target=False)` | 用 Label 网格绘制一个矩阵，绑定点击、上色 |
| `refresh_display(self)` | 清空并重画目标矩阵与当前矩阵 |
| `back_to_main(self)` | `self.master.destroy()` |
| `open_help(self)` | 弹出 `450x550` 的只读说明窗口 |

---

## 6. 不确定 / 需要说明之处

1. **代码对象计数**：反汇编中共出现 **32** 个 `CODE OBJECT:` 段
   （`<module>` + 类体 + 30 个方法 + 1 个 `<lambda>`）。类体 `consts` 里还引用了
   `__firstlineno__` / `__static_attributes__` / `__classdictcell__` 等由
   Python 3.14 编译器自动生成的类体属性，还原源码中不显式书写，由编译器重建。
2. **`__init__` 的文档字符串**：常量表中逐字保留为
   `'\nmaster: 游戏窗口（Toplevel）\nn: 矩阵阶数（1~15）\n'`；
   原文很可能是一个多行三引号字符串，源码中写成单行三引号字面量（值完全一致）。
3. **行号**：还原文件与原始行表在 10 个代码对象上有少量偏移
   （约 200/4400 条指令，全部集中在 `__init__` 一行拆成多行的控件构造、
   以及 4 个文档字符串所在函数的首语句）。原因是字节码只记录行号，
   不记录空行 / 注释 / 折行的位置；凡是能从行表唯一确定的（30 个方法中的 22 个、
   类体、以及 `on_key_press`/`display_matrix`/`refresh_display` 等）都已**逐指令对齐**。
   所有偏移都只影响“某条指令被记到第几行”，不影响任何指令、常量或控制流。
4. **`from common import ...` 之后没有 `if False` 等问题**：模块级 `import` 顺序
   由字节码唯一确定（tkinter → messagebox/Toplevel → copy → common），
   但注释与空行的具体位置是推断的。
5. **`select_row` 的 `from_mouse` 参数从未被读取**：字节码中它是普通参数，
   函数体只使用 `row_idx` 和 `self`，故保留形参但不使用（与原实现一致）。
6. **`is_invertible`** 在 `common` 中被导入但 `matrix2` 里从未调用
   （导入语句来自字节码，非臆造）。
