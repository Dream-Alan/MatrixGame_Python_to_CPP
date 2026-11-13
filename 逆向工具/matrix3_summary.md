# matrix3.py 行为说明（游戏模式 3：自定义矩阵求逆）

> 本文档描述 `_reconstructed/matrix3.py`（由 `_tools/matrix3_disasm.txt` 逆向还原）。
> 所有字符串、数字、颜色、字体、控件参数均逐字取自原始常量表；
> 还原结果已用 `_tools/m3_verify.py` 与 PYZ 中原始 marshal 代码对象逐指令比对，
> **30 个代码对象的指令序列、行号、常量、名字、变量名全部完全一致**（RESULT: MATCH）。

---

## 0. 模块结构

| 名称 | 行号 | 说明 |
| --- | --- | --- |
| 模块导入 | 10~16 | `tkinter as tk`、`from tkinter import messagebox, Toplevel, simpledialog`、`copy`、`Fraction`、`from common import ...` |
| `class CustomMatrixGame` | 22 | 游戏主类（Toplevel 上的全部界面与逻辑） |
| `start_custom_game(main_window=None)` | 457 | 询问阶数 → 创建游戏窗口 → `mainloop()` |
| `if __name__ == '__main__'` | 472~474 | `start_custom_game()`（**原字节码确实存在此块**，见第 8 节） |

> 上下文说明中“本模块没有 `if __name__` 块”与字节码不符：`<module>` 代码对象在
> 472~474 行确实有 `__name__ == '__main__'` 判断并调用 `start_custom_game()`。

---

## 1. 游戏规则

* **目标**：对左侧矩阵做初等行变换，把它化成单位阵；由于每一步都同时作用在右侧矩阵上，
  当左侧变成单位阵时，右侧就恰好是原始左侧矩阵的**逆矩阵**（这就是线性代数里求逆的标准做法）。
* **初始状态**：先输入阶数 n（1~15）。左侧矩阵 = n 阶单位阵（同时也是“用户自定义矩阵”的默认值），
  右侧矩阵 = n 阶单位阵；操作记录、history、redo_stack 全部清空。
* **自定义**：点“自定义矩阵”可以在弹出窗口里逐格输入左侧矩阵的元素（整数或分数，如 `3/2`），
  保存时若矩阵不可逆会报错并要求重新输入；保存成功后左右矩阵立即按新矩阵重置。
* **操作**：先在**右侧**矩阵上选中一行（鼠标点击该行任意格子，或 Ctrl+数字键），
  再按 w/s/r/q/e/a/d/f 做行变换；每次变换都会 `save_state()` 记录历史，并可能触发胜利判定。
* **撤销/重做**：z 撤销、x 重做；历史最多保留 100 步（超出时丢弃最旧的一步），
  执行任何新操作都会清空重做栈。
* **重置**：右侧的“重置”按钮把左侧恢复到用户自定义矩阵、右侧恢复为单位阵，
  并清空 current_row / last_row / history / redo_stack / 操作记录。

---

## 2. 窗口与控件布局

### 2.1 主游戏窗口（`CustomMatrixGame.__init__`，第 23~90 行）

* 窗口对象：`Toplevel`（由 `start_custom_game` 传入的 `root`），标题 `f'求逆模式 - {n}阶矩阵求逆'`，
  `bg='white'`，并 `bind_all('<Key>', self.on_key_press)`。
* 尺寸由 `adjust_window_size()` 计算：
  `width = max(500, n*30*2 + 200)`、`height = max(400, n*25 + 150)`；
  若超过屏幕则改为 `屏幕宽 - 50` / `屏幕高 - 50`，最后 `geometry(f'{win_width}x{win_height}')`。

| 控件 | 类型 / 父容器 | 文字 | 位置与样式 | 回调 |
| --- | --- | --- | --- | --- |
| `left_frame` | `tk.Frame(master)` | — | `bg='white'`，`pack(side='left', padx=20, pady=20, expand=True, fill='both')` | — |
| `right_frame` | `tk.Frame(master)` | — | `bg='white'`，`pack(side='right', padx=20, pady=20, expand=True, fill='both')` | — |
| `left_display_frame` | `tk.Frame(left_frame)` | — | `bg='white'`，`pack()`（左栏内第一个），承载左侧矩阵标签 | — |
| `customize_button` | `tk.Button(left_frame)` | `自定义矩阵` | `font=('Arial', 10)`，`bg='white'`，`fg='black'`，`pack(pady=5)`（矩阵下方） | `self.customize_matrix` |
| `right_display_frame` | `tk.Frame(right_frame)` | — | `bg='white'`，`pack()`（右栏内第一个），承载右侧矩阵标签 | — |
| `reset_button` | `tk.Button(right_frame)` | `重置` | `font=('Arial', 10)`，`bg='white'`，`fg='black'`，`pack(pady=5)`（矩阵下方） | `self.reset_to_custom` |
| `help_button` | `tk.Button(master)` | `?` | `font=('Arial', 14)`，`bg='white'`，`fg='black'`，`bd=1`，`place(relx=1.0, x=-10, y=10, anchor='ne')`（右上角） | `self.open_help` |
| `back_button` | `tk.Button(master)` | `返回主界面` | `font=('Arial', 9)`，`bg='#cccccc'`，`fg='black'`，`place(relx=0.95, rely=0.95, anchor='se')`（右下角） | `self.back_to_main` |

### 2.2 矩阵单元格（`display_matrix`，第 371~393 行）

| 属性 | 值 |
| --- | --- |
| 控件 | `tk.Label(parent)`，`borderwidth=1`、`relief='solid'`、`bg='white'`、`fg='black'` |
| 文字 | 分母为 1 → `f'{val.numerator}'`；否则 → `f'{val.numerator}/{val.denominator}'` |
| 尺寸自适应 | `cell_width = max(3, 8 - n // 3)`；`cell_height = 1`；`font_size = max(9, 12 - n // 5)`；`font=('Arial', font_size)` |
| 位置 | `grid(row=i, column=j, padx=1, pady=1)`，i/j 从 0 到 n-1 |
| 回调 | 仅当 `is_target` 为假（即右侧矩阵）时绑定 `'<Button-1>'` → `lambda e, row=i: self.select_row(row, from_mouse=True)`；`is_target` 为真（左侧矩阵）时直接 `continue`，不绑定、不染色 |
| 选中高亮 | 当前行 `bg='lightgreen'`；上一次选中的行 `bg='lightyellow'`（仅右侧矩阵会传入 current_row/last_row） |

`refresh_display()`（第 395~403 行）先销毁两个 display frame 的全部子控件（`winfo_children()` → `destroy()`），
再分别调用
`display_matrix(left_display_frame, left_matrix, is_target=True)` 和
`display_matrix(right_display_frame, right_matrix, current_row=..., last_row=..., is_target=False)`。

### 2.3 “自定义矩阵”对话框（`customize_matrix` / 内嵌 `save_matrix`，第 274~317 行）

| 控件 | 类型 / 父容器 | 文字 | 位置与样式 | 回调 |
| --- | --- | --- | --- | --- |
| `win` | `Toplevel(self.master)` | 标题 `自定义矩阵` | `configure(bg='white')` | — |
| `entries[i][j]` | `tk.Entry(win)` | 预填 `str(分子)` 或 `f'{分子}/{分母}'` | `width=8`，`font=('Arial', 12)`，`insert(0, default)`，`grid(row=i, column=j, padx=2, pady=2)` | — |
| 保存按钮 | `tk.Button(win)` | `保存` | `grid(row=self.n, column=0, columnspan=self.n, pady=10)` | 内嵌函数 `save_matrix` |

### 2.4 帮助窗口（`open_help`，第 406~454 行）

| 控件 | 类型 / 父容器 | 内容 | 位置与样式 |
| --- | --- | --- | --- |
| `help_win` | `Toplevel(self.master)` | 标题 `操作说明` | `geometry('500x600')`，`configure(bg='white')`，`transient(self.master)` |
| `text` | `tk.Text(help_win)` | 第 414~452 行的长说明字符串 | `bg='white'`，`fg='black'`，`wrap='word'`，`font=('Arial', 10)`，`pack(fill='both', expand=True, padx=10, pady=10)`，`insert('1.0', instructions)` 后 `config(state='disabled')`（只读） |

---

## 3. 用户如何选择矩阵阶数（`start_custom_game`，第 457~469 行）

1. `root = tk.Tk()`，随后 `root.withdraw()` 把空的主窗口藏起来。
2. `n = simpledialog.askinteger('阶数', '请输入矩阵阶数 (1~15):', minvalue=1, maxvalue=15, parent=root)`
   —— 一个模态输入框，标题“阶数”，范围 1~15，父窗口为刚创建的隐藏 root。
3. 若用户取消（返回 `None`）：`root.destroy()`；若传入了 `main_window` 则 `main_window.deiconify()` 恢复主窗口；
   然后 `return`（什么都不启动）。
4. 否则：`root.deiconify()` → `game = CustomMatrixGame(root, n, main_window)` → `root.mainloop()`。
   （`game` 变量被赋值但未被使用，游戏对象靠 tkinter 回调持有引用。）
5. 游戏内右下角“返回主界面” → `back_to_main()`：`self.master.destroy()`，
   若 `self.main_window` 非空则 `self.main_window.deiconify()`。
6. 因此 `main.py` 只需 `start_custom_game(main_window)`；模块自身直接运行时会以
   `main_window=None` 启动，返回按钮只是把游戏窗口关掉。

---

## 4. 键盘/鼠标操作（`on_key_press`，第 339~368 行）

| 输入 | 判定代码 | 调用 |
| --- | --- | --- |
| Ctrl + 数字键 1~n | `event.state & 4` 为真且 `event.keysym in [str(i) for i in range(1, self.n + 1)]` | `row = int(event.keysym) - 1`；`self.select_row(row, from_mouse=False)`；`return` |
| `w` | `key == 'w'` | `self.move_up(); return` |
| `s` | `key == 's'` | `self.move_down(); return` |
| `r` | `key == 'r'` | `self.swap_with_last(); return` |
| `q` | `key == 'q'` | `self.subtract_last(); return` |
| `e` | `key == 'e'` | `self.add_last(); return` |
| `a` | `key == 'a'` | `self.handle_a_key(); return` |
| `d` | `key == 'd'` | `self.handle_d_key(); return` |
| `f` | `key == 'f'` | `self.handle_f_key(); return` |
| `z` | `key == 'z'` | `self.undo(); return` |
| `x` | `key == 'x'` | `self.redo(); return` |
| 其它任意键 | 以上都不匹配 | `self.reset_a_d_record()`（打断 a/d 连击链） |

* `key = event.keysym.lower()`，所以大小写不敏感（大写 W/S/… 同样有效）。
* `event.state & 4` 是 Ctrl 修饰位；由于 `keysym` 对 Ctrl+数字 仍是 `'1'..'9'`，
  当 n ≥ 10 时列表里的 `'10'..'15'` 永远匹配不到，即 **Ctrl 只能选前 9 行**。
* 没有选中任何行时按 w/s/r/q/e/a/d/f 会被各处理函数的前置判断直接 `return`（无任何效果）。

---

## 5. 核心机制逐步说明

### 5.1 `apply_to_both(func, *args)`（第 125~128 行）

```
func(self.left_matrix, *args)
func(self.right_matrix, *args)
```

* 这是“左右同步”的唯一入口：同一个行变换函数、同一组参数，先后作用在左矩阵和右矩阵上。
* 参数顺序即 `common.py` 的原语签名：
  `swap_rows(mat, i, j)`、`row_add(mat, target, src, factor=1)`（target += factor*src）、
  `row_sub(mat, target, src, factor=1)`（target -= factor*src）、
  `row_scale(mat, row, factor)`、`row_divide(mat, row, divisor)`、`row_negate(mat, row)`。
* 因为 `row_add` / `row_sub` 调用时只传 3 个参数，`factor` 取默认值 1
  （所以 q/e 加减的是“整行 ×1”）。
* 矩阵元素全是 `Fraction`，所以左右矩阵的运算都是精确分数运算。

### 5.2 `save_state()`（第 131~135 行）

1. `self.history.append((copy.deepcopy(self.left_matrix), copy.deepcopy(self.right_matrix)))`
   —— 把**操作前**的左右矩阵深拷贝成一个元组压栈。
2. `self.redo_stack.clear()` —— 产生新分支后旧的“重做”记录全部作废。
3. `if len(self.history) > 100: self.history.pop(0)` —— 历史最多 100 步，超出丢最旧。

所有会改变矩阵的操作（a/d/f/w/s/r/q/e）都在**动作之前**调用 `save_state()`。

### 5.3 `undo()` / `redo()`（第 137~149 行）

`undo`：

1. `if self.history:` 为空则什么也不做（直接返回）。
2. 把**当前**状态深拷贝压入 `redo_stack`。
3. `self.left_matrix, self.right_matrix = copy.deepcopy(self.history.pop())`
   —— 弹出最近一次保存的状态并整体替换（左右矩阵同时回退）。
4. `self.refresh_display()`；`self.reset_a_d_record()`（撤销后 a/d 连击链作废）。

`redo`：与 `undo` 完全镜像（从 `redo_stack` 弹出，压回 `history`），
同样 `refresh_display()` + `reset_a_d_record()`。
注意 `redo` **不会**清空 `history`，而 `save_state` 会清空 `redo_stack`。

### 5.4 `check_win()`（第 114~122 行）

1. `if is_identity(self.left_matrix):` —— 左侧是单位阵就进入胜利分支。
2. `op_text = '\n'.join(self.operations) if self.operations else '无操作'`。
3. `msg = f'左侧矩阵已化为单位阵！\n\n操作步骤：\n{op_text}\n\n右侧矩阵即为原矩阵的逆矩阵：'`。
4. `inv_str = '\n'.join(['  '.join(str(self.right_matrix[i][j]) for j in range(self.n)) for i in range(self.n)])`
   —— 外层是**列表推导式**（3.14 会把它内联掉），内层是生成器表达式；元素之间两个空格、行之间换行。
5. `messagebox.showinfo('胜利', f'{msg}\n{inv_str}')`。
6. `return True`；否则 `return False`（返回值没有被任何调用方使用）。
* 每个行操作之后都会调用 `check_win()`；只要左侧仍是单位阵就会再次弹窗
  （例如把某行乘以 1、或做一次“无变化”的加减后仍是单位阵，会重复弹窗）。
* `select_row`、`refresh_display`、`undo`、`redo`、`reset_to_custom` 都**不**调用 `check_win()`。

### 5.5 `select_row(row_idx, from_mouse=True)`（第 262~271 行）

1. `if row_idx < 0 or row_idx >= self.n: return`（越界忽略）。
2. 若已选中某行且与新行不同：`reset_a_d_record()`；`self.last_row = self.current_row`；
   `self.current_row = row_idx` —— 新行变当前行，旧当前行变成“上一次的行”。
3. `elif self.current_row is None:` 首次选中：`self.current_row = row_idx`（`last_row` 仍为 None）。
4. 最后 `self.refresh_display()`（重新染色：当前行浅绿、上一次行浅黄）。
* `from_mouse` 参数在函数体内**从未被使用**（鼠标点击与 Ctrl+数字都走同一条逻辑）。
* 重复点击/重复 Ctrl 选中同一行时，不会重置 a/d 记录，也不会改变 last_row。

### 5.6 a / d 的“连击”逻辑（`handle_a_key` 第 157~174 行，`handle_d_key` 第 176~193 行）

`a`（除以）：

1. 没有选中行 → 直接返回。
2. `self.save_state()`。
3. `same_row = (self.last_op_row == self.current_row)`。
4. 若 `self.last_op_type == 'a' and same_row and self.last_op_factor is not None`：
   `divisor = self.last_op_factor`；`apply_to_both(row_scale, current_row, divisor)`
   （用乘回去抵消上一次的除法）；`new_factor = divisor + 1`。
   否则 `new_factor = 2`。
5. `apply_to_both(row_divide, current_row, new_factor)`。
6. 记录 `last_op_type = 'a'`、`last_op_factor = new_factor`、`last_op_row = current_row`。
7. `operations.append(f'第 {len(self.operations) + 1} 步：除以 {new_factor} (行 {self.current_row + 1})')`。
8. `refresh_display()`；`check_win()`。

`d`（乘以）完全对称：先用 `row_divide` 抵消上一次的乘法，再 `row_scale(new_factor)`，
文字为 `... 步：乘以 {new_factor} ...`。因此连续按 a 依次是 ÷2、÷3、÷4…，
连续按 d 依次是 ×2、×3、×4…。
任何 `reset_a_d_record()`（f/w/s/r/q/e、选到别的行、undo/redo、未识别的按键）
都会把连击打断，下一次 a/d 重新从 2 开始。

### 5.7 其余行操作

| 方法 | 行号 | 前置条件 | 动作 | 记录文字 |
| --- | --- | --- | --- | --- |
| `handle_f_key` | 195~203 | 已选中行 | `save_state` → `apply_to_both(row_negate, current_row)` → `reset_a_d_record` | `第 {i} 步：取负 (行 {row+1})` |
| `move_up` | 206~215 | 已选中行且 `current_row != 0` | `swap_rows(current_row, current_row-1)`，`current_row -= 1`，`reset_a_d_record` | `第 {i} 步：交换行 {cur+1} 与 {cur+2}` |
| `move_down` | 217~226 | 已选中行且 `current_row != n-1` | `swap_rows(current_row, current_row+1)`，`current_row += 1`，`reset_a_d_record` | `第 {i} 步：交换行 {cur} 与 {cur+1}`（注意这里用的是 `current_row + 1` 之后的新值，第一个行号没有 +1） |
| `swap_with_last` | 228~239 | `current_row` 与 `last_row` 都非空且不相等 | `swap_rows(current_row, last_row)`，交换 current_row/last_row，`reset_a_d_record` | `第 {i} 步：交换当前行 {cur+1} 与上一次行 {last+1}` |
| `subtract_last` | 241~249 | 两者都非空 | `row_sub(current_row, last_row)`，`reset_a_d_record` | `第 {i} 步：行 {cur+1} 减去行 {last+1}` |
| `add_last` | 251~259 | 两者都非空 | `row_add(current_row, last_row)`，`reset_a_d_record` | `第 {i} 步：行 {cur+1} 加上行 {last+1}` |

以上每个方法最后都是 `refresh_display()` + `check_win()`。
（`move_down` 的记录文字与 `move_up` 不对称，这是原始代码的行为，已原样保留。）

### 5.8 `customize_matrix` / `reset_to_custom`

* `customize_matrix`：新建 `Toplevel`，用 `self.left_matrix` 的现有值预填 n×n 个 `Entry`，
  底部一个“保存”按钮触发内嵌 `save_matrix()`。
* `save_matrix()`（第 294~315 行，内部含 `try/except`）：
  逐格 `entries[i][j].get().strip()`；含 `'/'` 时 `num, den = text.split('/')` → `Fraction(int(num), int(den))`，
  否则 `Fraction(int(text))`；组装 `new_mat` 后：
  * `if not is_invertible(new_mat)`: `messagebox.showerror('错误', '矩阵不可逆，请重新输入')` 并 `return`（窗口不关）；
  * 否则 `self.default_left = new_mat` → `self.reset_to_custom()` → `win.destroy()`；
  * 任何异常（如 `int()` 失败、拆分数量不对）：`messagebox.showerror('错误', f'输入无效: {e}')`。
* `reset_to_custom()`（第 319~329 行）：
  `left_matrix = deepcopy(default_left)`；`right_matrix = create_identity(n)`；
  `current_row = last_row = None`；`history.clear()`；`redo_stack.clear()`；
  `reset_a_d_record()`；`operations.clear()`；`refresh_display()`。

---

## 6. 用户可见字符串（按出现顺序）

1. 阶数对话框：标题 `阶数`，提示文字 `请输入矩阵阶数 (1~15):`
2. 游戏窗口标题：`求逆模式 - {n}阶矩阵求逆`（例如 `求逆模式 - 3阶矩阵求逆`）
3. 按钮：`自定义矩阵`、`重置`、`?`、`返回主界面`
4. 自定义矩阵对话框标题：`自定义矩阵`；按钮：`保存`
5. 错误弹窗：标题 `错误`
   * `矩阵不可逆，请重新输入`
   * `输入无效: {异常内容}`
6. 操作步骤文字（只出现在胜利弹窗里，按操作顺序排列，编号为 `len(operations)+1`）：
   * `第 {i} 步：除以 {new_factor} (行 {行号})`  ← a
   * `第 {i} 步：乘以 {new_factor} (行 {行号})`  ← d
   * `第 {i} 步：取负 (行 {行号})`  ← f
   * `第 {i} 步：交换行 {行号} 与 {行号}`  ← w / s
   * `第 {i} 步：交换当前行 {行号} 与上一次行 {行号}`  ← r
   * `第 {i} 步：行 {行号} 减去行 {行号}`  ← q
   * `第 {i} 步：行 {行号} 加上行 {行号}`  ← e
   * 若一步都没做：`无操作`
7. 胜利弹窗：标题 `胜利`，内容为
   `左侧矩阵已化为单位阵！` + 空行 + `操作步骤：` + 各步文字 + 空行 +
   `右侧矩阵即为原矩阵的逆矩阵：` + 换行 + 右侧矩阵（每个元素之间两个空格，每行一个换行）
8. 帮助窗口：标题 `操作说明`，正文（逐字，与原常量一致）：

```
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
```

（注意：该字符串以换行开头、以 8 个空格结尾，即源码中 `instructions = """` 换行开始、
缩进 8 空格后 `"""` 结束；正文行本身顶格书写。）

---

## 7. 实例状态一览

| 属性 | 初值 | 含义 |
| --- | --- | --- |
| `master` / `n` / `main_window` | 传入 | 游戏 Toplevel、阶数、主窗口 |
| `left_matrix` / `right_matrix` | `deepcopy(create_identity(n))` / `create_identity(n)` | 待求逆矩阵 / 累积的逆矩阵 |
| `default_left` | `create_identity(n)` | 用户自定义矩阵（“重置”回到的状态） |
| `current_row` / `last_row` | `None` | 当前选中行 / 上一次选中行（0 基） |
| `history` / `redo_stack` | `[]` | 撤销栈（最多 100 项）/ 重做栈 |
| `last_op_type` / `last_op_factor` / `last_op_row` | `None` | a/d 连击记录 |
| `operations` | `[]` | 操作步骤文字（供胜利弹窗显示） |
| `left_frame`/`right_frame`/`left_display_frame`/`right_display_frame`/`customize_button`/`reset_button`/`help_button`/`back_button` | 见第 2 节 | 控件引用 |
| `__static_attributes__` | 编译器自动生成 | 22 个属性的名字列表 |

---

## 8. 未能完全确定 / 需要说明的点

1. **`if __name__ == '__main__'` 块确实存在**（472~474 行）。任务说明中“本模块没有 `if __name__` 块”
   与原始字节码不符；还原时按字节码保留了该块（其效果就是直接运行本文件会启动游戏并进入 `mainloop`）。
2. `on_key_press` 中 w/s/r/q/e/a/d/f/z/x 各分支的写法：本还原使用连续的独立 `if ...: <动作>; return`，
   若原文写作 `elif` 链，字节码完全相同（无法从字节码区分），已在源码中以 `# ?AMBIGUOUS` 标出。
3. 源文件中**空行/注释的具体内容**无法从字节码恢复：
   第 1~9 行的文件头注释、类内各处的空行与注释文字都是本次还原自行补写的
   （但所有空行数量都经过校验，保证每一条指令的原始行号一致）。
4. `def` 语句是否折行、`import` 是否加括号折行等纯排版信息不可判定；
   已保证每个语句块的起止行号与原字节码一致。
5. `select_row` 的 `from_mouse` 形参在函数体内未被使用（原始代码即如此，非还原遗漏）。
6. `check_win` 的返回值没有任何调用方使用（原始代码即如此）。
