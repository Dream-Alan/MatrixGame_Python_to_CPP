# `main.py` — reconstructed `GameLauncher` (PyInstaller-frozen Python 3.14 tkinter app)

Source of truth: `_tools/main_disasm.txt` (custom dumper, `_tools/dump_code.py`, CPython 3.14 `dis`).
Reconstructed file: `_reconstructed/main.py` — **272 lines**, original line numbers preserved 1:1.

## Verification status (high confidence)

The reconstruction was **compiled with the local CPython 3.14.7** and dumped with the *same*
`_tools/dump_code.py`, then diffed against `_tools/main_disasm.txt`:

```
EXACT MATCH: dump of reconstruction is identical to the original dump
```

(code-object memory addresses normalised). So every constant, every name, every cell/free variable,
every instruction, every jump target, every source-line attribution and the stack sizes all match the
original byte-for-byte. Only cosmetic choices that leave no trace in bytecode remain uncertain
(see “Unrecoverable / ambiguous details”).

---

## 1. Module level (lines 1–22, 269–272)

```python
import tkinter as tk
from tkinter import messagebox, Toplevel
import os
import json
import sys

import matrix1
import matrix2
import matrix3
```

* `class GameLauncher:` — defined at line 22, no class docstring, no base classes.
  The compiler-recorded static attributes are exactly:
  `('btn_mode1', 'btn_mode2', 'btn_mode3', 'btn_reset', 'master', 'mode1_frame', 'mode2_frame', 'mode3_frame', 'modes_frame', 'progress', 'reset_mode1_btn', 'reset_mode2_btn')`.
* Entry point (lines 269–272):

```python
if __name__ == '__main__':
    root = tk.Tk()
    app = GameLauncher(root)
    root.mainloop()
```

`app` is assigned but never used again (no `root.withdraw()`, no `protocol` on the root window).

## 2. The launcher window (`GameLauncher.__init__`, lines 23–86)

Fixed-size, white, mode-selection window. Constructor signature `(self, master)`; it stores
`self.master = master` first.

| # | Line(s) | Widget / call | Options | Layout |
|---|---------|---------------|---------|--------|
| 1 | 25 | `master.title` | `'线性代数小游戏 - 模式选择'` | window title |
| 2 | 26 | `master.geometry` | `'400x280'` | fixed 400×280 |
| 3 | 27 | `master.configure` | `bg='white'` | |
| 4 | 28 | `master.resizable` | `(False, False)` | user cannot resize |
| 5 | 31 | `self.progress = self.load_progress()` | | progress dict loaded before any widget |
| 6 | 34–35 | `tk.Label(master, text='选择游戏模式', font=('Arial', 16, 'bold'), bg='white')` | `.pack(pady=10)` | heading label |
| 7 | 38–39 | `self.modes_frame = tk.Frame(master, bg='white')` | `.pack(pady=5)` | container for the 3 mode rows |
| 8 | 42–43 | `self.mode1_frame = tk.Frame(self.modes_frame, bg='white')` | `.pack(pady=4)` | row 1 |
| 9 | 44–47 | `self.reset_mode1_btn = tk.Button(self.mode1_frame, text='↺', font=('Arial', 10), width=3, command=self.reset_mode1_progress, bg='#ffcccc', fg='black', relief='raised')` | `.pack(side='left', padx=(0, 8))` | small reset button, left of row 1 |
| 10 | 48–52 | `btn1_text = f'化简模式 (1-30关) 当前进度: {self.progress["mode1"]}/30'`; `self.btn_mode1 = tk.Button(self.mode1_frame, text=btn1_text, font=('Arial', 10), width=28, command=self.start_mode1, bg='#a8e6cf', fg='black', relief='raised')` | `.pack(side='left')` | main mode-1 button |
| 11 | 55–56 | `self.mode2_frame = tk.Frame(self.modes_frame, bg='white')` | `.pack(pady=4)` | row 2 |
| 12 | 57–60 | `self.reset_mode2_btn = tk.Button(self.mode2_frame, text='↺', font=('Arial', 10), width=3, command=self.reset_mode2_progress, bg='#ffcccc', fg='black', relief='raised')` | `.pack(side='left', padx=(0, 8))` | small reset button, left of row 2 |
| 13 | 61–66 | `display_pass = self.progress['mode2'] - 30`; `btn2_text = f'复原模式 (31-60关) 当前进度: {display_pass}/30'`; `self.btn_mode2 = tk.Button(self.mode2_frame, text=btn2_text, font=('Arial', 10), width=28, command=self.start_mode2, bg='#ffd3b5', fg='black', relief='raised')` | `.pack(side='left')` | main mode-2 button |
| 14 | 69–70 | `self.mode3_frame = tk.Frame(self.modes_frame, bg='white')` | `.pack(pady=4)` | row 3 |
| 15 | 71–74 | `self.btn_mode3 = tk.Button(self.mode3_frame, text='求逆模式 (自定义矩阵)', font=('Arial', 10), width=28, command=self.start_mode3, bg='#b5d8ff', fg='black', relief='raised')` | `.pack()` | mode-3 button (no reset button) |
| 16 | 77–80 | `self.btn_reset = tk.Button(master, text='重置所有进度', font=('Arial', 9), width=15, command=self.reset_progress, bg='#ffcccc', fg='black', relief='raised')` | `.pack(pady=10)` | global reset, child of the window (not of `modes_frame`) |
| 17 | 83–86 | `tk.Label(master, text='化简：将随机矩阵化为单位矩阵\n复原：将单位矩阵变为目标矩阵\n求逆：通过行变换求逆矩阵', font=('Arial', 8), bg='white', fg='gray')` | `.pack(pady=5)` | 3-line grey hint at the bottom |

Resulting vertical layout (top → bottom): heading → `modes_frame` holding [row1: ↺ + mode1 button] /
[row2: ↺ + mode2 button] / [row3: mode3 button] → global reset button → grey hint label.
`width=3` / `width=28` / `width=15` are tkinter character widths; no explicit heights are used anywhere.

## 3. Progress (“menu”) system

`self.progress` is a plain `dict` with exactly two keys, holding **absolute level numbers**:

```python
{'mode1': 1, 'mode2': 31}   # the defaults (load_progress, line 111)
```

* `mode1` ∈ 1…30 → simplification mode levels 1–30.
* `mode2` ∈ 31…60 → restoration mode levels 31–60 (stored absolute; the UI shows `mode2 - 30`).

| Method | Lines | Behaviour |
|--------|-------|-----------|
| `get_save_path` | 88–107 | returns the JSON path and, as a side effect, proves writability (see §4) |
| `load_progress` | 109–121 | `default = {'mode1': 1, 'mode2': 31}`; if the file exists, reads it and returns `{k: int(v) for k, v in data.items()}` when the payload is a dict, otherwise (missing/empty/corrupt/non-dict) returns `default` |
| `save_progress` | 123–130 | `json.dump(self.progress, f)`; on failure shows the error box `'错误' / '无法保存进度，请检查文件夹权限'` |
| `update_mode1_progress(new_total)` | 132–139 | clamps to `[1, 30]`, saves, re-labels `btn_mode1` |
| `update_mode2_progress(new_total)` | 141–149 | clamps to `[31, 60]`, saves, re-labels `btn_mode2` using `display_pass = self.progress['mode2'] - 30` |
| `reset_mode1_progress` | 151–157 | confirm dialog → `progress['mode1'] = 1`, save, re-label, info dialog |
| `reset_mode2_progress` | 159–165 | confirm dialog → `progress['mode2'] = 31`, save, re-label, info dialog |
| `reset_progress` | 167–174 | confirm dialog → `self.progress = {'mode1': 1, 'mode2': 31}`, save, re-label both buttons, info dialog |

Clamping form (both `update_*` methods are identical apart from the bounds):

```python
if 1 <= new_total <= 30:
    self.progress['mode1'] = new_total
else:
    self.progress['mode1'] = 1 if new_total < 1 else 30
```

Button text is refreshed with `.config(text=…)` on `self.btn_mode1` / `self.btn_mode2`; the two small
`↺` buttons re-use the same layout row with `padx=(0, 8)`.

Reset buttons always write the **literal** text (`'化简模式 (1-30关) 当前进度: 1/30'`,
`'复原模式 (31-60关) 当前进度: 1/30'`) rather than recomputing it — which is correct because the
reset values are exactly 1 and 31 (display 31−30 = 1).

## 4. Save file: path and format

**Algorithm (`get_save_path`, lines 88–107)** — re-executed on every load and every save:

```python
if getattr(sys, 'frozen', False):
    base_dir = os.path.dirname(sys.executable)          # PyInstaller build: folder of the .exe
else:
    base_dir = os.path.dirname(os.path.abspath(__file__))  # source run: folder of main.py
save_path = os.path.join(base_dir, 'game_progress.json')
try:
    with open(save_path, 'a'):
        pass
    return save_path
except:                       # bare except, no exception class in co_names
    appdata = os.getenv('APPDATA')
    if appdata:
        app_dir = os.path.join(appdata, 'LinearAlgebraGame')
        if not os.path.exists(app_dir):
            os.makedirs(app_dir)
        return os.path.join(app_dir, 'game_progress.json')
    return save_path           # (inside the except block)
```

Facts:

* Primary path: `<dir of the .exe> (frozen) or <dir of main.py>\game_progress.json`.
* The `open(path, 'a')` **creates an empty file** if it does not exist yet — that is the writability
  probe. `load_progress` is called during `__init__`, so the file appears on first launch even before
  anything is saved.
* Fallback only when that probe raises: `%APPDATA%\LinearAlgebraGame\game_progress.json`
  (directory created with `os.makedirs` if missing). If `APPDATA` is not set, the (unwritable)
  primary path is returned.
* Because the fallback lives in the `except` block, a run can switch location between launches
  (e.g. after the .exe is moved into a read-only folder).

**Format**:

* Written by `json.dump(self.progress, f)` (no `indent`, default separators, `ensure_ascii=True`)
  into a file opened `open(path, 'w', encoding='utf-8')` → a single line, e.g. `{"mode1": 1, "mode2": 31}`.
* Read by `open(path, 'r', encoding='utf-8')` + `json.load` (line 115–116).
* Keys are only ever `mode1` and `mode2`; values are integers after `int(v)` coercion.
* Load semantics are **replace, not merge**: if the file holds *any* dict, exactly that dict is
  returned (so a file missing `mode1`/`mode2` would later raise `KeyError` in `__init__`). Any
  exception during open/parse/`int()` conversion (including the empty file just created by the
  probe) is swallowed by the bare `except` and the defaults `{'mode1': 1, 'mode2': 31}` are returned.

## 5. Level / unlock logic

There is **no locking or unlocking of levels**: all three mode buttons are always enabled and always
clickable. “Progress” is only a counter of how many levels have been cleared, and it selects the
matrix order that the next game starts with.

* `start_mode1(current_pass=None)`: `None` → `current_pass = self.progress['mode1']`.
* `start_mode2(current_pass=None)`: `None` → `current_pass = self.progress['mode2']`.
* Completion checks (lines 181 / 223, strict `>`):
  * mode 1: `current_pass > 30` → `self.master.deiconify()`, `messagebox.showinfo('恭喜', '已完成所有化简关卡！')`, `return`.
  * mode 2: `current_pass > 60` → `self.master.deiconify()`, `messagebox.showinfo('恭喜', '已完成所有复原关卡！')`, `return`.
* Matrix order derived from the counter, then clamped to 15 (8 steps of `+1` per 2 levels):

| Mode | Formula (lines 187 / 228) | Cap (188–189 / 229–230) |
|------|---------------------------|-------------------------|
| 1 | `n = 2 + (current_pass - 1) // 2` | `if n > 15: n = 15` |
| 2 | `n = 2 + (current_pass - 31) // 2` | `if n > 15: n = 15` |

  → mode 1: passes 1–2 ⇒ n=2, 3–4 ⇒ n=3, … 25–26 ⇒ n=14, **27–30 ⇒ n=15**.
  → mode 2: passes 31–32 ⇒ n=2, 33–34 ⇒ n=3, … 55–56 ⇒ n=14, **57–60 ⇒ n=15**.
  (`n` would reach 16 at passes 29/30 and 59/60 and is clamped back to 15.)
* Winning a level (monkey-patched `check_win`, lines 202–210 / 242–249):

```python
def custom_check_win():
    result = original_check_win()
    if result:
        new_total = current_pass + 1
        self.update_mode1_progress(new_total)   # update_mode2_progress for mode 2
        mode1_win.destroy()
        self.master.after(10, lambda: self.start_mode1(current_pass=new_total))
    return result
```

  So: progress counter +1 → clamp/save/re-label → destroy the game window → 10 ms later re-enter
  `start_mode*` with the incremented counter, which withdraws the master again and opens a fresh
  `Toplevel` for the next matrix order (or shows the “恭喜” box when the counter passed 30/60).
  The original `check_win`'s return value is returned to the game module unchanged (there is no
  `else`, the `return result` is the last statement).
  The master window is *not* re-shown on this path; it stays `withdraw`n until the user closes the
  game window / clicks `返回主界面`, or all levels are finished.

## 6. How each game mode is launched

### Mode 1 — simplification (化简), `start_mode1`, lines 176–216

1. Resolve `current_pass` (default = `progress['mode1']`), abort with the completion dialog if > 30.
2. Compute `n` (capped at 15), `self.master.withdraw()` (line 190).
3. `mode1_win = Toplevel(self.master)` (imported from `tkinter`), then:
   * `mode1_win.title(f'化简模式 - {n}阶矩阵化为单位矩阵')` (line 192)
   * `mode1_win.geometry('400x400')` (line 194)
   * `mode1_win.configure(bg='white')` (line 195)
   * `mode1_win.protocol('WM_DELETE_WINDOW', lambda: self.on_game_close(mode1_win))` (line 196)
4. `game = matrix1.LinearAlgebraGame(mode1_win, n=n)` (line 198) — the game class lives in module `matrix1`.
5. `original_check_win = game.check_win`, then the closure `custom_check_win` is installed with
   `game.check_win = custom_check_win` (lines 200–212).
6. `back_btn = tk.Button(mode1_win, text='返回主界面', font=('Arial', 9), command=lambda: self.on_game_close(mode1_win))`,
   placed at `place(relx=0.95, rely=0.95, anchor='se')` — bottom-right corner (lines 214–216).

### Mode 2 — restoration (复原), `start_mode2`, lines 218–255

Structurally identical to mode 1 with these differences:

* Counter key `'mode2'`, completion threshold 60, order formula `2 + (current_pass - 31) // 2`.
* `mode2_win.title(f'复原模式 - {n}阶矩阵恢复目标矩阵')` (line 233).
* `mode2_win.geometry('500x400')` — **wider** than mode 1 (500×400 vs 400×400).
* `matrix2.LinearAlgebraGame(mode2_win, n=n)` (line 238).
* `update_mode2_progress` on a win (line 246); otherwise the same destroy/`after(10, …)` re-entry.

### Mode 3 — inversion (求逆), `start_mode3`, lines 257–261

```python
def start_mode3(self):
    """启动求逆模式，无需关卡进度"""
    self.master.withdraw()
    matrix3.start_custom_game(main_window=self.master)
```

* The launcher itself owns no window here: no `Toplevel`, no `geometry`, no
  `WM_DELETE_WINDOW` handler, no `check_win` patch, no back button and **no progress bookkeeping** —
  the keyword `main_window=self.master` is passed to `matrix3.start_custom_game`, which is
  responsible for whatever window appears next. (Consequently `on_game_close` is only wired up by
  modes 1 and 2.)

### Closing a game window, `on_game_close(self, game_win)`, lines 263–266

```python
game_win.destroy()
self.master.deiconify()
```

Used for both `WM_DELETE_WINDOW` and the `返回主界面` button of modes 1 and 2.

## 7. Every user-visible string (verbatim)

### Launcher window

| Line | Where | Text |
|------|-------|------|
| 25 | window title | `线性代数小游戏 - 模式选择` |
| 34 | heading label | `选择游戏模式` |
| 44 | reset-mode-1 button | `↺` (U+21BA ANTICLOCKWISE OPEN CIRCLE ARROW) |
| 48 | mode-1 button (built) | `化简模式 (1-30关) 当前进度: {self.progress["mode1"]}/30` |
| 57 | reset-mode-2 button | `↺` |
| 62 | mode-2 button (built) | `复原模式 (31-60关) 当前进度: {display_pass}/30` |
| 71 | mode-3 button | `求逆模式 (自定义矩阵)` |
| 77 | global reset button | `重置所有进度` |
| 83–85 | hint label | `化简：将随机矩阵化为单位矩阵\n复原：将单位矩阵变为目标矩阵\n求逆：通过行变换求逆矩阵` |

### Game windows

| Line | Where | Text |
|------|-------|------|
| 192 | mode-1 Toplevel title | `化简模式 - {n}阶矩阵化为单位矩阵` |
| 214 | mode-1 back button | `返回主界面` |
| 233 | mode-2 Toplevel title | `复原模式 - {n}阶矩阵恢复目标矩阵` |
| 253 | mode-2 back button | `返回主界面` |

### Message boxes

| Line | API | Title | Message |
|------|-----|-------|---------|
| 130 | `messagebox.showerror` | `错误` | `无法保存进度，请检查文件夹权限` |
| 153 | `messagebox.askyesno` | `确认重置` | `确定要重置化简模式的进度吗？将回到第1关。` |
| 157 | `messagebox.showinfo` | `重置成功` | `化简模式进度已重置为第1关` |
| 161 | `messagebox.askyesno` | `确认重置` | `确定要重置复原模式的进度吗？将回到第31关。` |
| 165 | `messagebox.showinfo` | `重置成功` | `复原模式进度已重置为第31关` |
| 169 | `messagebox.askyesno` | `确认重置` | `确定要重置所有游戏进度吗？` |
| 174 | `messagebox.showinfo` | `重置成功` | `所有进度已重置为第1关` |
| 183 | `messagebox.showinfo` | `恭喜` | `已完成所有化简关卡！` |
| 225 | `messagebox.showinfo` | `恭喜` | `已完成所有复原关卡！` |

### Button label literals after a reset

| Line | Text |
|------|------|
| 156 / 172 | `化简模式 (1-30关) 当前进度: 1/30` |
| 164 / 173 | `复原模式 (31-60关) 当前进度: 1/30` |

### Non-UI strings (docstrings, keys, paths, style values)

* Docstrings (lines 89, 110, 124, 133, 142, 152, 160, 168, 177, 219, 258, 264):
  `获取保存文件的路径（优先程序所在目录，否则用户AppData）`,
  `加载保存的进度，返回字典 {mode1: int, mode2: int}`, `保存当前进度`,
  `更新化简模式总通关次数（1~30）`, `更新复原模式总通关次数（31~60）`,
  `单独重置化简模式进度为第1关`, `单独重置复原模式进度为第31关`, `重置所有进度为初始值`,
  `启动化简模式，current_pass 为当前已通关次数（1~30）`,
  `启动复原模式，current_pass 为当前已通关次数（31~60）`,
  `启动求逆模式，无需关卡进度`, `游戏窗口关闭时，重新显示主窗口`.
  (`__init__` has **no** docstring — its `co_consts[0]` is the window title.)
* JSON keys: `mode1`, `mode2`; file name `game_progress.json`; fallback folder `LinearAlgebraGame`;
  environment variables `APPDATA`, `sys.frozen`; encodings/modes `utf-8`, `r`, `w`, `a`.
* Geometry: `400x280` (launcher), `400x400` (mode 1), `500x400` (mode 2).
* Colours: `white`, `gray`, `black`, `#ffcccc` (both `↺` + global reset), `#a8e6cf` (mode 1),
  `#ffd3b5` (mode 2), `#b5d8ff` (mode 3).
* Fonts: `('Arial', 16, 'bold')`, `('Arial', 10)`, `('Arial', 9)`, `('Arial', 8)`.
* Misc: `raised`, `left`, `se`, `WM_DELETE_WINDOW`, `0.95` (twice, `relx`/`rely`), `(0, 8)` (`padx`),
  `pady` values 10 / 5 / 4 / 5 and the `after(10, …)` delay.

## 8. Unrecoverable / ambiguous details

| Location | What is uncertain | Why | How it was reconstructed |
|----------|-------------------|-----|--------------------------|
| lines 1–9, and every line that contains only `#` | the original comment / blank-line text | comments and blank lines emit no bytecode and are not in `co_consts` | padded with `#` so that all following line numbers match the original exactly; the padding lines are marked in the file header |
| lines 83–85 | the physical layout of the 3-line `text=` argument | a folded implicit concatenation, a triple-quoted string, or a single-line string followed by empty parenthesised lines all compile to the same constant **and** the same line attributions | written as three adjacent literals on lines 83/84/85 (flagged `# ?AMBIGUOUS` at the end of line 86) |
| all string literals | `'…'` vs `"…"`, `"""…"""` vs `'''…'''` | identical bytecode | single quotes for one-line strings, `"""…"""` for docstrings |
| lines 48/139/149 | inner quote style inside the f-strings (`{self.progress["mode1"]}` vs `{self.progress['mode1']}`) | PEP 701 (3.12+) makes both forms compile identically | double quotes inside the f-string |
| `except:` at lines 99, 119, 129 | the source form of the bare handlers | proven bare: `co_names` of those three functions contains **no** exception class name (a typed `except X:` would need a `LOAD_GLOBAL X`), so no `as` name either (`varnames` are only `self`/`path`/`f`/`appdata`/`app_dir`) | `except:` |
| — | no other uncertainty | the dump of the reconstruction is byte-identical to the original dump | — |
