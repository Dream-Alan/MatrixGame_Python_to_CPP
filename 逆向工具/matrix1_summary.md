# matrix1.py — 游戏模式 1「化简模式」行为总结 / Behavioural summary

Reconstructed from `_tools/matrix1_disasm.txt` (PyInstaller-packaged CPython 3.14 code
object) into `_reconstructed/matrix1.py` (363 lines, line numbers kept in sync with the
original).

Verification performed (`_tools/verify_matrix1.py`):
the reconstruction was compiled and compared code-object-by-code-object against the
disassembly (28 code objects incl. one lambda). **Exact match** on

* all non-small-int constants (every string / float / tuple / None / bool, incl. the
  3-line `__init__` docstring and the ~1.5 KB help text),
* `co_names`, `co_varnames`, argument names/defaults, `co_cellvars`/`co_freevars`,
* the exact set of source line numbers carrying instructions, per code object
  (total file length 363 lines = original last line).

Only differences are 3.14-vs-3.12 compiler artifacts (`__firstlineno__`,
`__static_attributes__`, `__classdictcell__` in the class body; no `None` docstring
slot for the lambda). A behavioural smoke test (`_tools/smoke_matrix1.py`, tkinter
stubbed) confirms the rules below.

---

## 1. Game rules implemented

* **Goal** — a random `n×n` invertible integer matrix (entries `Fraction(randint(-3,3))`,
  regenerated until non-singular by `common.generate_invertible_matrix`) is displayed;
  the player must turn it into the identity matrix using elementary row operations only.
  All arithmetic is exact (`fractions.Fraction`), so the display shows `p/q` fractions.
* **Row selection** — exactly one *current row* is green (`lightgreen`); the previously
  selected row is yellow (`lightyellow`). Click any cell in a row, or press `Ctrl`+digit
  `1…n` (`event.state & 4` and `keysym in [str(i) for i in range(1, n+1)]`).
  `select_row(idx)`: out-of-range → ignore; if a *different* row was current, the old row
  becomes `last_row` and the new one becomes `current_row`; if nothing was selected yet,
  the clicked row simply becomes current (keeps `last_row`).
* **Row operations on the current row** — `w`/`s` swap with the row above/below
  (and move the marker); `r` swaps the current row with `last_row` (markers are swapped
  too); `q` does `current -= last`; `e` does `current += last`; `f` negates the current
  row (`× -1`) and clears the a/d auto-repeat record.
* **`a` / `d` auto-repeat rule** — `d` multiplies the current row by an escalating
  integer factor, `a` divides it. The *first* press uses factor 2. If the same key is
  pressed again **for the same row** (and `last_op_type` matches, `last_op_factor is not
  None`), the previous operation is first undone (`row_divide` then `row_scale` for `d`,
  `row_scale` then `row_divide` for `a`) and the factor becomes `factor + 1`, i.e.
  `×2, ×3, ×4, …` / `÷2, ÷3, ÷4, …`. Any other key resets the record to `None`
  (`reset_a_d_record` at the end of `on_key_press`), as does `f` and undo/redo.
* **Undo / redo** — `z` / `x`. `save_state()` deep-copies the matrix onto `history` and
  clears `redo_stack`; history is capped at 100 entries (oldest popped). `undo` pushes the
  current matrix onto `redo_stack` and pops `history`; `redo` is the mirror image. Both
  clear the a/d record. There is **no redo-limit and no two-way merge**: a new operation
  after an undo throws the redo stack away.
* **Malformed input** — every operation is a no-op (early `return`) when no row is
  selected; `move_up` also refuses when `current_row == 0`, `move_down` when
  `current_row == n - 1`.

## 2. Window layout

The window is a `Toplevel` created **by `main.py`** and passed in as `master`
(`main.GameLauncher.start_mode1` does `Toplevel(self.master)`, sets the same title and
`geometry('400x400')`, `bg='white'`, `protocol('WM_DELETE_WINDOW', …)`, then calls
`matrix1.LinearAlgebraGame(mode1_win, n=n)`). `__init__` then re-sets title/bg and calls
`adjust_window_size()`, which overrides the geometry.

| Widget | Line | Parent | Text / options | Placement | Callback |
|---|---|---|---|---|---|
| `master` (Toplevel) | 30–32 | — | `title(f'化简模式 - {n}阶矩阵化为单位矩阵')`, `configure(bg='white')`, `bind_all('<Key>', self.on_key_press)` | (external) | `on_key_press` |
| `self.reset_button` | 35–37 | `master` | `tk.Button(text='↺', font=('Arial', 14), command=self.reset_level, bg='white', fg='black', bd=1)` | `place(relx=0, x=10, y=10, anchor='nw')` | `reset_level` → `new_game` |
| `self.help_button` | 40–42 | `master` | `tk.Button(text='?', font=('Arial', 14), command=self.open_help, bg='white', fg='black', bd=1)` | `place(relx=1.0, x=-10, y=10, anchor='ne')` | `open_help` |
| `self.matrix_frame` | 57–58 | `master` | `tk.Frame(bg='white')` — container for the cells | `pack(pady=30, padx=20, expand=True)` | — |
| `self.back_button` | 61–63 | `master` | `tk.Button(text='返回主界面', font=('Arial', 9), command=self.back_to_main, bg='#cccccc', fg='black')` | `place(relx=0.95, rely=0.95, anchor='se')` | `back_to_main` → `master.destroy()` |
| cell `label` (n² of them) | 303–307 | `self.matrix_frame` | `tk.Label(text=<cell text>, width=cell_width, height=cell_height, borderwidth=1, relief='solid', font=('Arial', 12), bg='white', fg='black')` | `grid(row=i, column=j, padx=1, pady=1)` | `bind('<Button-1>', lambda e, row=i: self.select_row(row, from_mouse=True))` |
| help window `help_win` | 319–323 | `Toplevel(self.master)` | `title('操作说明')`, `geometry('400x500')`, `configure(bg='white')`, `transient(self.master)` | — | — |
| help `text` | 324–325 | `help_win` | `tk.Text(bg='white', fg='black', wrap='word', font=('Arial', 10))` | `pack(fill='both', expand=True, padx=10, pady=10)` | filled with `insert('1.0', instructions)`, then `config(state='disabled')` |

Computed sizes (`adjust_window_size`):
`win_width = max(400, n*70 + 50)`, `win_height = max(400, n*40 + 50 + 80)` →
`n=2,3,4,5 → 400x400`, `n=15 → 1100x730`.

Cell metrics (`refresh_display`): `cell_width = max(6, 8 - n // 5)`, `cell_height = 2`,
font fixed at `('Arial', 12)`. Every cell of the current row is recoloured
(`config(bg='lightgreen')`), else every cell of `last_row` gets
`config(bg='lightyellow')`; the whole frame's children are destroyed and recreated on
every refresh.

Cell text: `f'{val.numerator}'` when `val.denominator == 1`, otherwise
`f'{val.numerator}/{val.denominator}'` (e.g. `-3/4`, `5/2`).

## 3. Level progression

* `matrix1.py` itself keeps **no level counter**. Its `check_win` docstring says
  “由外部处理进度”, and `reset_level` (the `↺` button) only calls `new_game()`, i.e. it
  regenerates a matrix of the *same* order and clears history/selection.
* Progression lives in `main.py::GameLauncher.start_mode1` (confirmed in
  `_tools/main_disasm.txt`): `current_pass = self.progress['mode1']`;
  `n = 2 + (current_pass - 1) // 2` capped at `15`; if `current_pass > 30` it shows
  `恭喜` / `已完成所有化简关卡！` and returns. So pass 1–2 → n=2, 3–4 → n=3, … up to
  n=15. `main.py` also replaces `game.check_win` with its own `custom_check_win` (which
  calls the original and advances the progress) and adds another `返回主界面` button
  (`text/font/command` only, same `place(relx=0.95, rely=0.95, anchor='se')`).
* The help text documents this: “每通关一次，矩阵阶数+1（由外部控制，本窗口仅显示当前关卡）”.

## 4. Win detection

`check_win()` → `if is_identity(self.matrix):` show
`messagebox.showinfo('胜利', f'恭喜！{self.n}阶矩阵已化为单位矩阵。')` and `return True`,
otherwise `return False`. It is called at the end of every mutating action
(`handle_a_key`, `handle_d_key`, `handle_f_key`, `move_up`, `move_down`,
`swap_with_last`, `subtract_last`, `add_last`) — but **not** after `undo`/`redo` or after
`row_add`/`row_sub`/etc. called directly. It does not lock the board; the player can keep
operating (and the message box can appear again).

## 5. Hints

The in-game “hints” are: (a) the colour coding — current row green, previous row yellow;
(b) the `?` button (top-right) opening the read-only help window; (c) the `↺` button
(top-left) regenerating the same-order puzzle. The help window’s “提示” section repeats
the same three points. No other hint mechanism exists in this module.

## 6. Every user-visible string, in source order

| Line | Where | String (verbatim) |
|---|---|---|
| 30 | window title | `化简模式 - {n}阶矩阵化为单位矩阵` |
| 35 | reset button | `↺` |
| 40 | help button | `?` |
| 61 | back button | `返回主界面` |
| 98 | messagebox title / body | `胜利` / `恭喜！{self.n}阶矩阵已化为单位矩阵。` |
| 320 | help window title | `操作说明` |
| 321 | help window geometry | `400x500` |
| 326–355 | help body | see below |

Help body (exactly as stored; `instructions` starts with a newline and ends with
`\n` + 8 spaces from the closing `'''` indentation):

```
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
```

Strings that belong to `main.py` (shown while mode 1 is active, not defined in this
module): window title set again by `start_mode1`, and the all-levels-complete dialog
`恭喜` / `已完成所有化简关卡！`.

## 7. Key map implemented by `on_key_press`

| Input | Action |
|---|---|
| `Ctrl` + `1`…`n` (`state & 4`) | `select_row(int(keysym) - 1, from_mouse=False)` |
| `w` | `move_up()` — swap with previous row |
| `s` | `move_down()` — swap with next row |
| `r` | `swap_with_last()` |
| `q` | `subtract_last()` — current row −= last selected row |
| `e` | `add_last()` — current row += last selected row |
| `a` | `handle_a_key()` — ÷2, ÷3, ÷4 … |
| `d` | `handle_d_key()` — ×2, ×3, ×4 … |
| `f` | `handle_f_key()` — negate current row |
| `z` | `undo()` |
| `x` | `redo()` |
| anything else | `reset_a_d_record()` |

Keysym is lower-cased (`event.keysym.lower()`), and the whole window binds `<Key>` via
`bind_all`, so the bindings fire regardless of widget focus (including inside the help
window, since `bind_all` is on the master Toplevel and the help window is transient).

## 8. Reconstructed methods (28 incl. `__init__`)

| Method | Signature | One-line behaviour |
|---|---|---|
| `__init__` | `(self, master, n=2)` | store window/order, set title+bg, bind keys, build ↺ / ? / back buttons + matrix frame, init state, start a game, size the window |
| `adjust_window_size` | `(self)` | `geometry(f'{max(400, n*70+50)}x{max(400, n*40+130)}')` |
| `reset_level` | `(self)` | ↺ button: `new_game()` (same order, new random matrix) |
| `new_game` | `(self)` | new invertible matrix; clear selection, history, redo stack, a/d record; refresh |
| `check_win` | `(self)` | `is_identity` → `showinfo('胜利', …)` + `True`, else `False` |
| `swap_rows` | `(self, i, j)` | delegate to `common.swap_rows(self.matrix, i, j)` |
| `row_add` | `(self, target, src, factor=1)` | delegate to `common.row_add` |
| `row_sub` | `(self, target, src, factor=1)` | delegate to `common.row_sub` |
| `row_scale` | `(self, row, factor)` | delegate to `common.row_scale` |
| `row_divide` | `(self, row, divisor)` | delegate to `common.row_divide` |
| `row_negate` | `(self, row)` | delegate to `common.row_negate` |
| `reset_a_d_record` | `(self)` | clear `last_op_type` / `last_op_factor` / `last_op_row` |
| `handle_a_key` | `(self)` | `a`: undo previous ÷factor then ÷(factor+1) on current row |
| `handle_d_key` | `(self)` | `d`: undo previous ×factor then ×(factor+1) on current row |
| `handle_f_key` | `(self)` | `f`: negate current row, clear a/d record |
| `save_state` | `(self)` | push deepcopy to `history`, clear `redo_stack`, cap history at 100 |
| `undo` | `(self)` | `z`: current → `redo_stack`, pop `history` → matrix, refresh, clear a/d record |
| `redo` | `(self)` | `x`: current → `history`, pop `redo_stack` → matrix, refresh, clear a/d record |
| `on_key_press` | `(self, event)` | global hotkey dispatcher (Ctrl+digit, then the key map; else clear a/d record) |
| `move_up` | `(self)` | `w`: swap current row with the one above, `current_row -= 1` |
| `move_down` | `(self)` | `s`: swap with the row below, `current_row += 1` |
| `swap_with_last` | `(self)` | `r`: swap current/`last_row` rows and swap the two markers |
| `subtract_last` | `(self)` | `q`: `row_sub(current_row, last_row)` |
| `add_last` | `(self)` | `e`: `row_add(current_row, last_row)` |
| `select_row` | `(self, row_idx, from_mouse=True)` | bounds-check, move old current → `last_row`, set new current, refresh |
| `refresh_display` | `(self)` | destroy + rebuild all cell labels, colour current (green) / last (yellow) row |
| `back_to_main` | `(self)` | `self.master.destroy()` |
| `open_help` | `(self)` | 400x500 read-only help `Toplevel` with the instructions text |

Module tail (lines 360–363):

```python
if __name__ == '__main__':
    root = tk.Tk()
    game = LinearAlgebraGame(root, n=2)
    root.mainloop()
```

`import tkinter as tk`, `from tkinter import messagebox, Toplevel`, `import copy`,
`from fractions import Fraction` (line 13) and the 8-name
`from common import …` (line 16) are reproduced exactly; `Fraction` is imported but not
used inside this module (it is not used by the disassembled code either).

## 9. Uncertainties / deliberate reconstruction choices

* `# ?AMBIGUOUS` (line 201 of the reconstruction): in the key-dispatch chain, CPython
  attributes `self.move_up()` **and** the `return` to the *same* source line
  (204, 206, … 222), while the next `if` starts the next line. The only source shape
  that produces this is two statements on one physical line
  (`self.move_up(); return`), which is how it is reconstructed. A `return` on its own
  line would have shifted every following `if` by one line, contradicting the dump
  (compare `handle_a_key`, where `if` is line 128 and the bare `return` is line 129).
* The chain may equally have been written with `elif` instead of `if`: because every
  branch ends in `return`, both compile to identical bytecode, so it cannot be decided
  from the disassembly. `if` was chosen.
* `select_row`'s `from_mouse` parameter is never read in the body (no instruction
  references `co_varnames[2]`); the callers pass `True`/`False` but it has no effect.
  Reconstructed as an unused parameter.
* Line 195 (blank in the reconstruction) is a filler line in the original — it holds no
  instructions, so it may have been a blank line or a comment.
* The `__init__` docstring must be `'\nmaster: 游戏窗口（Toplevel）\nn: 矩阵阶数（1~15）\n'`
  (no leading indentation), so the triple-quoted literal's content lines sit at column 0
  in the reconstruction; the value is byte-identical to the original constant.
* The help text must occupy source lines 326–355 (28 content lines plus the opening and
  the indented closing `'''`), which is exactly what the dump implies from
  `instructions = '''` at line 326 to `text.insert` at line 356.
* The class-body `__static_attributes__` tuple seen in the dump is a 3.14 compiler
  artifact, not source — it is the alphabetically sorted list of attributes assigned in
  methods (`back_button, current_row, …`), and no source line is needed for it.
