# 线性代数小游戏 C++ 版 —— 代码结构说明

> 课程设计文档 · 由 Python（tkinter）版改写为 C++（Win32 API）版
>
> 功能基准：**v1.7**，即 GitHub 仓库 `hhjjyyOVO/matrix` 的 main 分支
> （commit `fa6d7be7deffdc390be535395a95f1ed5779b111`），源码归档于 `Python原版源码/v1.7/`
> 代码规模：C++ 核心 **8056 行**（`cpp/include` 16 个头文件 + `cpp/src` 16 个 .cpp），
> 自动化测试 **4155 行**（`cpp/tests`）
> 测试结果：`cpp\build.bat test` → **5400 项断言，0 失败**

---

## 目录

1. [项目背景与版本溯源](#1-项目背景与版本溯源)
2. [原程序功能清单](#2-原程序功能清单)
3. [技术选型与理由](#3-技术选型与理由)
4. [工程目录结构](#4-工程目录结构)
5. [分层架构](#5-分层架构)
6. [模块详解](#6-模块详解)
7. [关键算法与数据结构](#7-关键算法与数据结构)
8. [Python → C++ 对照表](#8-python--c-对照表)
9. [构建与运行](#9-构建与运行)
10. [测试与验证](#10-测试与验证)
11. [与原版的差异清单](#11-与原版的差异清单)
12. [可扩展方向](#12-可扩展方向)

---

## 1. 项目背景与版本溯源

### 1.1 任务

把《线性代数小游戏》从 **Python 底层** 改写为 **C++ 底层**，原程序功能全部保留。

本项目的版本基准经历过一次切换：

| 阶段 | 基准 | 来源方式 |
|---|---|---|
| 第一阶段 | **v1.4** | 目录里只有 `线性代数小游戏_v1.4.exe`，没有源码，靠**逆向**拿到 |
| 第二阶段（当前） | **v1.7** | 仓库 `hhjjyyOVO/matrix` 的 main 分支**直接提供源码**，逐字归档 |

也就是说：v1.4 的源码是*从 exe 里挖出来的*，v1.7 的源码是*从仓库里取回来的*。前者用来证明"逆向结果可信"，后者用来提供最终的功能基准。

### 1.2 第一阶段：从 exe 逆向出 v1.4

目录里最初只有一个 `线性代数小游戏_v1.4.exe`（12.3 MB），没有源码。为了做到"功能全部保留"，先做了完整溯源：

| 步骤 | 做法 | 产出 |
|---|---|---|
| ① 识别打包方式 | 读取 PE 头、搜索特征串 | 命中 `MEI\014\013\012\013\016` + `python314.dll` → PyInstaller onefile，Python 3.14 |
| ② 解包 CArchive | 自行解析文件尾 88 字节的 cookie（magic + pkgLength + tocOffset + tocLength + pyVersion + pylibname），再按 TOC 逐条 zlib 解压 | 取出 `main`、`PYZ.pyz`、`tcl/tk` 运行库等 |
| ③ 解包 PYZ | 解析 `PYZ\0` + Python magic + `!i` toc_offset，TOC 是 marshal 序列化的 `{名字: (类型, 偏移, 长度)}` 字典 | 取出 `common`、`matrix1`、`matrix2`、`matrix3` 四个模块的 code object |
| ④ 反汇编 | 直接 `marshal.loads` 得到 code object，用 `dis` 递归输出（含常量表、名字表、变量表、每条指令对应的**原始行号**） | 5 份反汇编文本，共约 460 KB |
| ⑤ 还原源码 | 按反汇编逐行重建 Python 源码 | 5 个 `.py` 文件 |
| ⑥ 校验 | 重新编译还原出的源码，再用同一个反汇编器 dump，与原反汇编**逐条指令比对**（操作码、跳转目标、常量、名字、栈深、行号） | 全部 **EXACT MATCH** |

随后拿到 GitHub 仓库 `github.com/hhjjyyOVO/matrix`，检查发现：

- 仓库 main 分支已经是 **v1.7**（改用 sympy 支持符号运算、新增 demo 模式、拆出 `help_texts.py`），与目录里的 exe **不是同一版本**；
- 但仓库历史提交 `4a812fd` 的 `v1.4/` 目录下**保存着完整源码**，且文件名与 exe 完全对应（`线性代数小游戏_v1.4.spec`）。

于是把 `v1.4/` 的 5 个源码文件取回，与上一步的还原结果对照，**逐字一致**——包括每个中文字符串、颜色值、字体、窗口尺寸公式。这证明了逆向结果的正确性，也解释了为什么后来的 v1.7 移植可以直接信任仓库源码：**同一套逆向流程已经被官方源码验证过一次**。

`Python原版源码/` 目录下的 5 个 `.py`（`common.py` / `main.py` / `matrix1.py` / `matrix2.py` / `matrix3.py`）就是这一基准，保留下来供对照。

### 1.3 第二阶段：以 v1.7 为功能基准

当前 C++ 版的目标是仓库 main 分支的 head，即 **v1.7**：

| 项目 | 内容 |
|---|---|
| 仓库 | `https://github.com/hhjjyyOVO/matrix` |
| 分支 | `main` |
| 完整 commit SHA | `fa6d7be7deffdc390be535395a95f1ed5779b111` |
| 提交信息 | `docs: convert changelog and manual to Markdown, update for v1.7` |
| 作者 | hhjjyyOVO（hhjjyy），许可证 MIT |

七个源码文件全部归档在 `Python原版源码/v1.7/`：

| 文件 | 字节数 | 行数 | 作用 |
|---|---:|---:|---|
| `common.py` | 15337 | 462 | 符号运算兼容层 + 矩阵工具 + `GameBase` |
| `main.py` | 20074 | 448 | 启动器、进度与设置存档、四个模式入口 |
| `simplify_mode.py` | 4656 | 130 | 化简模式 |
| `restore_mode.py` | 7752 | 202 | 复原模式 |
| `inverse_mode.py` | 19385 | 475 | 求逆模式（含结构化操作步骤） |
| `demo_mode.py` | 23855 | 614 | 演示模式（自由矩阵） |
| `help_texts.py` | 7854 | 193 | 五份帮助文本 + `show_help()` |

归档时做了**逐字节校验**：每个文件的 Git blob SHA-1 由归档文件的原始字节复算得到，与仓库 tree `0da0d7745253599b856d8236890cc8a3e1079be1` 中对应 blob 的 SHA-1 **完全一致**；SHA-256 与字节数也一并记录在 `Python原版源码/v1.7/来源说明.md` 里。因此本 C++ 版对照的是一份可独立验证的权威副本，而不是"某个网页上的版本"。

v1.4 与 v1.7 并列保存（前者在 `Python原版源码/` 根目录、后者在 `v1.7/` 子目录），目的是在移植过程中随时能判断"某个行为到底是 v1.7 的新设计，还是自 v1.4 起就有的既有约定"。

> **结论：本 C++ 版以 `v1.7` 为唯一功能基准。** 目录里的 `线性代数小游戏_v1.4.exe` 仍然保留，但只作为"逆向溯源是否可信"的历史证据，不再是功能基准。

---

## 2. 原程序功能清单

### 2.1 启动器

<img src="images/启动器.png" width="620" alt="启动器">

窗口是**可缩放**的，启动时直接最大化（对应原程序 `master.state('zoomed')`），内容整体垂直居中：标题、四行模式按钮（化简 / 复原各带一个"练习"按钮，求逆、演示各占一行）、`重置所有进度`、一行灰色说明文字，右上角 `⚙️` 设置与 `?` 帮助，底部一行"作者: hhjjyy | 版本: 1.7"。

### 2.2 四种游戏模式

| 模式 | 目标 | 界面 | 进度 |
|---|---|---|---|
| **化简模式** | 把随机生成的可逆矩阵化为**单位矩阵** | 单个矩阵 | 第 1–18 关（2→10 阶） |
| **复原模式** | 把单位矩阵变成**目标矩阵** | 左目标 / 右当前，双矩阵 | 第 1–18 关（2→10 阶） |
| **求逆模式** | 左侧化为单位阵，右侧同步变成**逆矩阵**；左侧矩阵可自定义（支持符号） | 双矩阵 + 步骤记录 | 无进度 |
| **演示模式** | 自由矩阵练习，**没有通关条件** | 任意 m×n 矩阵（1~10 × 1~10）+ 自定义 / 保存 / 存档界面 | 无进度 |

<table>
<tr>
<td><img src="images/化简模式.png" width="300" alt="化简模式"></td>
<td><img src="images/复原模式.png" width="320" alt="复原模式"></td>
</tr>
<tr>
<td><img src="images/求逆模式.png" width="320" alt="求逆模式"></td>
<td><img src="images/演示模式.png" width="320" alt="演示模式"></td>
</tr>
</table>

> 四张截图都是在**最大化/全屏之后**的真实窗口里截取的，因此可以看出"重新排版"这一层机制的效果（见 [7.8](#78-窗口形态与重新排版)）。

### 2.3 操作方式（四模式通用）

- **选行**：鼠标点矩阵中的任一格 → 该行高亮为绿色；`Ctrl + 数字 1..9` 也可以选中，`Ctrl + 0` 选中**第 10 行**（阶数 ≥ 10 时；这是 v1.7 新增的绑定）。上一次选中的行保持黄色。
- **行变换**：

  | 键 | 含义 |
  |---|---|
  | `w` / `s` | 当前行与上一行 / 下一行**交换** |
  | `r` | 当前行与**上一次选中的行**交换（两个标记也对调） |
  | `q` | 当前行 **减去** 上一次选中的行 |
  | `e` | 当前行 **加上** 上一次选中的行 |
  | `a` | 当前行 **除以 2**；连按则先撤销上次除法，再除以 3、4、5…… |
  | `d` | 当前行 **乘以 2**；连按则先撤销上次乘法，再乘以 3、4、5…… |
  | `f` | 当前行 **取负**（乘以 −1） |
  | `z` / `x` | **撤销 / 重做**（历史最多 100 步） |

- **界面按钮**：左上角 `↺` 重新出题（复原模式左右各一个，分别重置目标矩阵 / 当前矩阵）、右上角 `?` 操作说明、右下角 `返回主界面`；启动器右上角另有 `⚙️` 设置。
- **设置**：`全屏显示` 与 `显示数字单元格边框` 两项开关，保存在进度文件里（见 [6.6](#66-progressh--progresscpp--关卡进度与设置存档)）。
- **全屏退出**：全屏模式下按 `Esc` 退出全屏（对应原程序 `win.bind('<Escape>', ...)`）。

### 2.4 其它

- 全部矩阵元素使用**精确运算**：v1.4 是 `fractions.Fraction`，v1.7 换成 sympy 的 `Integer` / `Rational` / `Symbol`，因此元素可以是 `2*a+1` 这样的**符号表达式**；C++ 侧对应 `Expr`（精确有理函数，见 [6.2](#62-exprh--exprcpp--精确符号表达式)）。无论哪一版都是精确的，"化为单位矩阵"能被严格判定，不会有浮点误差。
- 关卡进度与设置存为 exe 同目录下的 `game_progress.json`，格式见 [6.6](#66-progressh--progresscpp--关卡进度与设置存档)；若目录不可写则退回 `%APPDATA%\LinearAlgebraGame\`。
- 矩阵阶数随关卡自动增长：`n = 2 + (通关次数 - 1) // 2`，**上限 10 阶**（v1.4 是 15 阶）。
- 演示模式另有自己的存档 `saved_matrices.json`（见 [6.14](#614-game_mode4h--cpp--演示模式)）。

---

## 3. 技术选型与理由

### 3.1 精确有理数：自研 `Fraction`，不用 `double`

原程序的矩阵元素在 v1.4 里全是 `Fraction`，行变换过程中会反复出现 `1/3`、`5/7` 这类分数。若用 `double`：

- `1/3` 无法精确表示，反复加减后会出现 `0.9999999999999999`；
- 而"通关判定"要求 `mat[i][j] == 1` **严格成立**——用 `double` 会导致玩家明明已经把矩阵化简正确，程序却永远判不出胜利。

因此实现 `Fraction`：分子分母各一个 64 位整数，每次运算后约分并规范符号，中间乘加用 `__int128` 防止溢出。语义与 Python 的 `fractions.Fraction` 对齐（含 `str()` 的输出格式），这也是后面能逐条对照测试的前提。

v1.7 仍然需要它：`Expr` 的**系数**就是 `Fraction`（见下）。

### 3.2 符号运算：自研「有理函数」内核，不用 sympy

v1.7 把矩阵元素从 `Fraction` 换成了 sympy 的 `Integer` / `Rational` / `Symbol`，于是元素可以是 `2*a+1`。Python 里 `import sympy` 一行就解决了；**C++ 里没有 sympy，也不应该引入一个计算机代数系统**，所以自己写了一个"刚好够用"的精确符号层（`expr.h` / `expr.cpp`）。

**数学上的选择**：把表达式表示成**多元有理函数**

```
Expr = 分子多项式 / 分母多项式        （分母恒不为零）
```

多项式用 `map<单项式, Fraction>` 表示，单项式是 `符号名 → 指数`；系数就是上面那个精确 `Fraction`。

**为什么有理函数"刚好够用"**：整个游戏对符号表达式只做两类要求——

| 需求 | 原 Python 的做法 | 有理函数为什么能精确做到 |
|---|---|---|
| `is_invertible` | `Matrix.rank() == len(mat)`，sympy 在有理函数域上消元 | 有理函数对 `+ − × ÷` **封闭**，消元过程不会跑出这个域，求秩完全照搬数值情形 |
| `is_identical` / 零判定 | `simplify(a - b) == 0` | 规范形式下 `num == 0` 就等价于整体为 0；`a/b == c/d ⟺ a*d == c*b`，两个多项式相乘的比较是**精确**的，不需要"化简猜测" |

也就是说，sympy 在这里承担的工作量其实只有"多项式算术 + 求秩 + 判定相等"，不需要三角、开方、超越数、因式分解、符号积分这些东西。自己实现一个有理函数域，既避开了第三方依赖，又保证了**判定永远不会"不确定"**——这一点比"支持更多函数"重要得多。

**解析器**（`Expr::tryParse`）：递归下降，文法如下

```
expression := term (('+' | '-') term)*
term       := factor (('*' | '/') factor)*
factor     := ('+' | '-')* power
power      := atom ('**' | '^' signed_integer)?
atom       := number | identifier | '(' expression ')'
```

支持：整数、`3/4` 这类用除法写的分数、`*`、`**` 与 `^` 两种幂写法（含 `x**(-2)` 这种负指数）、任意层括号、任意标识符（`a`、`b`、`x1`、`_t` 都行）。拒绝时会给出明确原因（"表达式不能为空"、"括号不匹配"、"指数必须是整数"……）。

**打印器**（`Expr::toString`）：逐条复刻 sympy 1.14 的输出习惯——

- **项序**：按单项式**指数向量的字典序降序**（这正是 sympy `Add.as_ordered_terms` 用 `neg(monomial_key(lex))` 升序的结果）；
- **sympy 的特例**：若整式恰好两项，其中一项是**正常数**、另一项是「负有理数 × 只含一个符号的单项式」，则常数项排在最前——对应 sympy 源码里 `Spot the special case of Add(Number, Mul(Number, expr))` 那段，效果是打印成 `1 - a` 而不是 `-a + 1`；
- **系数**：`2*a*b/3`、`a/2`、`-a/2`（系数写在单项式前面，分母挂在最后）；
- **分母的括号**：只有"裸数字 / 单个符号 / 单个符号的幂"不加括号，其余都加：`a/b`、`a/b**2` 不加，`a/(2*b)`、`a/(b*c)`、`a/(a + 1)` 要加——不加括号语义就变了（`a/2*b` 会变成 `(a/2)*b`）。

**一处诚实的差异**：sympy 会保留 `a/3 + 1/2` 这种**和式形式**，而本实现统一通分成 `(2*a + 3)/6`。两者数学上完全相等，且行变换只用整数倍，所以**运算结果、秩、零判定完全一致**，只有"长什么样"不同。测试专门把这类情况单独分类统计与验证（见 [10.1](#101-符号表达式内核对照测试--1072-项) 与 [11.3](#113-与-python-版的实现差异)）。

### 3.3 矩阵元素换成 `Expr` 之后：求秩要防"表达式爆炸"

元素类型从 `Fraction` 变成 `Expr` 之后，最直接的写法——照抄数值版的高斯消元，每一步算 `a[row][col] / pivot`——在符号情形下会**灾难性地膨胀**：每做一次除法就多一层分母，几行消元之后分子分母都是几十项的多项式。实测在测试语料上，朴素实现跑完要**超过 90 秒**。

`matrixRank` 因此做了两件事（见 [7.3](#73-矩阵求秩)）：

1. **先按行消分母**：把每行乘以"该行所有分母之积"。行乘以非零标量不改变秩（在有理函数域里这是可逆运算），但之后整行都是多项式，消元过程中不会再出现分母层层累乘；
2. **无分式消元**：用 `a[row] = a[row] * pivot - a[rank] * a[row][col]` 代替 `a[row] -= (a[row][col] / pivot) * a[rank]`，中间结果始终保持多项式；再用 `reduceContent()` 约掉系数公约数。

改完之后同一套语料只要 **7 秒**（约 13 倍），并且结果与 sympy 的 `Matrix.rank()` 逐条一致。

### 3.4 JSON：自己写一个读写器，只为"和 Python 逐字节一样"

原程序用 `json.dump` 存进度、存矩阵存档。如果 C++ 版写出的字节哪怕差一个空格，两个版本就会互相判定为"文件被改过"，"共用同一份存档"这个目标就没了。所以：

- 不引入第三方 JSON 库（本项目的硬约束是"一个 g++ 就能编译"）；
- 手写 `json.h` / `json.cpp`，把 CPython `json` 模块的两种输出逐字节复刻：
  - `json.dump(obj, f)`：分隔符是 `", "` 与 `": "`，单行，默认 `ensure_ascii=True`（中文写成 `\uXXXX`）→ `Value::dump()`；
  - `json.dump(obj, f, ensure_ascii=False, indent=2)`：缩进 2，中文原样 UTF-8 → `Value::dumpIndented(2)`。

细节见 [6.5](#65-jsonh--jsoncpp--与-python-逐字节一致的-json-读写) 与 [11.3](#113-与-python-版的实现差异)（其中有一条**换行符**的差异必须说明）。

### 3.5 界面：直接用 Win32 API，不引入 Qt / MFC

- 原界面是 **tkinter**，控件集合很小：`Label` / `Button` / `Entry` / `Frame` / `Text`（v1.7 又多了 `Listbox` / `Checkbutton` / `simpledialog.askstring`）。用 `CreateWindowExW` + 标准窗口类（`Static` / `Button` / `Edit` / `ListBox`）就能一一对应，不需要引入几百 MB 的框架；
- 课程设计环境里只有 MinGW，**没有 Qt/MFC**，用原生 API 可以保证"拿到任何一台装了 MinGW 的机器都能一键编译"；
- 最终产物是**单个静态链接的 exe**（约 2.8 MB），不需要任何运行时 DLL，便于提交。

为了不让界面代码散落到各游戏模块里，专门写了一层薄封装（`win32ui.h`，861 行实现），把 `CreateWindowExW`、消息循环、`WM_COMMAND` 分发、字体/画刷缓存、DPI 缩放、全屏切换都收在一处。`help_texts.cpp` 里那个统一的帮助窗口也复用了这一层。

### 3.6 编码与 Unicode

程序里所有中文界面文字都以 `L"..."` 宽字面量书写，编译参数固定为：

```
-finput-charset=UTF-8 -fexec-charset=UTF-8 -fwide-exec-charset=UTF-16LE
```

Win32 的 `*W` 系列 API 使用 UTF-16，因此中文显示与输入都不会乱码。

**一个必须注意的坑**：Windows 上 `std::ofstream(const char*)` 会按"当前 ANSI 代码页"解释文件名。本工程的路径里含中文（`C++课程设计`），若用 `ofstream` + UTF-8 路径字符串写存档，路径会被错误解码，读写全部失败。因此 `progress.cpp` / `game_mode4.cpp` 的文件读写**全部改用 `CreateFileW` / `ReadFile` / `WriteFile`**（这个 bug 是被自动化测试抓出来的，见 [10.3](#103-游戏逻辑测试--408-项)）。

> 顺带一提：`cpp\build.bat` 是**纯 ASCII** 的。cmd.exe 用 OEM 代码页解码 .bat，文件里出现 UTF-8 中文会破坏脚本自身，所以注释也一律写英文，中文文档只放在 `文档\` 里。

---

## 4. 工程目录结构

```
C++课程设计/
├── 线性代数小游戏_v1.4.exe          第一阶段的逆向来源（exe 已无法提供源码）
│
├── cpp/                             ★ C++ 工程
│   ├── include/                     头文件（16 个，共 1666 行）
│   │   ├── fraction.h               精确有理数
│   │   ├── expr.h                   精确符号表达式（有理函数，替代 sympy）
│   │   ├── matrix.h                 矩阵类型 + 初等行变换 + 求秩
│   │   ├── textutil.h               UTF-8 / UTF-16 转换
│   │   ├── json.h                   手写 JSON 读写（对齐 CPython json）
│   │   ├── help_texts.h             五份帮助文本 + 统一帮助窗口
│   │   ├── gamesettings.h           全局设置（fullscreen / showBorder）
│   │   ├── progress.h               关卡进度与设置存档
│   │   ├── win32ui.h                Win32 控件封装层
│   │   ├── matrixgrid.h             矩阵单元格网格
│   │   ├── gamebase.h               行变换游戏基类
│   │   ├── game_mode1.h             化简模式
│   │   ├── game_mode2.h             复原模式
│   │   ├── game_mode3.h             求逆模式 + 自定义矩阵编辑器
│   │   ├── game_mode4.h             演示模式 + 编辑器 + 存档管理窗口
│   │   └── launcher.h               模式选择启动器
│   ├── src/                         实现（16 个 .cpp，共 6390 行）
│   │   ├── fraction.cpp             (240 行)
│   │   ├── expr.cpp                 (691 行)  符号内核：多项式 + 解析 + 打印
│   │   ├── matrix.cpp               (255 行)  求秩 / 可逆 / 六种行变换
│   │   ├── textutil.cpp             ( 43 行)
│   │   ├── json.cpp                 (838 行)
│   │   ├── help_texts.cpp           (367 行)
│   │   ├── progress.cpp             (205 行)
│   │   ├── win32ui.cpp              (861 行)
│   │   ├── matrixgrid.cpp           (104 行)
│   │   ├── gamebase.cpp             (405 行)
│   │   ├── game_mode1.cpp           (128 行)
│   │   ├── game_mode2.cpp           (193 行)
│   │   ├── game_mode3.cpp           (425 行)
│   │   ├── game_mode4.cpp           (970 行)
│   │   ├── launcher.cpp             (472 行)
│   │   └── main.cpp                 ( 79 行)  程序入口
│   ├── tests/                       自动化测试（8 个 .cpp + 1 个自绘工具，共 4155 行）
│   │   ├── test_expr.cpp            符号内核 vs 真实 sympy（189 行）
│   │   ├── test_math.cpp            数值内核 vs v1.4 common.py（187 行）
│   │   ├── test_game.cpp            游戏逻辑（1432 行）
│   │   ├── test_demo.cpp            演示模式（1256 行）
│   │   ├── test_json.cpp            JSON 序列化对照（452 行，需 Python）
│   │   ├── test_json_fuzz.cpp       随机语料往返（202 行，需 Python）
│   │   ├── test_json_roundtrip.cpp  存档往返小工具（90 行，需 Python 驱动）
│   │   ├── test_help.cpp            帮助文本无损导出（153 行，需 Python 比对）
│   │   ├── capture_ui.cpp           界面自绘成图片（178 行）
│   │   ├── expr_vectors.txt         2031 行符号测试向量（由 sympy 1.14 生成）
│   │   ├── math_vectors.txt         3409 行数值测试向量（由 v1.4 common.py 生成）
│   │   ├── demo_reference.json      演示模式存档的 CPython 参照输出
│   │   └── *.py                     生成/比对脚本（compare_json / compare_help / …）
│   ├── build.bat                    一键编译 / 测试（Windows）
│   ├── Makefile                     GNU Make 构建
│   ├── CMakeLists.txt               CMake 构建
│   └── build/                       编译产物
│
├── Python原版源码/                   ★ Python 基准源码（两级并列）
│   ├── common.py      (116 行)      ┐
│   ├── main.py        (272 行)      │ v1.4：只有 exe，靠逆向还原
│   ├── matrix1.py     (363 行)      │ 之后与仓库 4a812fd 的 v1.4/ 逐字比对通过
│   ├── matrix2.py     (432 行)      │
│   ├── matrix3.py     (474 行)      ┘
│   └── v1.7/                        ★ 当前功能基准
│       ├── common.py      (462 行)  sympy 兼容层 + GameBase
│       ├── main.py        (448 行)  启动器 + 进度/设置 + 四个模式入口
│       ├── simplify_mode.py  (130 行)  化简模式
│       ├── restore_mode.py   (202 行)  复原模式
│       ├── inverse_mode.py   (475 行)  求逆模式（结构化步骤 + 符号自定义矩阵）
│       ├── demo_mode.py      (614 行)  演示模式（自由矩阵 + 存档）
│       ├── help_texts.py     (193 行)  五份帮助文本
│       ├── 来源说明.md              commit SHA、字节数、SHA-256、Git blob SHA-1
│       ├── 版本更新说明.md          上游自带的版本变更说明
│       └── 说明书.md                上游自带的用户手册
│
├── 文档/
│   ├── C++版代码结构说明.md          本文档
│   └── images/                      界面截图（v1.7 重新生成）
│       ├── 启动器.png / 化简模式.png / 复原模式.png
│       └── 求逆模式.png / 演示模式.png
│
└── 逆向工具/                         第一阶段溯源过程使用的脚本与记录
    ├── pyi_extract.py               PyInstaller CArchive 解包
    ├── pyz_extract.py               PYZ 解包
    ├── dump_code.py                 code object 反汇编
    ├── verify_recon.py              还原结果与原字节码比对
    ├── gen_math_vectors.py          由 v1.4 common.py 生成数值测试向量
    ├── *_disasm.txt                 5 份反汇编记录
    └── *_summary.md                 各模块行为摘要
```

---

## 5. 分层架构

```
┌──────────────────────────────────────────────────────────────────────┐
│  main.cpp            wWinMain / main  →  创建启动器 → 进入消息循环      │
├──────────────────────────────────────────────────────────────────────┤
│  应用层                                                                │
│    launcher.h/.cpp     模式选择窗口、进度/设置读写、关卡推进、练习模式   │
│                        游戏窗口生命周期（练习 / 求逆 / 演示都走这里）    │
├──────────────────────────────────────────────────────────────────────┤
│  游戏逻辑层                                                            │
│    gamebase.h/.cpp     行变换游戏基类（状态机 / 撤销 / 连击 / 键盘分发）  │
│      ├── game_mode1    化简模式     （boards_ 1 块矩阵）                │
│      ├── game_mode2    复原模式     （boards_ 1 块 + 独立目标矩阵）      │
│      └── game_mode3    求逆模式     （boards_ 2 块 + 结构化步骤记录）    │
│    game_mode4.h/.cpp   演示模式     （不继承基类：任意 m×n、无通关条件）  │
├──────────────────────────────────────────────────────────────────────┤
│  界面层                                                                │
│    win32ui.h/.cpp      Window / 控件工厂 / 消息循环 / 全局键盘 / 对话框  │
│                        最大化 / 无边框全屏 / WM_SIZE 回调 / 列表框       │
│    matrixgrid.h/.cpp   矩阵单元格网格（复用更新 + 行高亮 + 灰列）        │
│    help_texts.h/.cpp   五份帮助文本 + 唯一的帮助窗口                     │
├──────────────────────────────────────────────────────────────────────┤
│  数据与基础层                                                          │
│    progress.h/.cpp     存档（对齐 CPython 的 JSON，Win32 宽字符文件 IO）  │
│    gamesettings.h      设置结构（fullscreen / showBorder）              │
│    json.h/.cpp         手写 JSON 读 / 写 / 转义 / 缩进                  │
│    matrix.h/.cpp       矩阵类型、单位阵、求秩、可逆性、六种行变换         │
│    expr.h/.cpp         精确有理函数：多项式、解析、sympy 风格打印        │
│    fraction.h/.cpp     精确有理数（分子/分母 + __int128 中间运算）       │
│    textutil.h/.cpp     UTF-8 ↔ UTF-16                                  │
└──────────────────────────────────────────────────────────────────────┘
```

**依赖方向严格单向**：上层可以调用下层，下层从不反向依赖。因此 `fraction` / `expr` / `matrix` / `json` / `progress` 这些模块完全不涉及界面，可以脱离 GUI 单独做单元测试——`tests/test_expr.cpp` 只链接 `expr.cpp` + `fraction.cpp` + `matrix.cpp`，`tests/test_math.cpp` 连 `expr` 都不需要，`tests/test_json.cpp` 只链接 `json.cpp`。

---

## 6. 模块详解

### 6.1 `fraction.h` / `fraction.cpp` —— 精确有理数

**职责**：完全替代 Python 的 `fractions.Fraction`，并作为 `Expr` 的系数类型。

**不变式**：任何时刻都满足

1. 分母 `den_ > 0`；
2. `gcd(|num_|, den_) == 1`（已约分）；
3. 零唯一表示为 `0/1`。

因为对象始终处于规范形式，`operator==` 只需直接比对分子分母即可，不需要通分。

**关键接口**

| 成员 | 说明 |
|---|---|
| `Fraction(long long)` / `Fraction(n, d)` | 构造；`d == 0` 抛 `std::domain_error` |
| `tryParse(text, out)` / `parse(text)` | 解析 `"3"`、`"-5"`、`"3/4"`、`"-6/8"`、`"1.25"`，容忍前后空格；失败返回 `false` |
| `toString()` | 分母为 1 输出整数（`"5"`），否则输出 `"3/4"`——与 Python `str(Fraction)` 一致 |
| `+ - * / 一元-  == != < <= > >=` | 四则与比较；与 `long long` 的比较也有重载，方便写 `mat[i][j] != 1` |
| `isZero() / isInteger() / isOne()` | 判定辅助 |

**实现要点**

- 加减法把分子分母交叉相乘，中间结果用 `__int128` 承接，避免 `long long` 相乘溢出：

  ```cpp
  __int128 num = (__int128)num_ * rhs.den_ + (__int128)rhs.num_ * den_;
  __int128 den = (__int128)den_ * rhs.den_;
  ```

- 乘除法先做**交叉约分**再相乘，把中间值压到最小：

  ```cpp
  // a/b * c/d  →  先约掉 gcd(a,d) 与 gcd(c,b)
  long long g1 = gcd128(num_, rhs.den_);
  long long g2 = gcd128(rhs.num_, den_);
  long long n = (num_ / g1) * (rhs.num_ / g2);
  long long d = (den_ / g2) * (rhs.den_ / g1);
  ```

- 比较大小同样用 `__int128` 交叉相乘，不引入浮点。

---

### 6.2 `expr.h` / `expr.cpp` —— 精确符号表达式

**职责**：替代 sympy，把矩阵元素的类型从"有理数"扩展到"有理函数"。这是 v1.4 → v1.7 里**最大的一处新增实现**（143 + 691 行）。

#### 6.2.1 两个类

```cpp
using Monomial = std::map<std::string, int>;   // 符号名 -> 指数

class Polynomial {                 // 多元多项式
    std::map<Monomial, Fraction> terms_;       // 单项式 -> 有理系数
public:
    Polynomial operator+(const Polynomial&) const;   // 加、减、取负、乘
    bool isConstant() const;  Fraction constantValue() const;
    bool singleTerm(Fraction& c, Monomial& m) const;
    Fraction content() const;    // 各系数的"内容"：求秩时用它压制膨胀
    std::string toString() const;                      // 按 sympy 规则打印
};

class Expr {                       // 有理函数 num/den
    Polynomial num_, den_;
public:
    static Expr symbol(const std::string& name);
    static Expr fromPolynomial(const Polynomial& poly);
    static bool tryParse(const std::string& text, Expr& out, std::string* error = nullptr);
    Expr reduceContent() const;    // 约掉分子分母的数值内容（内部优化，不用于显示）
    bool isZero() const { return num_.isZero(); }
    bool isNumber() const;  bool isInteger() const;  bool isRational() const;
    Fraction asFraction() const;
    Expr simplify() const { return *this; }            // 构造时即归一，故为恒等
    Expr operator+ - * / -() const;
    bool operator==(const Expr&) const;  bool operator==(long long) const;
    std::string toString() const;
};
```

**为什么 `simplify()` 是恒等操作**：原程序到处写 `simplify(...)`。本实现的 `normalize()` 在每次构造/运算时就完成了"分母符号统一 + 单项式约分 + 分子分母相同则得 1"，所以到调用 `simplify()` 时已经无事可做。保留这个名字是为了让 C++ 代码与 Python 原文的**调用位置一一对应**，便于逐行对照。

#### 6.2.2 算术与判定

```cpp
Expr Expr::operator+(const Expr& rhs) const {
    Expr result;
    result.num_ = num_ * rhs.den_ + rhs.num_ * den_;   // 通分
    result.den_ = den_ * rhs.den_;
    result.normalize();
    return result;
}

bool Expr::operator==(const Expr& rhs) const {
    // a/b == c/d  ⟺  a*d == c*b（都是多项式，比较是精确的）
    return num_ * rhs.den_ == rhs.num_ * den_;
}
```

- **零判定精确**：`num_.isZero()` ⟺ 表达式恒为 0。这就是 `is_identity` / `matrices_equal` 里那个 `simplify(a-b) != 0` 的等价物。
- **相等判定精确**：交叉相乘，不做任何"猜测性化简"。
- **除零**：`operator/` 遇到 `rhs.isZero()` 抛 `std::domain_error`；解析器则提前给出"除数不能为零"。

`normalize()` 只处理 sympy 也会自动做的几件事：

1. 分子为 0 → 统一成 `0/1`；
2. 分子分母都是**单项式** → 约掉公共符号因子、合并数值系数（这是 sympy 唯一会自动约分的情形），并把分母系数的负号提到分子（`1/(-2*a)` 打印成 `-1/(2*a)`）；
3. 分子与分母完全相同 → 得 1；
4. 分母是系数为负的单项式 → 两边同时变号。

注意**不做**的事情：`(2*a + 2)/(4*b + 4)` 不会自动约成 `(a + 1)/(2*b + 2)`——sympy 也不约，保持原样才"看起来一样"。

#### 6.2.3 解析器

```cpp
bool Parser::parseAtom(Expr& out, std::string& error) {
    ...
    if (std::isalpha(...) || text_[pos_] == '_') {
        std::string name;
        while (std::isalnum(...) || text_[pos_] == '_') name += text_[pos_++];
        // 明确拒绝常见函数与常数，给出比 sympy 更清楚的提示
        static const char* kUnsupported[] = {
            "sin", "cos", "tan", "sqrt", "exp", "log", "ln", "pi", "E", "I", "oo",
        };
        for (const char* word : kUnsupported) {
            if (name == word) {
                error = "不支持 '" + name + "'（仅支持整数、分数与含字母的多项式/分式）";
                return false;
            }
        }
        out = Expr::symbol(name);
        return true;
    }
    ...
}
```

**为什么要把 `sin` / `sqrt` / `pi` 这些东西单独列出来拒绝**：有理函数域里它们根本不存在，如果只报"无法识别的字符"或默默当成符号，用户会以为 `sqrt(a)` 被理解了，然后在求秩时拿到一个错误的自变量名。显式拒绝 + 中文原因，是 C++ 版相对 sympy 的**有意改进**（sympy 会接受这些输入，然后在后面某个 `is_zero` 上卡住或返回 `None`）。

小数同理：`1.5` 在 sympy 里是 `Float`，在本实现里被明确拒绝（`Expr::parse` 只认整数和分式）。自定义矩阵编辑器因此只接受 `3`、`-3/4`、`2*a+1` 这三类写法。

#### 6.2.4 打印器：为什么需要"逐条对齐 sympy"

`Expr::toString()` 的输出会**直接显示在矩阵单元格里**，而测试又要求"和 sympy 的 `str()` 结果一致"，所以打印规则必须一条条对照、不能凭感觉写：

| 规则 | 例子 | 对应 sympy 的哪一点 |
|---|---|---|
| 项序：指数向量字典序降序 | `a**2 + a*b + b` 不会排成 `b + a*b + a**2` | `Add.as_ordered_terms` 用 `neg(monomial_key(lex))` |
| 两项特例：正常数 + 负单符号项 → 常数在前 | `1 - a`（不是 `-a + 1`） | `Add` 里 "Spot the special case of Add(Number, Mul(Number, expr))" |
| 系数写法 | `2*a*b/3`、`a/2`、`-a/2` | `Mul` / `Rational` 的打印顺序 |
| 分母括号 | `a/b`、`a/b**2` 不加；`a/(2*b)`、`a/(b*c)`、`a/(a + 1)` 加 | 不加就改变语义 |
| 纯数值走 `common.fmt` | `5`、`-3/4`、`0` | v1.7 `common.fmt(val)` |

`denominatorNeedsParentheses()` 把"分母是否需要括号"写成了一个显式判定：分母为常数 → 不加；分母只有一项且是"系数为 1 的单个符号的幂" → 不加；否则加。

---

### 6.3 `matrix.h` / `matrix.cpp` —— 矩阵与初等行变换

**职责**：对应原 `common.py` 的全部矩阵内容。元素类型是 `Expr`。

```cpp
class Matrix {                        // 内部是 vector<vector<Expr>>
    using Row = std::vector<Expr>;
    static Matrix identity(int n);     // 对应 create_identity
    static Matrix fromInts(const std::vector<std::vector<long long>>&);
    int  rows() const; int cols() const;
    int  size() const;                 // 沿用 len(mat) 的语义
    bool isSquare() const;
    Row& operator[](int i);            // 对应 mat[i]
    Expr& at(int i, int j);            // 对应 mat[i][j]
    std::string toString() const;      // 调试输出
};

bool isIdentity(const Matrix&);        // 对应 is_identity
bool isInvertible(const Matrix&);      // 对应 is_invertible（用秩判断）
int  matrixRank(const Matrix&);        // 对应 sympy Matrix.rank()（v1.7 新增）
bool matricesEqual(const Matrix&, const Matrix&);
Matrix generateInvertibleMatrix(int n);              // common.generate_invertible_matrix
Matrix generateRandomMatrix(int rows, int cols);     // demo_mode 的随机整数矩阵

void seedRandom(unsigned int);  void seedRandomFromEntropy();   // 测试复现

void swapRows  (Matrix&, int i, int j);
void rowAdd    (Matrix&, int target, int src, const Expr& factor = Expr(1));
void rowSub    (Matrix&, int target, int src, const Expr& factor = Expr(1));
void rowScale  (Matrix&, int row, const Expr& factor);
void rowDivide (Matrix&, int row, const Expr& divisor);
void rowNegate (Matrix&, int row);
```

**实现要点**

1. **原地修改**：六个行变换都直接改传入的矩阵并返回 `void`，与原 Python 语义一致（Python 的 `list` 是引用语义，`mat[i], mat[j] = mat[j], mat[i]` 会直接改动调用方的矩阵）。C++ 用引用参数表达同样的意图。
2. **深拷贝语义**：`Matrix` 内含 `vector<vector<Expr>>`，拷贝构造即深拷贝。原 Python 里到处出现的 `copy.deepcopy(self.matrix)`，在 C++ 里只要写 `Matrix a = matrix;` 就够了——这正是撤销栈能写得非常短的原因。
3. **`isInvertible` 改为"求秩后与阶数比较"**：v1.4 的写法是"高斯消元时若某列找不到主元就返回不可逆"。v1.7 的原程序改用 `Matrix.rank() == len(mat)`，C++ 版因此新增 `matrixRank`，`isInvertible` 变成 `matrixRank(mat) == mat.size()`；非方阵直接返回 `false`（不做无意义的可逆讨论）。这样符号矩阵也能正确判断。
4. **`matrixRank` 绝不修改入参**：内部先 `Matrix a = mat;` 拷贝，再在副本上消元。
5. **随机数**：原程序用 `random.randint(-3, 3)`，这里用 `std::mt19937` + `uniform_int_distribution<int>(-3, 3)`，并提供 `seedRandom(seed)` 以便测试复现。
6. **生成可逆矩阵**是"生成 → 判可逆 → 不可逆就重来"的拒绝采样，与原文完全一致；`generateRandomMatrix` 是演示模式用的**不要求可逆**版本。

---

### 6.4 `textutil.h` / `textutil.cpp` —— 字符串编码

```cpp
std::wstring widen(const std::string& utf8);   // UTF-8  → UTF-16
std::string  narrow(const std::wstring& wide); // UTF-16 → UTF-8
std::wstring toWString(long long);
std::wstring toWString(int);
```

只有 43 行，但它是**界面文字与 C++ 逻辑之间的桥梁**：`Expr::toString()` 返回 `std::string`（UTF-8，纯数值时全是 ASCII，含符号时也是 ASCII 标识符），送进界面时要 `widen()`；存档 JSON 反过来要用 `narrow()`。

---

### 6.5 `json.h` / `json.cpp` —— 与 Python 逐字节一致的 JSON 读写

**职责**：让 C++ 版写出的 JSON **逐字节**等同于 CPython 的 `json` 模块，从而两个版本能共用同一批数据文件（`game_progress.json` 与 `saved_matrices.json`）。

```cpp
enum class Type { Null, Bool, Number, String, Array, Object };

class Value {
public:
    Value(); Value(bool); Value(long long); Value(double); Value(const std::string&);
    static Value array();  static Value object();

    Type type() const;  bool isNull/isBool/isNumber/isString/isArray/isObject() const;
    bool asBool(bool fallback = false) const;
    long long asInt(long long fallback = 0) const;
    double asDouble(double fallback = 0.0) const;
    const std::string& asString() const;

    void push_back(const Value&);  std::size_t size() const;  const Value& at(std::size_t) const;
    void set(const std::string& key, const Value&);  bool has(const std::string&) const;
    const Value& get(const std::string&) const;
    const std::vector<std::pair<std::string, Value>>& members() const;

    std::string dump() const;                  // json.dump(obj, f)
    std::string dumpIndented(int indent = 2) const;   // …(ensure_ascii=False, indent=n)
};

bool parse(const std::string& text, Value& out, std::string* error = nullptr);
```

#### 6.5.1 三个刻意的设计决定

| 决定 | 为什么 |
|---|---|
| `Value` 用手写「标签联合」，不用 `std::variant` | 本项目不需要访问者模式；手写联合能顺便把"这个数字是整数还是浮点"这一位显式留下（`isReal_`）。`long long` 能精确表示 $2^{63}-1$，`double` 不能——先转 `double` 再输出就会变成 `9223372036854775808` |
| 对象成员用 `vector<pair<...>>`，不用 `std::map` | Python 3.7+ 的 `dict` 保证**插入顺序**，`json.dump` 就是按插入顺序输出的；用 `map` 会按字典序重排键，输出立刻与 Python 不一致 |
| 数组/对象内容用 `shared_ptr` 持有 | 让 `Value` 可以自由拷贝、可以直接放进 `vector`（存档列表就是这么存的） |

#### 6.5.2 需要复刻的两种 Python 输出

| Python | C++ | 分隔符 | 中文 | 换行 |
|---|---|---|---|---|
| `json.dump(obj, f)` | `dump()` | `", "` / `": "`，单行 | `\uXXXX`（`ensure_ascii` 默认 True） | 无 |
| `json.dump(obj, f, ensure_ascii=False, indent=n)` | `dumpIndented(n)` | 缩进 n | 原样 UTF-8 | 逐元素换行 |

两个容易踩的点：

- **紧凑模式反而要转义中文**。`json.dump` 默认 `ensure_ascii=True`，所以 `game_progress.json` 里若出现中文会写成 `\uXXXX`。这一点必须复刻，否则和 Python 写出的文件对不上。
- **`indent=0` 不等于紧凑**。Python 在 `indent=0` 时仍然逐元素换行，只是不补空格。想要紧凑输出必须直接调 `dump()`。

`json.cpp` 顶部保留了与 Python 前 88 行行为的对照说明，`cpp/tests/compare_json.py` 则用真 Python 生成参照文件逐字节比较（见 [10.6](#106-json-与帮助文本的逐字节对照可选需要-python)）。

> **一处已知的实现差异**：本模块用 `WriteFile` 二进制写出，换行是 **LF**；而 Python 的 `open(path, 'w', encoding='utf-8')` 在 Windows 上是**文本模式**，会把 `\n` 翻译成 `\r\n`。两者都是合法 JSON、互相都能正确解析，逐字节比较时把换行归一化即可。详见 [11.3](#113-与-python-版的实现差异)。

---

### 6.6 `progress.h` / `progress.cpp` —— 关卡进度与设置存档

```cpp
struct GameSettings {              // gamesettings.h
    bool fullscreen  = false;
    bool showBorder  = true;
};

struct GameProgress {
    static const int kMode1Min = 1, kMode1Max = 18;   // 化简模式 18 关（2阶→10阶）
    static const int kMode2Min = 1, kMode2Max = 18;   // 复原模式 18 关（2阶→10阶）
    int mode1 = 1;
    int mode2 = 1;
    GameSettings settings;
};

class ProgressStore {
public:
    GameProgress load() const;
    bool save(const GameProgress&) const;
    const std::wstring& path() const;
    static std::string toJson(const GameProgress&);
    static bool        fromJson(const std::string&, GameProgress&);
};

// 文件读写（Win32 宽字符接口，保证中文路径可用）
bool readWholeFile(const std::wstring& path, std::string& out);
bool writeWholeFile(const std::wstring& path, const std::string& text);
std::wstring executableDirectory();
```

**文件格式（与 v1.7 原程序完全一致，因此两种版本可以共用同一个存档文件）**

```json
{"mode1": 3, "mode2": 5, "settings": {"fullscreen": false, "show_border": true}}
```

- 由 `json::Value::dump()` 生成，分隔符刻意与 Python `json.dump` 的默认值一致（逗号后一个空格、冒号后一个空格）。
- 读取时把两个模式都夹到 `1..18`；`settings` 缺失时保留默认值 `{false, true}`。这是 v1.7 `load_progress()` 的行为——原代码里就有 `if mode1 > self.MODE1_MAX: mode1 = self.MODE1_MAX` 这样的夹取。

**路径解析顺序**

1. `exe 所在目录\game_progress.json`（用 `CreateFileW(..., OPEN_ALWAYS, ...)` 试探是否可写，顺便像原程序一样把文件建出来）；
2. 失败则退回 `%APPDATA%\LinearAlgebraGame\game_progress.json`（目录不存在则创建）。

**解析策略**：v1.4 版的 C++ 实现是"定向扫描 `"mode1"` 后面的整数"，因为当时只有一个 exe 需要兼容。v1.7 有了 `json` 模块，就直接用真正的 JSON 解析器了：`json::parse` → 检查 `isObject` → 逐字段取值。宽松性是靠**缺省值 + 夹取**实现的，而不是靠"字符串扫描"。

**读写实现**：全部使用 `CreateFileW` / `ReadFile` / `WriteFile`，**不使用 `std::ifstream/ofstream`**。原因是 Windows 的 `ofstream(const char*)` 按 ANSI 代码页解释文件名，本工程路径含中文（`C++课程设计`）时会失败（详见 [3.6](#36-编码与-unicode) 与 [10.3](#103-游戏逻辑测试--408-项)）。

---

### 6.7 `help_texts.h` / `help_texts.cpp` —— 帮助文本与统一帮助窗口

**职责**：对应 v1.7 的 `help_texts.py`——**五份**帮助正文（主界面、化简、复原、求逆、演示）+ 一个统一的 `show_help()` 窗口。

```cpp
namespace help {
enum class Mode { Main, Simplify, Restore, Inverse, Demo };

const wchar_t* text(Mode mode);            // 取正文（已 strip，UTF-16）
ui::Window* show(const std::wstring& title = L"操作说明",
                 Mode mode = Mode::Main);  // 打开帮助窗口，返回指针
}
```

**相对 v1.4 的整理**：v1.4 的三个模式各自把说明文本硬编码在自己的 `helpText()` 里，窗口尺寸还各不相同（400×500 / 450×550 / 500×600），`?` 按钮的响应代码在每个模式里都抄了一遍。v1.7 把文本集中到 `help_texts.py`，C++ 版跟着集中成一份：**窗口尺寸、字体、配色只有一处定义**（`550×500`、Arial 10、白底黑字、只读多行 EDIT），加新模式时不需要再抄一遍界面代码。

**文本怎么存**：正文里有半角 `"`、全角 `“”`、项目符号 `•`、箭头 `→`、`↺`、`⚙️`(U+2699 U+FE0F)、`≥`，还有 `/` 和 `...`。因此用**自定义分隔符的原始字符串**书写：

```cpp
const wchar_t* const kMainText = LR"HELP(【游戏模式】
• 化简模式：将随机矩阵化为单位矩阵（1-18关，2→10阶）
...
详细说明请在各模式内点击"?"按钮查看。)HELP";
```

用默认的 `LR"(...)"` 时，正文里任何一处 `)"` 都会提前结束字面量；用 `HELP` 作分隔符就完全不会误判，也不需要转义。**原始字符串里的换行就是正文里的换行，因此行尾不能有多余空格**——这一点被 `test_help.cpp` + `compare_help.py` 的逐字节比较盯着。

**生命周期约定**（与项目里其它窗口一致）：帮助窗口 `setQuitOnDestroy(false)`，关闭它不结束程序、也不影响调用它的游戏窗口；函数内部持有窗口对象（唯一的 owner），调用方不需要 `delete`；**同一时刻只保留一个帮助窗口**——再次调用会先把上一个关掉并把新的显示到最前，避免连点 `?` 堆出一排一模一样的窗。

---

### 6.8 `win32ui.h` / `win32ui.cpp` —— Win32 控件封装层

这一层是本工程里最"非数学"的部分，目的只有一个：**让上层游戏代码写起来像 tkinter 一样简单**。

#### 6.8.1 控件工厂

| 本工程 | 对应 tkinter | 底层实现 |
|---|---|---|
| `addLabel(text, x, y, w, h, style, extraStyle)` | `tk.Label(...).place(...)` | `CreateWindowExW(L"Static", ...)`，可传 `WS_BORDER` 得到 `relief='solid'` 的边框 |
| `addClickableLabel(..., onClick)` | `label.bind('<Button-1>', ...)` | 同上 + `SS_NOTIFY`，点击时父窗口收到 `WM_COMMAND` |
| `addButton(text, ..., onClick, style)` | `tk.Button(command=...)` | `BS_OWNERDRAW`，由 `WM_DRAWITEM` **自绘**，从而还原 tkinter 按钮的底色 |
| `addEdit(text, ..., readOnly, extraStyle)` | `tk.Entry` / 只读 `tk.Text` | `CreateWindowExW(L"Edit", ...)`，多行时自动加 `ES_MULTILINE | WS_VSCROLL` |
| `addListBox(...)` + `listBoxAdd / Insert / Delete / Clear / Count / Selection / SetSelection` | `tk.Listbox` | `LBS_NOTIFY | LBS_HASSTRINGS | WS_VSCROLL`（演示模式的"存档界面"用） |
| `addCheckBox(text, ..., checked)` + `isChecked / setChecked` | `tk.Checkbutton` + `BooleanVar` | `BS_AUTOCHECKBOX`（设置窗口用） |
| `info / warn / error / confirm` | `messagebox.showinfo / showwarning / showerror / askyesno` | `MessageBoxW` |
| `askInteger(...)` | `simpledialog.askinteger` | 自建的模态小对话框 |
| `askString(...)` | `simpledialog.askstring` | 同一个对话框的字符串模式（演示模式"保存矩阵"用） |

`Style` 结构统一描述字号、粗体、前景色、背景色、对齐方式、字体名：

```cpp
struct Style {
    int      pointSize = 10;
    bool     bold      = false;
    COLORREF fg        = color::kTextDark;
    COLORREF bg        = color::kWindowBg;
    UINT     align     = SS_LEFT;
    const wchar_t* face = L"Microsoft YaHei UI";   // 矩阵单元格用 Arial
};
```

#### 6.8.2 消息循环与"全局键盘"

原程序每个模式都有一句 `master.bind_all('<Key>', self.on_key_press)`——**不管焦点在哪个控件上，按键都能被游戏收到**。Win32 里按键只会送到获得焦点的那个控件，如果焦点落在按钮上，`w/s/a/d` 就全丢了。

解决办法是在消息循环里加一层前置拦截：

```cpp
int runMessageLoop() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // 先给全局键盘回调一次机会
        if (msg.message == WM_KEYDOWN && globalKeyHandler()) {
            const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            wchar_t ch = 0;
            const UINT vk = (UINT)msg.wParam;
            if (vk >= 'A' && vk <= 'Z')      ch = (wchar_t)(vk - 'A' + L'a');
            else if (vk >= '0' && vk <= '9') ch = (wchar_t)vk;
            if (ch != 0 && globalKeyHandler()(ch, ctrl)) continue;   // 已被游戏消费
        }
        HWND root = msg.hwnd ? GetAncestor(msg.hwnd, GA_ROOT) : nullptr;
        if (root && IsDialogMessageW(root, &msg)) continue;          // Tab 导航
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
```

游戏侧注册回调（`gamebase.cpp`）：

```cpp
void GameBase::installKeyHandler() {
    ui::setGlobalKeyHandler([this](wchar_t ch, bool ctrl) -> bool {
        if (GetActiveWindow() != win_->handle()) return false;  // 焦点不在本窗口就不管
        return onKeyPress(ch, ctrl);
    });
    // 全屏时按 Esc 退出全屏（原程序：win.bind('<Escape>', ...)）
    ui::setEscapeHandler([this]() {
        if (win_ && win_->isFullscreen()) win_->setFullscreen(false);
    });
    keyHandlerInstalled_ = true;
}
```

> 那句 `GetActiveWindow()` 判断是一处**有意的改进**：原程序用 `bind_all` 时，在"自定义矩阵"编辑框里输入字母 `w/a/s/d` 会同时触发行变换（`bind_all` 不区分焦点控件）。加了这个判断后，编辑器里可以正常输入。

#### 6.8.3 窗口形态：最大化、全屏、重新排版

v1.7 每个游戏窗口打开后都要**最大化**或**全屏**，这对 C++ 版是全新的要求：窗口尺寸变了，按创建时尺寸算好的像素坐标就全错了。

```cpp
// 对应 tkinter 的 master.state('zoomed')
void Window::maximize() {
    if (!hwnd_) return;
    ShowWindow(hwnd_, SW_SHOWMAXIMIZED);
    syncClientSize();                    // 重新读真实客户区
    onResize(clientW_, clientH_);        // 通知派生类重新排版
    UpdateWindow(hwnd_);
}

// 对应 tkinter 的 attributes('-fullscreen', True)
// Win32 没有内置全屏：记住原样式/位置，改成无边框 WS_POPUP 铺满显示器
void Window::setFullscreen(bool fullscreen) { ... WS_POPUP | WS_VISIBLE ... }
```

三个配套接口：

| 接口 | 作用 |
|---|---|
| `syncClientSize()` | 从真实客户区刷新 `width()` / `height()`。最大化之后客户区远大于创建时请求的尺寸，**不调用它就永远拿不到正确的排版基准** |
| `virtual void onResize(int, int)` | 派生类覆写。`WM_SIZE` 里会自动调用 |
| `setResizeHandler(std::function<void(int,int)>)` | **给不是 `Window` 派生类的对象用**。`GameBase` 恰好属于这种情况（它只持有一个 `Window`），所以走回调而不是虚函数 |

游戏侧只需两行：

```cpp
void GameBase::applyWindowMode() {
    win_->show();
    if (settings_.fullscreen) win_->setFullscreen(true);
    else                      win_->maximize();
    win_->syncClientSize();     // 最大化/全屏后客户区远大于创建时的尺寸
    relayout();                 // 必须重排，否则所有控件都挤在左上角
}
```

```cpp
void GameBase::installResizeHandler() {
    win_->setResizeHandler([this](int, int) { relayout(); });
}
```

> **不这么做会怎样**：窗口被最大化后，客户区从"创建时请求的 600×500"变成了"整个屏幕"，而所有控件仍按 600×500 的坐标摆放——于是整个界面**挤在左上角一小块**，右边和下边全是空白。这个现象在最大化模式下肉眼极其明显，也是 v1.7 移植里必须补上的一层机制。

#### 6.8.4 其它实现细节

- **DPI 缩放（逻辑像素 vs 物理像素）**：`create()` 时读取屏幕 DPI 得到 `dpiScale_`（`GetDeviceCaps(LOGPIXELSX) / 96.0`，且不小于 1.0），`create` / `addLabel` / `addButton` / `addEdit` / `moveControl` 收到的坐标一律是**逻辑像素**，交给系统之前统一经 `scale()` 乘上 `dpiScale_`；`main.cpp` 里调用 `SetProcessDPIAware()` 保证不被系统拉伸模糊。

  > 这套约定有一条容易踩的暗礁：`GetClientRect()` 返回的永远是**物理像素**，而 `width()` / `height()` 的每一个调用方（各模式的居中排版）都把它当**逻辑像素**用，算出的坐标还会再被 `scale()` 乘一遍。于是 `syncClientSize()` 必须先把物理值除回去：
  >
  > ```cpp
  > void Window::syncClientSize() {
  >     RECT rc; ::GetClientRect(hwnd_, &rc);
  >     const int physW = rc.right - rc.left;
  >     const int physH = rc.bottom - rc.top;
  >     // 存进 clientW_/clientH_ 的必须是逻辑像素，与 create() 的入参同一单位
  >     clientW_ = static_cast<int>(physW / dpiScale_ + 0.5);
  >     clientH_ = static_cast<int>(physH / dpiScale_ + 0.5);
  > }
  > ```
  >
  > 早期版本直接把 `physW/physH` 存了进去，等价于"偏移量被乘了两次 DPI"。**在 100% 缩放的屏幕上 `dpiScale_ == 1`，两种写法结果完全相同，所以开发机上看不出任何异常**；一旦换到 125% / 150% 的屏幕再最大化，网格的偏移量被放大 1.25 / 1.5 倍，界面就整体滑向右下角、右下角甚至被推出客户区。同一台机器上 100% 正常只是巧合。

- **`setTestDpiScale(double)`**：测试专用开关。本机 `dpiScale_` 通常正好是 1.0，上面那个"物理值当逻辑值用"的 bug 在 100% 下完全不可见，回归测试只能靠它把系数强行顶到 1.25 / 1.5 / 2.0，再触发一次重排来复现。实现上会同时调用 `onResize` 与 `onResize_`，与真实 `WM_SIZE` 走同一条路径。
- **`WM_SIZE` 转发**：`WM_SIZE` 分支里既要调虚函数 `onResize(w, h)`（给 `Window` 的派生类），也要调 `onResize_` 回调（给 `GameBase` 这类只持有 `Window` 的对象）。只调前者的话，用户拖动边框改变窗口大小时游戏界面不会重排——最大化那次之所以看起来正常，是因为 `applyWindowMode()` 事后又手工补了一次 `relayout()`，掩盖了这个漏洞。
- **字体 / 画刷缓存**：按 `"字体名|字号|粗体"` 和颜色值缓存 `HFONT` / `HBRUSH`，避免每次刷新都创建 GDI 对象（10 阶双矩阵有 200 个单元格）。
- **自绘按钮**：`WM_DRAWITEM` 里填充底色、画边框、居中绘制文字，按下时把底色压暗到 80%。
- **`destroyNow()`**：先 `SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0)` 断开 `this` 指针再 `DestroyWindow`，防止窗口销毁过程中消息回调访问到正在析构的对象。
- **`setQuitOnDestroy(bool)`**：只有启动器窗口销毁时才 `PostQuitMessage`，游戏窗口 / 设置窗口 / 帮助窗口 / 编辑器销毁都不会结束整个程序。
- **静默模式** `setSilentMode(true)`：所有消息框直接返回（`info/warn/error` 空操作、`confirm` 返回 true、`askInteger`/`askString` 返回 false），供自动化测试使用。
- **消息框记录钩子** `setMessageHook(hook)`：测试专用。装上之后 `info/warn/error/confirm` 不再真的弹窗，而是把 `(kind, 正文, 标题)` 交给钩子，于是测试能断言"弹了几次、弹的是什么"。它在 `silentMode` **之前**生效，所以测试可以一边 `setSilentMode(true)` 关掉所有阻塞式弹窗、一边照样记录：

  ```cpp
  std::vector<Msg> msgs;
  ui::setMessageHook([&msgs](const wchar_t* kind, const std::wstring& text,
                             const std::wstring& caption) {
      msgs.push_back(Msg{kind, text, caption});
  });
  // ... 触发交互 ...
  check(msgs.empty(), "打开设置窗口本身不弹任何消息框");
  ui::setMessageHook(nullptr);          // 用完摘掉
  ```

  没有这个钩子，"打开设置窗口不该弹提示"这类**否定断言**就只能靠肉眼看，回归测试也就无从写起（见 [10.3](#103-游戏逻辑测试--408-项) 的"真实 bug（四）"）。
- **`onMessage(msg, wp, lp)`** 虚函数：让派生类能处理自定义消息（启动器用它接收"游戏窗口关闭""通关"通知）。

---

### 6.9 `matrixgrid.h` / `matrixgrid.cpp` —— 矩阵单元格网格

对应原程序里每个模式都要写一遍的那段 tkinter 代码：

```python
for i in range(rows):
    for j in range(cols):
        label = tk.Label(parent, text=fmt(val), width=..., height=...,
                         borderwidth=border, relief=relief, font=...)
        label.grid(row=i, column=j, padx=1, pady=1)
        label.bind('<Button-1>', lambda e, row=i: self.select_row(row))
        if i == current_row:   label.config(bg='lightgreen')
        elif i == last_row:    label.config(bg='lightyellow')
```

**关键设计：单元格只创建一次，刷新时只更新文字与颜色。**

原 Python 每次操作都 `widget.destroy()` 再重建全部单元格。10 阶双矩阵就是 200 个控件，频繁重建会造成明显闪烁。C++ 版改为：

```cpp
void MatrixGrid::create(ui::Window* window, int originX, int originY, int rows, int cols,
                        int cellWidth, int cellHeight, int pointSize,
                        bool showBorder, bool clickable, RowClickHandler onRowClick,
                        int grayColumns = -1);
void MatrixGrid::update(const Matrix& matrix, int currentRow, int lastRow, bool highlight);
void MatrixGrid::destroy();
```

`update()` 内部只做 `setText`（且文字没变就跳过）和 `setColors`，刷新开销从"创建/销毁 n² 个窗口"降到"n² 次 `SetWindowText`"。显示效果与原程序完全一致。

**v1.7 新增的三件事**

| 新增 | 说明 |
|---|---|
| `showBorder` 参数 | 对应 `settings["show_border"]`，决定单元格是否带 `WS_BORDER`（原程序的 `borderwidth` / `relief='solid'`） |
| 任意 m×n | `create(rows, cols, ...)` 不再假定方阵 |
| `grayColumns` 参数 | 演示模式里列下标 ≥ `min(rows, cols)` 的"额外列"，用浅灰底 `#f0f0f0` 绘制。**hightlight 的顺序必须与原程序一致**：先取灰底、再判当前行/上一次行，这样被选中的行会**整行**（含灰列）变绿/变黄 |

字号沿用原 `common.get_cell_size(n)` 里的那半句：

```cpp
inline int matrixCellFontSize(int n) {
    const int size = 14 - n / 2;         // 原：font_size = max(10, 14 - n // 2)
    return size > 10 ? size : 10;
}
```

颜色常量：

```cpp
namespace matrixcolor {
const COLORREF kNormal  = RGB(255, 255, 255);   // 普通单元格
const COLORREF kCurrent = RGB(144, 238, 144);   // lightgreen：当前选中行
const COLORREF kLast    = RGB(255, 255, 224);   // lightyellow：上一次选中的行
}
```

---

### 6.10 `gamebase.h` / `gamebase.cpp` —— 行变换游戏基类

**对应 v1.7 `common.py` 里的 `class GameBase`。** 在 v1.4 里，三个 `matrix1/2/3.py` 各有约 200 行逐字重复的代码；v1.7 的原程序把它抽成了 `common.GameBase`，C++ 版因此也有一份同名的基类（第一阶段的 C++ 版里它叫 `RowOpGame`）。

#### 6.10.1 v1.4 → v1.7 的变化

| 变化 | 说明 |
|---|---|
| 阶数上限 15 → **10** | 构造函数里 `n_(n < 10 ? n : 10)`，对应原 `self.n = min(n, 10)` |
| 新增 `settings` | `GameSettings{fullscreen, showBorder}` 由外部（启动器）传入 |
| 帮助改为统一模块 | `help::Mode helpMode_` + `help::show(...)`，不再各写一份 |
| `Ctrl+0` 选第 10 行 | `if (key == L'0' && n_ >= 10) selectRow(9, false);` |
| 操作步骤改为结构化记录 | `logStep(kind, factor, row, other)`，编号在显示时动态计算 |
| 窗口最大化 / 全屏 | `applyWindowMode()` + `installResizeHandler()` + `relayout()` |

相对 v1.4 的 C++ 版仍然保留 `boards_` 抽象：把"要同步施加行变换的矩阵"统一成一张列表（化简/复原 1 张，求逆 2 张），于是撤销/重做、a/d 连击、六种行变换、选行逻辑只需要一份实现。

#### 6.10.2 核心抽象：`boards_`

| 模式 | `boards_` 内容 |
|---|---|
| 化简 | `{ 当前矩阵 }` |
| 复原 | `{ 当前矩阵 }`（目标矩阵是参照物，放在派生类的 `target_` 里） |
| 求逆 | `{ 左矩阵, 右矩阵 }` |
| 演示 | 不走基类（见 [6.14](#614-game_mode4h--cpp--演示模式)） |

于是"对左右矩阵同时施加同一操作"（原 `demo_mode` / `inverse_mode` 里的 `apply_to_matrix`）就变成了：

```cpp
void GameBase::applyOp(Op op, int a, int b, const Expr& factor) {
    for (Matrix& mat : boards_) {
        switch (op) {
        case Op::SwapRows: swapRows(mat, a, b);       break;
        case Op::Add:      rowAdd(mat, a, b, factor); break;
        case Op::Sub:      rowSub(mat, a, b, factor); break;
        case Op::Scale:    rowScale(mat, a, factor);  break;
        case Op::Divide:   rowDivide(mat, a, factor); break;
        case Op::Negate:   rowNegate(mat, a);         break;
        }
    }
}
```

**撤销栈也因此只需要一份实现**：历史栈直接存 `boards_` 的快照（`vector<Matrix>` 拷贝即深拷贝），一行搞定原程序里的 `copy.deepcopy`：

```cpp
void GameBase::saveState() {
    history_.push_back(boards_);
    redoStack_.clear();
    if (history_.size() > 100) history_.erase(history_.begin());  // 原：pop(0)
}
```

#### 6.10.3 状态字段与 Python 属性的对应

| C++ | Python | 说明 |
|---|---|---|
| `n_` | `self.n` | 矩阵阶数（已夹到 ≤ 10） |
| `settings_` | `self.settings` | `GameSettings` |
| `helpMode_` | `self.help_mode` | 帮助文本种类 |
| `currentRow_` | `self.current_row` | 当前行；`kNoRow = -1` 代替 Python 的 `None` |
| `lastRow_` | `self.last_row` | 上一次选中的行 |
| `history_` / `redoStack_` | `self.history` / `self.redo_stack` | 撤销 / 重做栈，上限 100 |
| `lastOpType_` | `self.last_op_type` | `L'a'` / `L'd'` / `0`（表示 None） |
| `lastOpFactor_` | `self.last_op_factor` | 连击因子 |
| `lastOpRow_` | `self.last_op_row` | 连击所在行 |

#### 6.10.4 子类接口

```cpp
virtual void refreshDisplayImpl() = 0;   // 重画矩阵（对应 refresh_display）
virtual bool checkWin() = 0;             // 通关检测（内部负责弹窗）

// 子类可覆写：记录一次行变换
//   kind      : L"swap" / L"divide" / L"multiply" / L"negate" / L"add" / L"subtract"
//   factor    : 乘除因子（其它操作为 0）
//   row/other : 1 起始的行号
virtual void logStep(const wchar_t* kind, int factor, int row, int other) {}

// 这三个是虚函数：求逆模式的操作步骤列表也要随撤销/重做一起回退
virtual void saveState();
virtual void undo();
virtual void redo();

// 客户区尺寸变化后重建控件位置（子类覆写）；构造未完成时会被忽略
virtual void relayout() {}
```

#### 6.10.5 一次操作的收尾：`finishOperation()`

原程序每个操作方法末尾都是 `self.refresh_display(); self.check_win()`。C++ 里统一成：

```cpp
void GameBase::finishOperation() {
    refreshDisplayImpl();
    if (checkWin()) {
        if (winHook_) {
            // winHook_ 会销毁本对象，调用后不得再访问任何成员
            winHook_();
        }
    }
}
```

`winHook_` 就是原程序对 `check_win` 做猴子补丁的等价物——启动器设置这个回调，通关时推进进度并开下一关。

> **生命周期注意**：回调有可能会销毁当前游戏对象。因此 `finishOperation()` 必须是每个操作方法的**最后一句**，且 `winHook_` 内部只 `PostMessage` 而**不直接销毁对象**（详见 [7.6](#76-通关回调与对象生命周期)）。

---

### 6.11 `game_mode1.h` / `.cpp` —— 化简模式

对应 `simplify_mode.py` 的 `SimplifyGame`，是最简单的一个模式。

| 项目 | 值 |
|---|---|
| 窗口标题 | `化简模式 - {n}阶矩阵化为单位矩阵` |
| 窗口尺寸 | `max(450, n×80 + 60) × max(450, n×45 + 140)` |
| 单元格 | 80×45 像素，字号 `matrixCellFontSize(n)` = `max(10, 14 − n/2)` |
| 按钮 | 左上角 `↺`（重新出题）、右上角 `?`、右下角 `返回主界面` |
| 通关条件 | `isIdentity(boards_[0])` → 弹窗 `恭喜！{n}阶矩阵已化为单位矩阵。` |

`boards_` 只有一块矩阵；`newGame()` 对应原 `new_game()`：重新生成可逆矩阵、清空选中与历史、刷新显示；`resetLevel()` 对应 `reset_level()`（`↺` 按钮）。

**"练习"按钮也走这个类**：`SimplifyGame(n, settings, practice)` 的第三个参数对应原 `simplify_mode.SimplifyGame(..., practice=True)`——练习模式通关后只关窗口，不推进进度（由启动器把 `winHook_` 指向 `WM_LAG_GAME_CLOSED` 而不是 `WM_LAG_WIN_MODE1`）。

---

### 6.12 `game_mode2.h` / `.cpp` —— 复原模式

对应 `restore_mode.py` 的 `RestoreGame`。

| 项目 | 值 |
|---|---|
| 窗口标题 | `复原模式 - {n}阶矩阵恢复目标矩阵` |
| 窗口尺寸 | `max(600, n×50×2 + 250) × max(500, n×40 + 180)`，再与"屏幕尺寸 − 50"取小 |
| 单元格 | 50×40 像素，字号 `matrixCellFontSize(n)` |
| 布局 | 左右两栏**紧挨着水平居中**：左栏目标矩阵、右栏当前矩阵，各自上方一个 `↺` |
| 通关条件 | `matricesEqual(boards_[0], target_)` → 弹窗 `恭喜！{n}阶矩阵已复原为目标矩阵。` |

**与另两个基类模式不同的一点**：多出一个独立的目标矩阵和"避免连续两次出同一题"的逻辑：

```cpp
Matrix target_;          // 原 self.target_matrix
Matrix lastTarget_;      // 原 self.last_target_matrix
bool   hasLastTarget_ = false;

void RestoreGame::newGame() {
    for (;;) {
        Matrix candidate = generateInvertibleMatrix(n_);
        if (!hasLastTarget_ || !matricesEqual(candidate, lastTarget_)) {
            target_ = candidate; lastTarget_ = candidate; hasLastTarget_ = true;
            break;
        }
    }
    boards_[0] = Matrix::identity(n_);   // 当前矩阵重置为单位阵
    ...
}
```

两个 `↺` 分别调用 `resetTarget()`（重新随机目标矩阵，且保证与当前目标不同）和 `resetCurrent()`（当前矩阵恢复为单位阵并清空历史）。

> 目标矩阵**不参与行变换**，所以它不在 `boards_` 里；刷新时以 `highlight = false` 绘制，也不绑定点击事件。

#### 6.12.1 双栏定位公式（复原 / 求逆模式共用）

原 Python 是 `left_frame.pack(side='left', padx=20)` 与 `right_frame.pack(side='left', padx=20)`，外层容器再 `place(relx=0.5, rely=0.5, anchor='center')`：两栏**彼此紧挨**，整块内容落在窗口正中。C++ 版按同一几何关系直接算坐标：

```cpp
const int gridW   = n_ * kCellWidthPx;    // 单栏宽度
const int kGap    = 40;                   // 两栏之间：padx(20) + padx(20)
const int kMargin = 20;                   // 容器两侧各留一个 padx
const int totalW  = 2 * gridW + kGap + 2 * kMargin;
int leftX = (w - totalW) / 2 + kMargin;
if (leftX < 4) leftX = 4;                 // 极小窗口兜底
const int rightX = leftX + gridW + kGap;
```

> **为什么不能用四分点**：早期版本写的是 `leftX = (w/2 - gridW)/2`、`rightX = w/2 + (w/2 - gridW)/2`，也就是把两栏分别摆在窗口的左右四分点。窗口小的时候两种写法差别不大，但 v1.7 的窗口一启动就最大化，两栏会被甩到屏幕的左右两侧、中间空出一大片，"全屏界面"的观感与原程序完全不同——这正是需求方反馈"全屏界面不对劲"的第二个原因（第一个是高 DPI 下偏移量被重复缩放，见 §6.8.4）。
>
> 回归测试 `testTwoColumnLayout()` 对复原、求逆两个模式分别断言：两栏各有 `n²` 个单元格、两栏间隙落在 30–50 像素、且 `(左栏最左 + 右栏最右) / 2` 落在客户区中心 ±4 像素。

---

### 6.13 `game_mode3.h` / `.cpp` —— 求逆模式

对应 `inverse_mode.py` 的 `InverseGame`，是功能最全的一个基类子类。

#### 6.13.1 `InverseGame`

| 项目 | 值 |
|---|---|
| 窗口标题 | `求逆模式 - {n}阶矩阵求逆` |
| 尺寸 | 与复原模式相同的双矩阵公式 |
| 布局 | 左矩阵（只显示）+ 下方 `自定义矩阵` / `随机矩阵` 两个按钮；右矩阵（可点击选行）+ 下方 `重置` 按钮 |
| `boards_` | `{ 左矩阵, 右矩阵 }` —— **两块都参与行变换** |

**v1.4 → v1.7 的三处变化**

1. **左侧初始是随机可逆矩阵**，不再是单位阵：

   ```cpp
   InverseGame::InverseGame(int n, const GameSettings& settings)
       : GameBase(makeWindow(n), n, settings, help::Mode::Inverse) {
       boards_.resize(2);
       ...
       randomMatrix(true);      // 原 after_init 里 self.random_matrix(init=True)
       applyWindowMode();
   }

   void InverseGame::randomMatrix(bool init) {
       Matrix newLeft = generateInvertibleMatrix(n_);
       left()  = newLeft;
       right() = Matrix::identity(n_);
       ... 清空选中 / 历史 / 连击 / 操作记录 ...
       defaultLeft_ = newLeft;   // 之后"重置"就回到这个矩阵
       refreshDisplayImpl();
       win_->info(L"已生成随机可逆矩阵。", L"提示");
   }
   ```

   > 那句 `showinfo` 在原程序里位于两个分支之外，因此**初始化时也会弹一次**"已生成随机可逆矩阵。"。这是 v1.7 的既有行为，C++ 版原样保留。

2. **新增 `随机矩阵` 按钮**，调用 `randomMatrix(false)`；原来的"重置"按钮改为 `resetToCustom()`（回到 `defaultLeft_` 并清空历史与操作记录）。

3. **左侧矩阵支持符号表达式**（如 `2*a+1`），靠 `expr.h` 的精确有理函数实现；编辑器里不可逆会提示"矩阵不可逆，请重新输入"。

#### 6.13.2 结构化步骤记录

v1.4 是把 `"第 N 步：..."` 直接拼成字符串存进列表，撤销之后编号就错位了。v1.7 改成**结构化记录 + 显示时动态编号**：

```cpp
// 一条结构化操作记录（对应 v1.7 的 operations 列表里的 dict）
struct InverseStep {
    enum class Kind { Swap, Divide, Multiply, Negate, Add, Subtract };
    Kind kind = Kind::Swap;
    int  factor = 0;        // 乘除因子
    int  row    = 0;        // 1 起始行号
    int  other  = 0;        // 另一行（swap / add / subtract）
};

void InverseGame::logStep(const wchar_t* kind, int factor, int row, int other) {
    InverseStep step;  step.factor = factor;  step.row = row;  step.other = other;
    const std::wstring type(kind);
    if      (type == L"swap")     step.kind = InverseStep::Kind::Swap;
    else if (type == L"divide")   step.kind = InverseStep::Kind::Divide;
    ...  else return;
    operations_.push_back(step);
}

// 对应 format_operations()：显示时才算出"第 i 步"
void InverseGame::formatOperations(std::wstring& out) const {
    if (operations_.empty()) { out = L"无操作"; return; }
    for (std::size_t i = 0; i < operations_.size(); ++i) {
        out += L"第 " + toWString(static_cast<int>(i) + 1) + L" 步：";
        switch (operations_[i].kind) {
        case InverseStep::Kind::Swap:
            out += L"交换行 " + toWString(step.row) + L" 与 " + toWString(step.other);  break;
        case InverseStep::Kind::Divide:
            out += L"行 " + toWString(step.row) + L" 除以 " + toWString(step.factor);   break;
        ... 
        }
    }
}
```

| 操作 | 传入的 `logStep` | 显示出来的文字 |
|---|---|---|
| `a` | `logStep(L"divide", factor, currentRow_+1, 0)` | `第 1 步：行 3 除以 2` |
| `w` | `logStep(L"swap", 0, currentRow_+1, currentRow_+2)` | `第 2 步：交换行 2 与 3` |
| `s` | `logStep(L"swap", 0, currentRow_, currentRow_+1)` | `第 3 步：交换行 3 与 4` |
| `q` | `logStep(L"subtract", 0, currentRow_+1, lastRow_+1)` | `第 4 步：行 2 减去行 1` |

（注意 `s` 用的是自增后的行号、`w` 用的是自减后的行号——这是原程序的既有特征，见 [11.1](#111-刻意保持不变的原程序特征)。）

#### 6.13.3 撤销 / 重做必须一起回退步骤列表

v1.7 的历史快照是 `(left, right, deepcopy(operations))`；如果只回退矩阵、不回退步骤列表，撤销一步之后列表里仍留着后面那几步。因此 `InverseGame` 覆写了三个虚函数，额外维护一份**严格同步**的步骤栈：

```cpp
void InverseGame::saveState() {
    GameBase::saveState();                    // 压 boards_、清空 redoStack_、限长 100
    operationsHistory_.push_back(operations_);
    operationsRedo_.clear();
    if (operationsHistory_.size() > 100) operationsHistory_.erase(operationsHistory_.begin());
}

void InverseGame::undo() {
    if (history_.empty()) return;
    operationsRedo_.push_back(operations_);       // 先让步骤栈与矩阵栈同步
    operations_ = operationsHistory_.back();
    operationsHistory_.pop_back();
    GameBase::undo();                             // 再做矩阵侧的回退
}
```

> 这正是测试抓出的两个真实 bug 之一（见 [10.3](#103-游戏逻辑测试--408-项)）。

**通关信息**把操作步骤和右矩阵（也就是逆矩阵）一并列出：

```cpp
bool InverseGame::checkWin() {
    if (!isIdentity(left())) return false;
    // opText = formatOperations()；空则 "无操作"
    // invText = 右矩阵每行用两个空格连接
    const std::wstring message =
        L"左侧矩阵已化为单位阵！\n\n操作步骤：\n" + opText +
        L"\n\n右侧矩阵即为原矩阵的逆矩阵：\n" + invText;
    win_->info(message, L"胜利");
    return true;
}
```

#### 6.13.4 `MatrixEditor` —— 自定义矩阵编辑窗口

对应 `customize_matrix()` 里的 `Toplevel` + n×n 个 `tk.Entry` + `保存` 按钮。

```cpp
class MatrixEditor : public ui::Window {
public:
    using SaveHandler = std::function<void(const Matrix&)>;
    MatrixEditor(int n, const Matrix& initial, SaveHandler onSave);
private:
    void submit();
    std::vector<std::vector<HWND>> entries_;
};
```

窗口标题就是提示：`自定义矩阵（支持符号: a, b, x, y 等）`。`submit()` 对应用户点的"保存"：

1. 逐个读取输入框，用 `Expr::tryParse` 解析（支持 `3`、`-3/4`、`2*a+1`）；任一格非法 → 弹 `输入无效: …` 并**把焦点移回该格**、全选内容；
2. 全部解析成功后调用 `isInvertible()`，不可逆 → 弹 `矩阵不可逆，请重新输入`；
3. 通过则回调 `onSave`（写入 `defaultLeft_` 并 `resetToCustom()`）后关闭窗口。

#### 6.13.5 `startCustomGame()` —— 询问阶数并开局

对应 `inverse_mode.start_custom_game(main_window, settings)`：

```cpp
std::unique_ptr<InverseGame> startCustomGame(const GameSettings& settings) {
    int n = 0;
    if (!ui::Window::askInteger(L"阶数", L"请输入矩阵阶数 (1~10):", 1, 10, n)) {
        return nullptr;          // 用户取消
    }
    return std::unique_ptr<InverseGame>(new InverseGame(n, settings));
}
```

取消时返回 `nullptr`，由启动器负责恢复主窗口（对应原文 `main_window.deiconify()`）。

---

### 6.14 `game_mode4.h` / `.cpp` —— 演示模式

**v1.7 全新的第四个模式**，对应 `demo_mode.py` 的 `DemoGame`（原文件 24 KB，是五个模式文件里最大的）。C++ 侧 `game_mode4.cpp` 970 行，也是 `src/` 里最长的实现文件。

#### 6.14.1 它为什么**不**继承 `GameBase`

原程序里 `DemoGame` **不是** `common.GameBase` 的派生类，它把键盘处理、历史记录、a/d 连击又抄了一份。原因是需求差异太大：

| | 三个基类模式 | 演示模式 |
|---|---|---|
| 矩阵形状 | n×n 方阵 | **任意 m×n**（1~10 行 × 1~10 列） |
| 通关条件 | 有（单位阵 / 目标矩阵 / 单位阵） | **没有** |
| 历史快照 | `boards_` 列表 | 单张矩阵 |
| `boards_` 抽象 | 有意义（求逆是两块） | 只有一块，抽象无收益 |
| 额外功能 | — | 自定义 / 保存 / 存档界面 |

C++ 版保持了同样的结构：`DemoGame` 自己实现那套状态机，不继承 `GameBase`。**好处是逻辑能与原文件一行一行对照；代价是 `GameBase` 里那些公共代码无法复用**——这是一处"为了可对照性而牺牲一点复用"的自觉取舍。

#### 6.14.2 `DemoGame`

| 项目 | 值 |
|---|---|
| 窗口标题 | `演示模式 - {rows}×{cols} 矩阵` |
| 窗口尺寸 | `max(500, cols×50 + 200) × max(400, rows×40 + 150)`，再与屏幕尺寸取小 |
| 单元格 | 48×36 像素，字号随 `rows`/`cols` 调整 |
| 按钮 | 矩阵下方居中一排三个：`自定义矩阵` / `保存矩阵` / `存档界面`（底色 `#e0e0e0`）；右上角 `?`；右下角 `返回主界面` |
| 通关条件 | **无**（`checkWin` 不存在） |

```cpp
class DemoGame {
public:
    DemoGame(int rows, int cols, const GameSettings& settings);
    bool onKeyPress(wchar_t key, bool ctrl);

    void newRandomMatrix();                       // 原 new_random_matrix
    bool loadMatrix(const Matrix& mat);           // 原 load_matrix
    void customizeMatrix();                       // 原 customize_matrix + editor
    void saveMatrix();                            // 原 save_matrix
    void saveMatrixToFile(const std::wstring&);   // 原 save_matrix_to_file
    void openArchive();                           // 原 open_archive
    void selectRow(int rowIndex, bool fromMouse = true);
    void undo();  void redo();  void resetAdRecord();
    ...
};
```

**非方阵的关键约定**：

```cpp
active_cols_ = std::min(rows_, cols_);        // 原：每次 refresh_display 都重算

// 原 refresh_display()：
//     bg_color = '#f0f0f0' if j >= self.active_cols else 'white'
//     if   i == self.current_row: label.config(bg='lightgreen')
//     elif i == self.last_row:    label.config(bg='lightyellow')
grid_.update(matrix_, currentRow_, lastRow_, true);
```

列下标 ≥ `active_cols` 的列是"额外列"，用浅灰底 `#f0f0f0` 绘制；被选中的行**整行**（含灰列）高亮成绿/黄——**顺序必须是"先取灰底、后判高亮"**，与原程序一致。

`startDemoMode()` 对应 `demo_mode.start_demo_mode()`：先问行数（标题"行数"），再问列数（标题"列数"），任一取消返回 `nullptr`；**列数大于行数时先提示一句**：

```
列数({cols})大于行数({rows})，行变换仅对前{rows}列方阵部分有意义。
其余列会跟随变化，但以灰色显示。
```

这是原程序里唯一说明"灰列含义"的地方，因此原样保留（用 `MessageBoxW`，静默模式下自动跳过——此时游戏窗口还没建立，拿不到 `ui::Window`）。

#### 6.14.3 `DemoMatrixEditor` —— 支持任意 m×n 的编辑器

求逆模式已经有一个 `MatrixEditor`（管 n×n 方阵、要求可逆）；演示模式要支持任意 m×n 且**不检查可逆性**（演示模式的矩阵可以是奇异的），因此是独立的一份实现：

```cpp
class DemoMatrixEditor : public ui::Window {
public:
    DemoMatrixEditor(int rows, int cols, const Matrix& initial, SaveHandler onSaved);
    bool hasEntries() const;
    HWND entryAt(int row, int col) const;
    void submitForTest() { submit(); }        // 供无界面测试驱动
private:
    void submit();
};
```

`submit()` 与求逆版的关键差别是"**先把整张矩阵解析完再赋值**"：任何一个格子出错，`matrix_` 保持不变。

#### 6.14.4 `saved_matrices.json`：存档格式

对应 `save_matrix_to_file()` 的最后一步 `json.dump(data, f, ensure_ascii=False, indent=2)`：

```cpp
bool DemoGame::writeArchive() {
    json::Value root = json::Value::array();
    for (const json::Value& item : archiveRows_) root.push_back(item);
    return writeWholeFile(savePath_, root.dumpIndented(2));   // 中文原样输出
}
```

存档结构是一个数组，每项形如：

```json
[
  {
    "name": "demo_non_square",
    "rows": 3,
    "cols": 5,
    "matrix": [
      ["1", "2", "3", "4", "5"],
      ["-1/2", "0", "7", "-8", "9"],
      ["2*a + 1", "-b/3", "0", "1", "-1"]
    ]
  }
]
```

**元素一律存字符串**，就是 `Expr::toString()` 的输出（`"2*a + 1"`、`"-1/2"`），加载时再 `Expr::tryParse` 回来。这样符号表达式也能无损往返。

`saveMatrixToFile()` 的覆盖逻辑也照搬原文：先 `loadArchive()`（文件不存在/损坏时等同于空列表），同名条目先 `askOverwrite`（对应 `messagebox.askyesno`）再改 `rows` / `cols` / `matrix` 三个字段（**其余键保持不动**）；没有同名条目就追加。

#### 6.14.5 `ArchiveWindow` —— 存档管理窗口

对应 `open_archive()` 里的 `Toplevel`：500×400、`Listbox` + 四个按钮。

```cpp
class ArchiveWindow : public ui::Window {
public:
    explicit ArchiveWindow(DemoGame* game);
    HWND listBox() const;
private:
    void buildList();  void renameSelected();  void deleteSelected();  void loadSelected();
    DemoGame* game_ = nullptr;
    HWND list_ = nullptr;
};
```

| 按钮 | 行为 | Python 对应 |
|---|---|---|
| `重命名` | 未选中 → 警告；否则 `askString` 预填旧名，`strip()` 后非空才改名，空则警告"名称不能为空"；改完更新列表项并写回文件 | `rename_matrix()` |
| `删除` | 未选中 → 警告；否则 `confirm("确定要删除矩阵 '{name}' 吗？")` 后删除并写回 | `delete_matrix()` |
| `加载` | 未选中 → 警告；尺寸不符 → 错误弹窗提示当前窗口为 `{rows}×{cols}`；否则逐个 `parse_expr` 后 `loadMatrix()` | `load_matrix()` |
| `关闭` | 关窗 | — |

列表项文案 `"{name}  ({rows}×{cols})"` 与原文一字不差。窗口只负责显示与回调，**数据仍由 `DemoGame` 持有**（`archiveRows_`）——原程序里这三个动作是 Toplevel 内部的闭包，直接修改外层函数的 `items` 列表；C++ 里必须把"改内存 + 写文件"显式拆成 `renameArchiveRow` / `removeArchiveRow` / `writeArchive` 三个公开方法。

---

### 6.15 `launcher.h` / `launcher.cpp` —— 模式选择启动器

对应 `main.py` 的 `GameLauncher`，本工程里它自己就是一个 `ui::Window` 派生类。

#### 6.15.1 界面布局

原程序用 tkinter 的 `place(relx=0.5, rely=0.5, anchor='center')` + `pack` 做垂直居中自动布局，C++ 里换算成手工像素坐标，**并且在每次客户区变化时重新居中**：

```cpp
void GameLauncher::buildUi() {
    const int w = width();
    const int h = height();
    const int contentW = 470;
    const int left = (w - contentW) / 2;
    int y = (h - 430) / 2;             // 整体垂直居中
    if (y < 16) y = 16;
    ...
}
```

窗口创建尺寸 `900×640`，但 `start()` 里立刻 `maximize()`（对应 `maximize_main_window()` → `master.state('zoomed')`），所以真正生效的是最大化之后的客户区。

| 控件 | 尺寸 | 底色 | 说明 |
|---|---|---|---|
| `选择游戏模式` | 整宽 × 40 | – | Arial 18 加粗居中 |
| `↺`（化简） | 44×34 | `#ffcccc` | 重置化简模式进度 |
| 化简模式按钮 | 310×34 | `#a8e6cf` | 启动化简模式，文字见下 |
| `练习`（化简） | 88×34 | `#ffff99` | 只问阶数、不计进度 |
| `↺`（复原） | 44×34 | `#ffcccc` | 重置复原模式进度 |
| 复原模式按钮 | 310×34 | `#ffd3b5` | 启动复原模式 |
| `练习`（复原） | 88×34 | `#ffff99` | 同上 |
| `求逆模式 (自定义矩阵, 1~10阶)` | 470×34 | `#b5d8ff` | 启动求逆模式 |
| `演示模式 (自由矩阵)` | 470×34 | `#c0e0ff` | 启动演示模式 |
| `重置所有进度` | 160×30 | `#ffcccc` | 两个进度一起归零（设置项保留） |
| 一行说明文字 | ≤ 820 宽 | – | `化简：随机矩阵→单位矩阵 \| 复原：… \| 求逆：… \| 演示：…` |
| `⚙️` / `?` | 40×34 | 白 | 右上角，设置 / 帮助 |
| `作者: hhjjyy  \|  版本: 1.7` | 整宽 × 24 | – | 底部居中 |

按钮文字由 `refreshMode1Label()` / `refreshMode2Label()` 统一生成，格式字符串与原程序一字不差：

```cpp
setText(mode1Btn_, L"化简模式 (1-18关) 当前进度: " + toWString(progress_.mode1) + L"/18");
setText(mode2Btn_, L"复原模式 (1-18关) 当前进度: " + toWString(progress_.mode2) + L"/18");
```

> **v1.4 → v1.7 的一个语义变化**：v1.4 的复原模式进度内部存**绝对值 31–60**，界面显示时才减 30；v1.7 改成两个模式都是 `1–18`，**不再有 31–60 这套编码**，`mode2` 直接就是关卡号。见 [11.1](#111-刻意保持不变的原程序特征)。

#### 6.15.2 关卡推进

```cpp
// 关卡号 -> 阶数：第 1、2 关是 2 阶，第 3、4 关是 3 阶 …… 上限 10 阶
int orderForPass(int pass) {
    int n = 2 + (pass - 1) / 2;
    if (n > 10) n = 10;
    return n;
}

void GameLauncher::startMode1(int currentPass) {
    if (currentPass < 0) currentPass = progress_.mode1;
    if (currentPass > kMODE1_MAX) {
        returnToLauncher();
        info(L"已完成所有化简关卡！", L"恭喜");
        return;
    }
    hide();                                     // 原：self.master.withdraw()
    pendingPass_ = currentPass;
    adoptGame(std::unique_ptr<GameBase>(
                  new SimplifyGame(orderForPass(currentPass), progress_.settings, false)),
              WM_LAG_WIN_MODE1);
}
```

阶数公式 `n = 2 + (已通关次数 − 1) / 2`、上限 10 与原程序一致（第 1、2 关都是 2 阶，第 3、4 关是 3 阶……第 17、18 关是 10 阶）。

`adoptGame()` 是四个模式共用的"接管"函数：

```cpp
void GameLauncher::adoptGame(std::unique_ptr<GameBase> game, unsigned int winMessage) {
    game_ = std::move(game);
    ui::Window* window = game_->window();
    window->setOnClose([this]() { PostMessageW(handle(), WM_LAG_GAME_CLOSED, 0, 0); });

    if (winMessage == 0) {          // 练习 / 无关卡模式：通关直接关窗
        game_->setWinHook([this]() { PostMessageW(handle(), WM_LAG_GAME_CLOSED, 0, 0); });
    } else {                        // 正式关卡：通关后投递消息，由启动器推进进度
        const UINT message = winMessage;
        game_->setWinHook([this, message]() { PostMessageW(handle(), message, 0, 0); });
    }
    window->bringToFront();
}
```

演示模式不是 `GameBase` 派生类，因此启动器**单独持有**一个 `std::unique_ptr<DemoGame> demoGame_`，`startMode4()` 手工接上关闭回调。

#### 6.15.3 设置窗口

对应 `open_settings()`：一个 340×230 的小窗口，两个 `tk.Checkbutton` 的等价物 + `保存` 按钮。

```cpp
fullscreenBox_ = addCheckBox(L"打开游戏时全屏显示", 24, 28, 292, 28, current.fullscreen, style);
borderBox_     = addCheckBox(L"显示数字单元格边框", 24, 66, 292, 28, current.showBorder, style);
```

保存时写回 `progress_.settings` 并 `store_.save(progress_)`。提示语"设置已生效，下次打开游戏窗口将应用新设置。"也与原程序一致——设置只在**打开游戏窗口时**读取。

```cpp
void GameLauncher::openSettings() {
    SettingsWindow* window = new SettingsWindow(
        progress_.settings, [this](const GameSettings& updated) {
            progress_.settings = updated;
            store_.save(progress_);
            // 对应 Python 里 save_settings() 内部的 showinfo
            info(L"设置已生效，下次打开游戏窗口将应用新设置。", L"设置已保存");
        });
    window->setOnClose([window]() { window->destroyNow(); });
    window->show();
    window->bringToFront();
}
```

注意 `info(...)` **必须待在"保存"的回调里**。它对应的是原程序 `save_settings()` 函数体内部的

```python
messagebox.showinfo("设置已保存", "设置已生效，下次打开游戏窗口将应用新设置。")
settings_window.destroy()
```

一旦把它写成 `openSettings()` 的最后一条语句（也就是"打开窗口"这条路径上），
设置窗口就会**一打开就弹提示，什么也没点也弹**。这是一个真实发生过的移植错误，
现已由 `testSettingsDialogNoSpuriousPopup()` 这条回归测试钉死（走真实用户路径：
点 ⚙️ → 断言不弹 → 点 保存 → 断言恰好弹一次）。

#### 6.15.4 异步消息与窗口生命周期

原程序在 `check_win` 里直接 `destroy()` 游戏窗口，再用 `master.after(10, ...)` 延迟开下一关。C++ 里如果照抄"在自己的调用栈里销毁自己"，会踩到 use-after-free。因此全部改成 **`PostMessage` 异步通知**：

```cpp
const UINT WM_LAG_GAME_CLOSED = WM_APP + 1;   // 游戏窗口被关闭
const UINT WM_LAG_WIN_MODE1   = WM_APP + 2;   // 化简模式通关
const UINT WM_LAG_WIN_MODE2   = WM_APP + 3;   // 复原模式通关
```

处理逻辑（`onMessage`）：

```cpp
case WM_LAG_WIN_MODE1: {
    const int newTotal = pendingPass_ + 1;
    updateMode1Progress(newTotal);     // 进度 +1、写存档、刷新按钮文字
    closeGameWindow();                 // 拆掉旧窗口与旧游戏对象
    if (newTotal <= kMODE1_MAX) startMode1(newTotal);
    else { returnToLauncher(); info(L"已完成所有化简关卡！", L"恭喜"); }
    return true;
}
```

`closeGameWindow()` 的顺序很关键（并且要先处理演示模式那个单独的持有者）：

```cpp
void GameLauncher::closeGameWindow() {
    if (demoGame_) {
        ui::Window* window = demoGame_->window();
        if (window) { window->setOnClose(nullptr); window->destroyNow(); }
        demoGame_.reset();
    }
    if (!game_) return;
    ui::Window* window = game_->window();
    if (window) {
        window->setOnClose(nullptr);   // 先摘掉回调，避免递归
        window->destroyNow();          // 立即销毁窗口句柄
    }
    game_.reset();                     // 再销毁游戏对象（析构里解除全局键盘绑定）
}
```

`returnToLauncher()` 只有两句：`bringToFront()` + `maximize()`，对应原文的 `self.master.deiconify()` + `maximize_main_window()`。

---

### 6.16 `main.cpp` —— 程序入口

```cpp
int runApplication() {
    SetProcessDPIAware();              // 按物理像素布局，避免高 DPI 下模糊

    lag::GameLauncher launcher;
    if (!launcher.start()) { MessageBoxW(nullptr, L"窗口创建失败。", L"错误", MB_OK | MB_ICONERROR); return 1; }

    if (wcsstr(GetCommandLineW(), L"--smoke")) { ... }   // 冒烟测试开关
    return lag::ui::runMessageLoop();                    // 原：root.mainloop()
}

#if defined(LAG_CONSOLE_ENTRY)
int main() { return runApplication(); }                  // 控制台子系统（便于调试/自动化）
#else
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) { return runApplication(); }
#endif
```

两个编译开关：

- 默认编译为 **GUI 子系统**（`-mwindows -municode`，入口 `wWinMain`），双击运行时不弹黑框；
- 加 `-DLAG_CONSOLE_ENTRY` 编译为**控制台子系统**（入口 `main`），保留标准输出，便于调试与编写自动化脚本；
- 运行时加 `--smoke[=毫秒]` 参数，只泵一段时间的消息就退出——用于在无人值守的环境里验证"窗口与全部控件能正常创建并绘制"。

---

## 7. 关键算法与数据结构

### 7.1 精确有理数

- **数据结构**：两个 `long long`（`num_` / `den_`）+ 三条不变式。
- **时间复杂度**：每次四则运算一次 `gcd`（欧几里得算法），`O(log n)`。
- **为什么能保证通关判定正确**：任何时刻对象都是规范形式，`==` 即分子分母逐一比较；行变换只做加、减、乘、除，有理数域对这些运算封闭，因此**只要玩家真的把矩阵化简成了单位阵，判定一定成立**，不会有浮点误差导致的"看起来对了但判不出来"。

### 7.2 精确符号表达式（有理函数）

- **数据结构**：`Polynomial = map<Monomial, Fraction>`，`Monomial = map<string, int>`；`Expr = 分子 / 分母`。
- **复杂度**：多项式乘法是 `O(t1 · t2)`（`t` 为项数）；加减是 `O(t1 + t2)`。真正的成本不在单次运算，而在**项数会不会失控**——这正是求秩要特别处理的原因。
- **为什么判定是精确的**：
  - 零判定：`num == 0` ⟺ 表达式恒为 0（规范形式保证）；
  - 相等判定：`a/b == c/d ⟺ a·d == c·b`，两边都是多项式，逐项比较即可，**没有"化简失败所以不确定"这种状态**；
  - 求秩：有理函数域是域，高斯消元的一切推理成立。
- **与 sympy 的分工**：sympy 做得更多（三角、根式、假设系统、因式分解），但本游戏**用不到**；本实现做得更少，却在"这个游戏需要的那几件事"上给出了同样的精确答案。

### 7.3 矩阵求秩

`matrixRank` 是 v1.7 新增的核心算法（`isInvertible` 建立在它之上）。

```
① 按行消分母：row_i ← row_i × (该行所有分母之积)
   —— 行乘以非零标量不改变秩（有理函数域上的可逆运算），
      但之后整行都是多项式，后续消元不会再产生新分母。
② 逐列找主元（从 rank 行往下找第一个非零元），换到 rank 行；
③ 无分式消元（fraction-free），对 rank 以下每一行：
      head = a[row][col]
      a[row][j] = a[row][j] * pivot - a[rank][j] * head   (j = col..cols-1)
      再 reduceContent() 约掉系数的数值公约数
④ rank++，继续下一列；某列全零则直接看下一列（秩可能小于列数）
```

第 ③ 步为什么不写成教科书里的 `a[row] -= (a[row][col] / pivot) * a[rank]`：那样每一步都会引入一个新分母，符号情形下分母会层层相乘，分子分母的项数呈爆炸式增长。上面的写法**中间结果始终是多项式**（该列精确抵消为 0：`head*pivot - pivot*head`），再配合 `reduceContent()` 压制系数，才把规模控制在可用范围。

**实测**：同一套测试语料，朴素 Gauss-Jordan 实现要 **> 90 秒**，改成"消分母 + 无分式消元"之后 **7 秒**。

整个过程在**输入矩阵的副本**上进行，绝不修改入参；对任意 m×n 矩阵都适用（所以演示模式那种非方阵也能求秩）。

### 7.4 初等行变换

六种操作都是 `O(行宽)`（遍历一行）：交换、`目标行 += k·源行`、`目标行 -= k·源行`、行乘、行除、行取负。全部原地修改。

对求逆模式，同样的操作会**依次作用到 `boards_` 里的两块矩阵**上——这正是"对 A 做行变换等价于左乘初等矩阵 E，于是 `E·A = I` 时 `E·I = A⁻¹`"的直接实现。

### 7.5 撤销 / 重做栈

- 每次会产生历史记录的操作前调用 `saveState()`：把 `boards_` 整体压入 `history_`，并**清空 `redoStack_`**；
- 历史长度超过 100 时丢弃最旧的一条；
- `undo()`：当前状态压入 `redoStack_` → 从 `history_` 弹出一份恢复；
- `redo()`：当前状态压入 `history_` → 从 `redoStack_` 弹出一份恢复；
- 两者恢复后都会 `refreshDisplayImpl()` 并 `resetAdRecord()`（与原程序一致：撤销/重做不属于行变换，因此不触发通关检测）；
- **求逆模式额外同步一份步骤栈**（`operationsHistory_` / `operationsRedo_`），上限与入栈/出栈时机必须与矩阵栈严格一致，否则撤销后步骤编号会错位；
- **演示模式**的历史更简单：栈里直接存单张 `Matrix`（对应原 `history = [deepcopy(mat), ...]`）。

### 7.6 通关回调与对象生命周期

这是移植里最容易出错的一处，单列一节说明。

**问题**：原 Python 中 `check_win` 被猴子补丁替换后，通关时会 `destroy()` 当前窗口并启动下一关。C++ 若照做，就会在 `GameBase::handleAKey()` 的调用栈内部把 `this` 销毁，返回时访问任何成员都是未定义行为。

**方案**：把"销毁 + 开下一关"推迟到当前调用栈完全展开之后。

```
玩家按键
  └─ 消息循环 → 全局键盘回调 → GameBase::onKeyPress
       └─ handleAKey()  →  applyOp() → logStep() → finishOperation()
            └─ checkWin() 返回 true → winHook_()
                 └─ PostMessage(WM_LAG_WIN_MODE1)      ← 只投递，不销毁
       （栈逐层返回，其间不再访问任何成员）
  └─ 消息循环取到 WM_LAG_WIN_MODE1
       └─ GameLauncher::onMessage → 更新进度 → closeGameWindow() → startMode1()
```

`winHook_` 里只有一句 `PostMessageW`，因此 `finishOperation()` 调用它之后立刻返回是安全的——这也解释了为什么基类里要特意注释"`winHook_` 会销毁本对象，调用后不得再访问任何成员"，并且它必须是操作方法的最后一句。

### 7.7 `a` / `d` 连击升阶

原程序的一个特色操作。以 `a` 为例：

```
若 上一次操作类型是 'a' 且 同一行 且 因子已记录:
    divisor ← 上一次的因子
    当前行 × divisor        # 先撤销上一次的除法
    new_factor ← divisor + 1
否则:
    new_factor ← 2
当前行 ÷ new_factor
记录 (类型='a', 因子=new_factor, 行=当前行)
logStep(L"divide", new_factor, currentRow_+1, 0)     # 求逆模式还会记一步
```

效果是：连续按 `a` 时，当前行依次被除以 2、3、4、5……（每次先把上一次的除法乘回去）。

连击记录的**复位时机**（原样保留）：

- 切换到**不同的行** → 复位；
- 按下 `f`、`q`、`e`、`r`、或任何未映射的键 → 复位；
- 按下 `w` / `s` 且确实发生了交换 → 复位；
- **但 `w` 在第一行、`s` 在最后一行时会"提前 return"，不复位**（原程序的行为，见 [11.1](#111-刻意保持不变的原程序特征)）。

### 7.8 窗口形态与重新排版

v1.7 要求游戏窗口"最大化或全屏"，这带来一个纯粹的 C++ 侧工程问题：**绝对像素布局在客户区变化后就失效了**。

```
构造：buildUi(按 create 时请求的尺寸算坐标)
          │
          ▼
      applyWindowMode()
          ├─ show()
          ├─ maximize()          或  setFullscreen(true)   ← 客户区变成整个屏幕
          ├─ syncClientSize()    ← 重新读真实客户区，刷新 width()/height()
          └─ relayout()          ← 按新尺寸重算所有控件坐标
          │
          ▼
用户拖边框 / 再点最大化
          └─ WM_SIZE → syncClientSize() → onResize(w,h)
                                        └─ onResize_ 回调 → relayout()
```

- **`Window` 派生类**（启动器）覆写 `onResize`；
- **不是 `Window` 派生类的对象**（`GameBase`）通过 `setResizeHandler` 挂回调——`GameBase` 只持有一个 `ui::Window`，没有继承关系可用；
- 每个模式自己的 `relayout()` 负责重算网格与按钮位置，并在构造未完成时直接返回（`if (!gridReady_) return;`），避免在成员还没建好时被回调打断。

**不做这件事的后果就是"界面挤在左上角"**：所有控件仍按 `create()` 时的尺寸摆放，而客户区已经是全屏大小，右侧与下方的空白完全没有被利用。这是 v1.7 移植里必须补上的一层机制。

### 7.9 界面刷新策略

| | 原 Python | C++ |
|---|---|---|
| 触发 | 每次操作后 | 每次操作后 |
| 做法 | `destroy()` 全部单元格 → 重建 n² 个 Label | 复用已有控件，只 `SetWindowText` + 改底色 |
| 10 阶双矩阵开销 | 重建 200 个控件 | 200 次文本/颜色更新 |

显示结果完全一致，但避免了高阶矩阵下肉眼可见的闪烁。v1.7 原程序改成只调 `update_cell(i, j)` 更新受影响的格子，思路与 C++ 版一致（C++ 版实现更粗一点：整体重刷底色但复用控件，效果等价）。

---

## 8. Python → C++ 对照表

### 8.1 文件级

| Python（v1.7） | C++ | 说明 |
|---|---|---|
| `common.py` 的符号兼容层（`fmt` / `parse_expr` / `simplify` / `is_symbolic`） | `expr.*` | 有理函数取代 sympy |
| `common.py` 的矩阵部分 | `matrix.*` + `fraction.*` | 元素类型、求秩、行变换 |
| `common.py` 的 `GameBase` | `gamebase.*` | 行变换游戏基类 |
| `common.py` 的 `create_identity` 等工具 | `matrix.*` | — |
| `help_texts.py` | `help_texts.*` | 五份帮助文本 + `show_help()` |
| `main.py` | `launcher.*` + `progress.*` + `gamesettings.h` + `main.cpp` | 启动器、进度/设置、入口 |
| `simplify_mode.py` | `game_mode1.*`（+ `gamebase.*`） | 化简模式 |
| `restore_mode.py` | `game_mode2.*`（+ `gamebase.*`） | 复原模式 |
| `inverse_mode.py` | `game_mode3.*`（+ `gamebase.*`） | 求逆模式 |
| `demo_mode.py` | `game_mode4.*`（**不**继承 `gamebase`） | 演示模式 |
| `json.dump` / `json.load` | `json.*` | 逐字节对齐的 JSON 读写 |
| `tkinter` | `win32ui.*` + `matrixgrid.*` | 界面 |
| `copy.deepcopy` | `Matrix` / `vector<Matrix>` 的拷贝构造 | 深拷贝 |
| `fractions.Fraction` | `fraction.*` | 精确有理数（`Expr` 的系数类型） |
| `sympy` 的 `Integer` / `Rational` / `Symbol` / `Matrix.rank()` / `simplify()` | `expr.*` + `matrixRank()` | 自研有理函数内核 |

### 8.2 函数 / 方法级

| Python（v1.7） | C++ |
|---|---|
| `common.fmt(val)` | `Expr::toString()`（纯数值时走 `Fraction::toString()`） |
| `common.parse_expr(s)` | `Expr::tryParse(s, out, &error)` / `Expr::parse(s)` |
| `common.simplify(x)` | `Expr::simplify()`（恒等：构造时即归一） |
| `common.is_symbolic(val)` | `!Expr::isNumber()` |
| `create_identity(n)` | `Matrix::identity(n)` |
| `is_identity(mat)` | `isIdentity(mat)` |
| `is_invertible(mat)` / `Matrix.rank()` | `isInvertible(mat)` / `matrixRank(mat)` |
| `generate_invertible_matrix(n)` | `generateInvertibleMatrix(n)` |
| `matrices_equal(a, b)` | `matricesEqual(a, b)` |
| `swap_rows / row_add / row_sub / row_scale / row_divide / row_negate` | 同名驼峰：`swapRows / rowAdd / rowSub / rowScale / rowDivide / rowNegate` |
| `GameBase.__init__(master, n, settings, help_mode)` | `GameBase(window, n, settings, helpMode)` |
| `GameBase.on_key_press(event)` | `GameBase::onKeyPress(wchar_t key, bool ctrl)` |
| `reset_a_d_record` | `resetAdRecord` |
| `handle_a_key / handle_d_key / handle_f_key` | `handleAKey / handleDKey / handleFKey` |
| `move_up / move_down / swap_with_last / subtract_last / add_last` | `moveUp / moveDown / swapWithLast / subtractLast / addLast` |
| `save_state / undo / redo` | `saveState / undo / redo`（虚函数；求逆模式覆写） |
| `select_row(row_idx, from_mouse)` | `selectRow(rowIndex, fromMouse)` |
| `update_cell(i, j)` / `refresh_display()` | `MatrixGrid::update()` / `refreshDisplayImpl()` |
| `check_win`（被猴子补丁包装） | `checkWin()` + `setWinHook()` |
| `apply_to_matrix(func, *args)` | `applyOp(Op, ...)`（遍历 `boards_`） |
| `open_help` / `back_to_main` | `help::show(...)` / `backToMain()` |
| `help_texts.show_help(parent, mode, title)` | `help::show(title, Mode)` |
| `HELP_TEXTS = {...}` | `help::text(Mode)`（`help_texts.cpp` 里的 `LR"HELP(...)HELP"` 字面量） |
| `simpledialog.askinteger` | `ui::Window::askInteger` |
| `simpledialog.askstring` | `ui::Window::askString` |
| `tk.Listbox` | `ui::Window::addListBox` + `listBox*` 系列 |
| `tk.Checkbutton` + `BooleanVar` | `ui::Window::addCheckBox` + `isChecked` / `setChecked` |
| `master.state('zoomed')` / `maximize_main_window()` | `ui::Window::maximize()` |
| `attributes('-fullscreen', True)` + `<Escape>` 绑定 | `ui::Window::setFullscreen(bool)` + `ui::setEscapeHandler` |
| `json.dump(obj, f)` | `json::Value::dump()` |
| `json.dump(obj, f, ensure_ascii=False, indent=n)` | `json::Value::dumpIndented(n)` |
| `json.load(f)` | `json::parse(text, value, &error)` |
| `progress.get("settings", {...})` | `GameProgress::settings`（`gamesettings.h`） |
| `self.progress["mode1"] / ["mode2"]` | `GameProgress::mode1 / mode2` |
| `GameLauncher.load_progress / save_progress` | `ProgressStore::load / save` |
| `GameLauncher.update_mode1_progress / update_mode2_progress` | `GameLauncher::updateMode1Progress / updateMode2Progress` |
| `GameLauncher.reset_mode1_progress / reset_mode2_progress / reset_progress` | `resetMode1Progress / resetMode2Progress / resetAllProgress` |
| `GameLauncher.open_settings` | `GameLauncher::openSettings`（内部 `SettingsWindow`） |
| `GameLauncher.start_mode1 / start_mode2 / start_mode3 / start_mode4` | `GameLauncher::startMode1 / startMode2 / startMode3 / startMode4` |
| `practice_mode1 / practice_mode2` | `GameLauncher::practiceMode1 / practiceMode2` |
| `GameLauncher.on_game_close / on_practice_close` | `onMessage(WM_LAG_GAME_CLOSED)` → `closeGameWindow()` + `returnToLauncher()` |
| `new_game / reset_level / reset_target / reset_current` | `newGame / resetLevel / resetTarget / resetCurrent` |
| `InverseGame.random_matrix(init)` | `InverseGame::randomMatrix(init)` |
| `InverseGame.reset_to_custom()` | `InverseGame::resetToCustom()` |
| `InverseGame.customize_matrix` + `save_custom` | `MatrixEditor`（`game_mode3.cpp`） |
| `InverseGame.format_operations()` | `InverseGame::formatOperations()` / `operationsText()` |
| `self.operations.append({...})` | `InverseGame::logStep(...)` → `operations_`（`InverseStep`） |
| `inverse_mode.start_custom_game(main_window, settings)` | `startCustomGame(settings)` |
| `DemoGame.new_random_matrix()` | `DemoGame::newRandomMatrix()`（`generateRandomMatrix`） |
| `DemoGame.load_matrix(mat)` | `DemoGame::loadMatrix(mat)` |
| `DemoGame.customize_matrix` + `save_custom` | `DemoMatrixEditor`（`game_mode4.cpp`） |
| `DemoGame.save_matrix()` / `save_matrix_to_file(name)` | `DemoGame::saveMatrix()` / `saveMatrixToFile(name)` |
| `DemoGame.open_archive()` + `rename_matrix` / `delete_matrix` / `load_matrix`（Toplevel 内） | `DemoGame::openArchive()` + `ArchiveWindow` |
| `self.active_cols = min(rows, cols)` | `DemoGame::activeCols()` → `MatrixGrid::create(..., grayColumns)` |
| `demo_mode.start_demo_mode(main_window, settings)` | `startDemoMode(settings)` |
| `self.history = [deepcopy(mat), ...]` | `std::vector<Matrix> history_`（`vector` 拷贝即深拷贝） |
| `None`（表示未选中行） | `kNoRow = -1` |

---

## 9. 构建与运行

### 9.1 环境要求

- Windows（使用了 Win32 API）
- 支持 **C++17** 的编译器：MinGW-w64 g++（本工程在 **g++ 8.1.0** 下开发与验证）
- 无任何第三方库依赖
- 只有 JSON / 帮助文本的**逐字节对照测试**需要本机有 Python 3（用来生成参照输出）

### 9.2 三种构建方式

**方式一：一键脚本（最简）**

```bat
cd cpp
build.bat            :: 编译正式版本 → cpp\build\LinearAlgebraGame.exe
build.bat test       :: 编译并运行全部 4 个自动化测试（5400 项断言）
build.bat capture    :: 编译界面自绘工具 → cpp\build\capture_ui.exe
build.bat clean      :: 清理
```

`build.bat test` 会依次构建并运行：`test_expr` → `test_math` → `test_game` → `test_demo`，任何一步非零退出就立即中断。

如果 g++ 不在 PATH 中，编辑 `build.bat` 顶部的 `MINGW_BIN`，或先设置同名环境变量。

**方式二：GNU Make**

```bat
cd cpp
mingw32-make            :: 编译正式版本
mingw32-make test       :: 数学内核 + 游戏逻辑测试
mingw32-make test-json  :: JSON 模块的逐字节对照测试（需要 Python）
mingw32-make capture    :: 界面自绘工具
mingw32-make clean
```

**方式三：CMake**

```bat
cd cpp
cmake -S . -B build-cmake -G "MinGW Makefiles"
cmake --build build-cmake
ctest --test-dir build-cmake
```

`CMakeLists.txt` 把界面无关的公共代码打成一个静态库 `lag_core`，正式程序与测试都链接它；`test_math` / `test_json` 因为只需要少数几个模块而单独编译。

**源文件清单**（四个构建脚本共用，v1.7 相对 v1.4 新增了 4 个）：

```
src/expr.cpp  src/fraction.cpp  src/matrix.cpp  src/textutil.cpp
src/json.cpp  src/help_texts.cpp  src/win32ui.cpp  src/matrixgrid.cpp
src/progress.cpp  src/gamebase.cpp
src/game_mode1.cpp  src/game_mode2.cpp  src/game_mode3.cpp  src/game_mode4.cpp
                                    ↑ 新增：expr / json / help_texts / game_mode4
```

### 9.3 运行

双击 `cpp\build\LinearAlgebraGame.exe` 即可。首次运行会在 exe 同目录创建 `game_progress.json`；演示模式第一次保存矩阵时才创建 `saved_matrices.json`。

命令行附加参数（调试用）：

```bat
LinearAlgebraGame.exe --smoke=3000      :: 只运行 3 秒后自动退出
```

### 9.4 关于编译器的一个坑

CodeBlocks 自带的 MinGW 若未把 `bin` 目录加入 `PATH`，直接调用 `g++` 会出现**静默失败**（退出码 1，没有任何错误输出）。原因是 `g++` 驱动会去调用 `libexec\...\cc1plus.exe`，而 `cc1plus.exe` 依赖 `bin` 目录下的 `libgmp-10.dll` / `libmpfr-6.dll` / `libisl-19.dll` 等，找不到就会以 `STATUS_DLL_NOT_FOUND (0xC0000135)` 退出。

`build.bat` / `Makefile` 都已在脚本里把 MinGW 的 `bin` 加到 `PATH` 最前面，因此不会踩到这个问题。

---

## 10. 测试与验证

移植一个"看起来能跑"的界面程序不难，难的是证明**行为真的和原版一致**。v1.7 版的测试分四层，由 `cpp\build.bat test` 一次跑完。

### 10.1 符号表达式内核对照测试 —— 1072 项

**思路**：**安装真正的 sympy 1.14**，用它生成表达式、算式与秩，再由 C++ 重放比对。这是唯一能证明"自研符号内核没有自作聪明"的办法。

```
真实 sympy 1.14（Python 3.14 环境）
   │  gen_expr_vectors.py         ← 固定随机种子，可复现
   ▼
cpp/tests/expr_vectors.txt        2031 行测试向量
   │
   ▼
cpp/tests/test_expr.cpp           逐条重放 → 比对 Expr / matrixRank 的结果
```

向量构成：

| 类别 | 条数 | 检查内容 |
|---|---:|---|
| `ARITH` | 1583 | 两个表达式的 `+ − × ÷` 结果字符串是否与 sympy 一致 |
| `ZERO` | 200 | 两个表达式之差是否恒为零（对应 `simplify(a-b) == 0`） |
| `RANK` | 150 | 符号矩阵的秩是否与 sympy `Matrix.rank()` 一致 |
| `EXPR` | 93 | 单个表达式的解析 + `str()` 输出 |
| `PARSEFAIL` | 5 | 这些输入**应当被拒绝** |

**结果：通过 1072 项，失败 0 项。**

#### 关于"显示形式差异"的诚实说明

2031 条向量里，有 **958 条**的输出与 sympy **不是逐字符相同**，但**数学上完全等价**。典型情形：

| 输入 | sympy 打印 | 本实现打印 |
|---|---|---|
| `a/3 + 1/2` | `a/3 + 1/2` | `(2*a + 3)/6` |
| `1/2 + b/2` | `b/2 + 1/2` | `(b + 1)/2` |

原因在 [3.2](#32-符号运算自研有理函数内核不用-sympy) 里说过：本实现统一**通分成单个分式**，而 sympy 保留和式形式。

测试对这件事的处理是**显式分类、而不是放宽标准**：

```cpp
const std::string got = value.toString();
if (got == f[2]) {
    ++g_pass;                                  // 逐字符一致
} else if (equivalent(got, f[2])) {
    recordDisplayDiff("EXPR " + f[1], got, f[2]);   // 仅显示形式不同 —— 单独计数
} else {
    check(false, "EXPR " + f[1] + " -> " + got + "，期望 " + f[2]);
}
```

其中 `equivalent()` 会把**两个字符串都重新解析**再比较，所以它验证的是"数学等价"，不是"看起来像"。于是：

- **每一条** `RANK` / `ZERO` / 算术结果都**精确匹配**；
- 958 条被单列为"显示形式不同但数学等价"，测试会打印条数与若干示例，**不会**混进"通过"里悄悄放过；
- 只要有一条既不相等又不等价，测试立刻失败。

### 10.2 数值内核对照测试 —— 3726 项

**思路**：以**逆向还原并以字节码逐条校验过的 v1.4 `common.py` 作为事实标准**，让它生成大量随机测试向量，再由 C++ 回放比对。

```
v1.4 common.py（事实标准，已与官方 v1.4/ 逐字比对通过）
   │  逆向工具/gen_math_vectors.py     ← 固定随机种子 20240607，可复现
   ▼
cpp/tests/math_vectors.txt            3409 行测试向量
   │
   ▼
cpp/tests/test_math.cpp               逐条重放 → 比对 Fraction 与 Matrix 的结果
```

向量内容：

| 类别 | 条数 | 检查内容 |
|---|---:|---|
| `COMPARE` | 1600 | `<` `<=` `==` `!=` 的比较结果 |
| `FRACTION` | 1586 | 有理数 `+ − × ÷` 的结果是否完全相等（按分子/分母比对） |
| `MATRIX` | 160 | 随机矩阵 + 1–8 步随机行变换 → 结果矩阵、`isInvertible`、`isIdentity` |
| `EQUAL` | 60 | `matricesEqual` |

**结果：通过 3726 项，失败 0 项。**

> **为什么数值内核还要对照 v1.4 而不是 v1.7**：v1.7 的 `common.py` 把元素换成了 sympy 对象，而这里要验证的是 `Fraction` 与 `Matrix` 这层**数值**基础——它的语义在 v1.7 里并没有变，而 v1.4 的向量是"已经与官方源码逐字对齐过"的，比从 sympy 反推更可靠。符号部分另有 [10.1](#101-符号表达式内核对照测试--1072-项) 单独覆盖。两套向量加起来，恰好覆盖 `Expr = Fraction 系数的有理函数` 这个设计的两个侧面。

### 10.3 游戏逻辑测试 —— 408 项

`cpp/tests/test_game.cpp` 直接构造**正式的类**（`GameBase` 子类、三个游戏模式、`ProgressStore`），把窗口隐藏、关闭所有消息框（`ui::setSilentMode(true)`），然后像玩家一样调用 `onKeyPress()`，检查矩阵状态。

| 测试组 | 覆盖内容 |
|---|---|
| 1. 存档 JSON 与设置 | `{"mode1","mode2","settings"}` 的序列化格式与 `json.dump` 一致、缺键保留默认、越界值夹到 1–18、真实文件读写往返 |
| 2. 数学内核边界 | 可逆性与秩（含非方阵一律不可逆）、单位阵与相等、六种行变换的精确值、`generateInvertibleMatrix` 恒返回可逆矩阵、`Fraction` 约分与解析失败路径 |
| 3. 选中行与行操作 | `Ctrl+数字` 选行、**`Ctrl+0` 选第 10 行**、切换行时 `last_row` 更新、重复点同一行不变、越界无效、`q/e/r/w/s` 的结果与边界提前返回 |
| 4. `a`/`d` 连击 | 连击升阶（÷2 → ÷3 → ÷4）、换行复位、未映射键复位、**顶行 `w` 不复位**这一原程序特征 |
| 5. 撤销 / 重做 | 历史与重做栈长度、状态恢复、空栈时无副作用、100 条上限 |
| 6. 通关检测 | 非单位阵不触发回调、化为单位阵恰好触发一次 |
| 7. 化简模式 | 阶数、初始状态、`↺` 重置、**阶数上限 10** |
| 8. 复原模式 | 目标矩阵与当前矩阵、两个 `↺` 的各自语义 |
| 9. 求逆模式 | 左右矩阵同步、**结构化步骤文案**（`第 1 步：行 2 减去行 1` 等）、**撤销/重做后步骤同步回退**、**符号自定义矩阵**（`[[a,1],[1,a]]` 秩 2、取负后显示 `-a -1 / 1 a`） |
| 10. 真实窗口创建 | 三个模式各建一次真实窗口与全部控件，验证不崩溃、控件数量正确 |
| 11. 设置传播 | `showBorder = false` 能传到单元格 |
| 12. **设置窗口回归** | 点 `⚙️` 打开设置窗口**不得**弹任何消息框；点 `保存` 后**恰好**弹一次，且类型 / 标题 / 正文都与原程序 `save_settings()` 一致（详见下面的"真实 bug（四）"，测试期间会备份并还原 `game_progress.json`） |
| 13. **DPI 缩放排版** | 用 `setTestDpiScale()` 把缩放系数顶到 **100% / 125% / 150% / 200%** 四档，每档都断言矩阵网格水平居中、尺寸按 DPI 等比放大、纵向位置符合居中公式、不超出客户区，以及 `?` / `返回主界面` 两个公共按钮贴在右上 / 右下角。**四档里只有 100% 那档在本机能自然复现，其余全靠这个测试开关**（详见下面的"真实 bug（五）"） |
| 14. **窗口缩放回调** | 给一个裸 `ui::Window` 挂 `setResizeHandler()`，再用 `SetWindowPos` 改变窗口尺寸，断言回调被触发、且回调收到的尺寸与 `width()` / `height()` 一致 |
| 15. **双栏居中排版** | 复原 / 求逆模式各建一次窗口，用 `EnumChildWindows` 取回全部单元格坐标，断言左右两栏各有 `n²` 格、两栏间隙 ≈ 40 像素、整块内容水平居中（详见下面的"真实 bug（五）"） |

**结果：通过 408 项，失败 0 项。**

> **测试抓出的真实 bug（一）**：最初 `ProgressStore` 用 `std::ofstream` 写存档，测试报告"存档文件写入失败"。排查发现 Windows 的 `ofstream(const char*)` 按 ANSI 代码页解释文件名，而本工程路径含中文 `C++课程设计`，UTF-8 字节被误解码后路径不存在。改用 `CreateFileW` / `ReadFile` / `WriteFile` 后通过。这个问题在手工测试中极难发现（程序照常运行，只是进度永远存不上）。

> **测试抓出的真实 bug（二）与（三）**：都出在求逆模式。
> ① **步骤行号是 0 起始的**——`logStep` 一开始直接传了 `currentRow_`，于是界面显示"行 0 除以 2"。原程序的 `operations` 里存的是 `current_row + 1`，1 起始。修正后统一在**记录时**就 +1（`step.row = row`，调用方传 `currentRow_ + 1`）。
> ② **撤销/重做没有回退步骤列表**——撤销一步之后，矩阵回去了，但"操作步骤"里仍留着后面那几步，编号也对不上。修正方式是给 `InverseGame` 加一份与矩阵历史严格同步的 `operationsHistory_` / `operationsRedo_`，并覆写 `saveState` / `undo` / `redo`（见 [6.13.3](#6133-撤销--重做必须一起回退步骤列表)）。
>
> 这两个 bug 都是"看起来对、上手玩几下也不会立刻发现"的类型，正是自动化测试的价值所在。

> **用户报告的真实 bug（四）**：一打开设置界面，还没做任何操作就弹出"设置已保存"。
> 原因是 `info(...)` 被写在了 `GameLauncher::openSettings()` 的末尾——那是"打开窗口"这条路径；
> 原程序把它写在 `save_settings()` 回调内部（见 [6.15.3](#6153-设置窗口)）。
> 修法是把这一行移进保存回调，并补上 `testSettingsDialogNoSpuriousPopup()`：
> 它用 `EnumChildWindows` 找到 `⚙️` 按钮并 `BM_CLICK`，断言"此时一条消息都没有"，
> 再找到设置窗口里的 `保存` 按钮点击，断言"恰好弹一次、内容正确"。
> 为了能断言消息框，`win32ui` 新增了测试钩子 `ui::setMessageHook()`（见 [6.8](#68-win32uih--win32uicpp--win32-控件封装层)），
> 它在 `silentMode` 之前生效，因此测试可以在"关闭所有消息框"的同时记录消息。
> 还顺手验证了这条测试**确实有效**：把那一行挪回原位置重新编译，测试立刻在
> "打开设置窗口本身不弹任何消息框"这一项上报 FAIL（当时 346 通过 / 1 失败），恢复后重新全绿。

> **用户报告的真实 bug（五）：高 DPI 屏上最大化之后界面跑到右下角。**
> 需求方在 125% 缩放的屏幕上跑 `LinearAlgebraGame.exe` 并截图：化简模式的 7×7
> 网格被推到窗口右下角，左侧和上方空出大片白色，`返回主界面` 甚至快贴到屏幕外边。
> 排查发现是**同一类错误的三个表现**，其中两个与 DPI 无关、只是被"窗口一启动就最大化"放大了：
>
> 1. **逻辑像素 / 物理像素混用**（真正的病根）。`syncClientSize()` 把 `GetClientRect()`
>    返回的物理像素直接存进了 `clientW_` / `clientH_`，而各模式的居中排版会把
>    `width()` / `height()` 当逻辑像素用，算出的坐标再交给 `scale()` 乘一次 `dpiScale_`
>    ——偏移量被乘了两次。修法是让 `syncClientSize()` 存逻辑像素（`物理值 / dpiScale_`），
>    使 `width()` 与 `create()` 的入参统一单位（见 [6.8.4](#684-其它实现细节)）。
>    **这个 bug 在开发机上完全不可见**：本机 `dpiScale_ == 1.0`，两种写法结果一模一样，
>    所以之前五张自绘截图张张正常。为此新增测试开关 `ui::Window::setTestDpiScale()`，
>    把系数强行顶到 1.25 / 1.5 / 2.0 才复现出来。
> 2. **两个公共按钮只在构造时摆过一次**。`buildDefaultButtons()` 取的是 `create()`
>    请求的尺寸，而窗口随后就被最大化，于是 `?` 与 `返回主界面` 停在左上角附近。
>    修法是抽出 `layoutDefaultButtons(w, h)`，在每次 `relayout()` 时跟着客户区重算：
>    `?` 用 `place(relx=1.0, x=-30, anchor='ne')`，即按钮右边缘落在 `w − 30`；
>    `返回主界面` 用 `place(relx=0.95, rely=0.95, anchor='se')`，即按钮**右下角**
>    落在 `(0.95w, 0.95h)`——注意它并不贴屏幕角落，而是留了 5% 的边距，窗口越大
>    边距越明显。早期版本误写成"离右边 14、离下边 16 像素"，全屏之后与原程序
>    差出近百像素，这一处也一并改回 95%。
> 3. **复原 / 求逆模式的两栏被摆在四分点**。`leftX = (w/2 − gridW)/2`、
>    `rightX = w/2 + (w/2 − gridW)/2` 在小窗口里看不出问题，最大化后两栏被甩到屏幕
>    左右两侧。改按原程序的 `pack(side='left', padx=20)` 几何关系算（见 [6.12.1](#6121-双栏定位公式复原--求逆模式共用)）。
>
> 另外还补了一个被上述现象掩盖的漏洞：`WM_SIZE` 分支里只调了虚函数 `onResize()`，
> 没有转发给 `onResize_` 回调。`GameBase` 不是 `ui::Window` 的派生类，四个游戏模式
> 全靠这个回调收到尺寸变化，所以**用户拖动边框改变窗口大小时游戏界面不会重排**；
> 最大化那次看起来正常，只是因为 `applyWindowMode()` 事后又手工补了一次 `relayout()`。
>
> 修完之后的验证方式：`build.bat test` 全绿（5400 项），并额外给 `capture_ui` 加了
> 可选的 DPI 参数，在 `dpiScale_ = 1.25` 下重新自绘四张截图，确认网格真正居中、
> 按钮贴住四角；`文档/images/` 下那五张图也一并按修正后的排版重新生成。

### 10.4 演示模式测试 —— 194 项

`cpp/tests/test_demo.cpp` 覆盖演示模式特有的部分（1256 行，是最大的一个测试文件）。

| 测试组 | 覆盖内容 |
|---|---|
| 1. 初始矩阵 | 形状是 `rows×cols`、元素落在 `-3..3` |
| 2. 选行与配色 | `Ctrl+1..9` / `Ctrl+0`（`rows ≥ 10` 时）选行；**用 `WM_CTLCOLORSTATIC` 读回画刷颜色**，断言"哪一行绿、哪一行黄"；**额外列（`j ≥ min(rows, cols)`）是浅灰 `#f0f0f0`，且被选中时整行变绿/变黄** |
| 3. 十个按键 | `w s r q e a d f z x` 每个都真的改变了矩阵 |
| 4. `a`/`d` 连击 | 与基类模式相同的"先撤销、再升阶"规则，含换行后从 2 重新开始 |
| 5. 撤销 / 重做 | 恢复出完全相同的矩阵 |
| 6. 存档 JSON | 保存 → 加载往返；写出的 `saved_matrices.json` 与 CPython 的 `json.dump(..., ensure_ascii=False, indent=2)` **逐字节相同**（用一个 3×5 非方阵、含 `2*a + 1` 与 `-b/3` 的样本） |
| 7. 存档界面 | 列表文案 `name  (rows×cols)`、重命名、删除、尺寸不匹配的加载路径 |
| 8. 自定义矩阵编辑器 | 预填 `fmt(val)`、`2*a+1` 这类符号表达式可用、非法输入不会改动矩阵 |
| 9. 窗口与控件 | 标题、三个功能按钮、`?` / `返回主界面` 都创建成功 |

**结果：通过 194 项，失败 0 项。**

> **没界面怎么"看颜色"**：`RecordingWindow` 派生 `ui::Window` 并覆写 `addLabel` / `addClickableLabel` 记录每个单元格的句柄与逻辑坐标；底色则给控件发一条 `WM_CTLCOLORSTATIC`，把返回画刷的颜色读出来——这**不需要为了测试去改动 `win32ui`**，读到的就是真实绘制时用的颜色。
>
> 换行符的差异也在这里被显式处理：参照文件是 CPython 文本模式写出的 CRLF，本程序写的是 LF，比较前用 `normalizeNewlines()` 归一化（见 [11.3](#113-与-python-版的实现差异)）。

### 10.5 总计

| 测试程序 | 断言数 | 失败 |
|---|---:|---:|
| `test_expr` | 1072 | 0 |
| `test_math` | 3726 | 0 |
| `test_game` | 408 | 0 |
| `test_demo` | 194 | 0 |
| **合计** | **5400** | **0** |

由 `cpp\build.bat test` 一次产出。

### 10.6 JSON 与帮助文本的逐字节对照（可选，需要 Python）

`build.bat test` 里的四个程序不依赖 Python。另有一组"与 CPython 逐字节比较"的独立测试，通过 `mingw32-make test-json` 或手工编译运行：

| 工具 | 做什么 |
|---|---|
| `test_json.cpp` | 把若干组数据分别按 `dump()` / `dumpIndented(n)` 写成 `cpp/build/out/cpp_dump.txt` |
| `compare_json.py` | 用真 `json.dumps` 生成 `py_dump.txt`，逐字节比较；并顺手用 Python 解析 C++ 的输出，确认它是合法 JSON |
| `gen_fuzz_json.py` + `test_json_fuzz.cpp` | 生成随机语料，做"解析 → 重新序列化"往返 |
| `test_json_roundtrip.cpp` + `roundtrip_progress.py` | 端到端：Python 按原版 `main.py` 的写法写出 `game_progress.json` → C++ 读 → 改 → 写回 → Python 再读，验证两个版本能共用同一个文件 |
| `test_help.cpp` + `compare_help.py` | 把 `help::text()` 的五份正文原样导出为 UTF-8，与 `help_reference.py` 逐字节比较。这些说明里混着全角引号、`•`、`→`、`↺`、`⚙️`、`≥`、`×`，肉眼几乎分不出来，必须逐字节比 |

### 10.7 界面自绘验证

`sandbox` 环境下无法交互式操作桌面，于是写了 `cpp/tests/capture_ui.cpp`（`build.bat capture`）：对四个模式窗口执行**真实操作**（选行、按 `a`/`e`），再用 `PrintWindow` 把窗口连同全部子控件渲染成 BMP。

例如求逆模式的验证流程：

```cpp
lag::InverseGame game(4, lag::GameSettings());
game.window()->show();
game.onKeyPress(L'2', true);     // 选中第 2 行
game.onKeyPress(L'a', false);    // 该行 ÷2  → 左矩阵出现 1/2
game.onKeyPress(L'3', true);     // 选中第 3 行
game.onKeyPress(L'e', false);    // 第 3 行 += 第 2 行
```

得到的图片（见 [第 2 章](#22-四种游戏模式)）确认了：中文字幕正常、分数显示为 `1/2`、当前行绿色 / 上一次行黄色、双矩阵左右对称布局、按钮配色与原文一致、**最大化之后整体仍然居中**（即在验证 [7.8](#78-窗口形态与重新排版) 那层机制）。

`文档/images/` 下的五张截图就是 v1.7 重新生成的：`启动器.png`、`化简模式.png`、`复原模式.png`、`求逆模式.png`、`演示模式.png`（后两张是本版新增，旧的 v1.4 图片已被覆盖）。

### 10.8 与官方源码的交叉验证

- **v1.4 一侧**：逆向还原出的 5 个 `.py` 与仓库历史中的 `v1.4/` 源码**逐字一致**（[1.2](#12-第一阶段从-exe-逆向出-v14)），所以 [10.2](#102-数值内核对照测试--3726-项) 的"事实标准"本身是权威的；
- **v1.7 一侧**：七个源码文件的字节数与 SHA-256 全部记录在 `Python原版源码/v1.7/来源说明.md`，并且每个文件的 **Git blob SHA-1 与上游仓库 tree 中对应 blob 完全一致**——这是"逐字节等同"的独立证明，不依赖任何人的转述。

两侧都能自证，测试结论才站得住。

---

## 11. 与原版的差异清单

### 11.1 刻意保持不变的原程序特征

为了"功能全部还原"，下面这些**看起来像 bug 但属于原程序行为**的细节都原样保留了：

| 特征 | 说明 |
|---|---|
| `s` 键的文案行号 | `move_down` 用的是自增**之后**的行号，而 `move_up` 用的是自减之后的行号，两者不对称 |
| 顶行 `w` / 末行 `s` 不复位连击 | 提前 `return` 时不会 `reset_a_d_record()`，所以连击因子会被保留 |
| `Ctrl + 数字` 只能到第 9 行 | 原代码只罗列了 `1..9` 的字符串；第 10 行要靠 v1.7 新增的 `Ctrl+0`（`Ctrl+1..9` 在 `n = 10` 时选不到第 10 行） |
| `from_mouse` 参数未被使用 | 四个模式的 `select_row` 都接收该参数但函数体从不读它 |
| 进度是"已通关次数"且无解锁逻辑 | 四个模式按钮任何时候都可点 |
| 复原模式进度与化简模式同区间 | v1.7 两个模式都是 1–18，`mode2` 就是关卡号（v1.4 那套"存绝对值 31–60、显示时减 30"的编码已不存在） |
| `get_save_path` 会顺手创建空文件 | 用追加方式试探可写性，副作用是创建 `game_progress.json` |
| 求逆模式初始化时也会弹提示 | `random_matrix` 里的 `showinfo` 在两个分支之外，因此开局就弹一次"已生成随机可逆矩阵。" |
| 演示模式不检查可逆性 | 自定义矩阵允许奇异；只有求逆模式的编辑器才要求可逆 |
| 演示模式灰列的含义只在开局提示一次 | `列数 > 行数` 时弹的那句话是原程序里唯一解释灰列的地方 |
| 保存矩阵时"先 `strip` 再判空" | 只输入空格走的是"名称不能为空"，而不是存一个名字全是空格的条目 |
| 每个模式各自的 `check_win` 返回 `True` 后不自己推进关卡 | 由启动器的补丁包装负责 |

### 11.2 有意的改进

| 改进 | 原因 |
|---|---|
| **抽出 `GameBase` 基类**（v1.7 原程序也做了这一步），用 `boards_` 统一重复的状态机代码 | 行为不变，可维护性大幅提升 |
| **矩阵单元格复用更新**，不每次销毁重建 | 10 阶双矩阵有 200 个控件，频繁重建会闪烁 |
| **全局键盘只在游戏窗口处于活动状态时生效** | 原程序用 `bind_all`，导致在"自定义矩阵"编辑框里输入字母 `w/a/s/d` 会误触发行变换 |
| **存档文件用 Win32 宽字符 API 读写** | 见 [10.3](#103-游戏逻辑测试--408-项)：C++ 的 `ofstream` 在中文路径下会失败，这是 Python 版没有的问题 |
| **存档缺失键与默认值合并** | 原版 `load_progress` 会整体替换默认字典，若文件里缺 `mode2`，后续访问会抛 `KeyError`；C++ 版对损坏/不完整的存档更健壮 |
| **异步消息推进关卡** | 避免在游戏对象自身的调用栈里销毁它（C++ 特有的生命周期问题） |
| **`Fraction::tryParse` 支持小数** | 只在数值输入路径上生效（`Fraction` 本身仍是严格的分式语义），是**严格超集**，不影响任何原有合法输入 |
| **DPI 自适应** | 原 tkinter 版在高 DPI 屏上会被系统拉伸；C++ 版主动按 DPI 缩放，文字更清晰 |
| **`Expr::tryParse` 给出明确的中文拒绝原因** | sympy 会接受 `sin(x)` / `sqrt(2)` / `1.5`，但它们在有理函数域里无法表示；C++ 版直接拒绝并说明原因，而不是在后面某个判定上给出含糊结果 |
| **帮助窗口集中成一份** | 原程序已把文本集中到 `help_texts.py`，但 v1.4 的 C++ 版还留了三份各自的窗口代码；本版跟着集中，顺带保证"同屏只有一个帮助窗口" |

### 11.3 与 Python 版的实现差异

这些是**本 C++ 实现与 Python 原版之间**真实存在的差异，不是"改进了什么"，而是"确实不一样、必须知道"：

| 差异 | 具体表现 | 影响 |
|---|---|---|
| **符号表达式的显示形式** | 本实现统一通分成单个分式，打印 `(2*a + 3)/6`；sympy 保留和式形式 `a/3 + 1/2` | **只影响显示**。2031 条符号向量里 958 条属于这一类，测试单独分类并验证数学等价；所有秩 / 零判定 / 算术结果精确一致 |
| **拒绝超越函数与小数** | `sin` / `cos` / `tan` / `sqrt` / `exp` / `log` / `ln` / `pi` / `E` / `I` / `oo` 与 `1.5` 这类写法一律报错并说明原因 | sympy 会接受它们。对**游戏本身的输入**（整数、分数、字母多项式）没有任何影响；只有用户手动输入 `sqrt(2)` 时才表现为"报错"而不是"接受" |
| **JSON 写出的换行符** | `json.cpp` 用 `WriteFile` 二进制写出，换行是 **LF**；Python 的 `open(path, 'w', encoding='utf-8')` 是文本模式，Windows 上写 **CRLF** | 两者都是合法 JSON、互相都能正确解析，**两个版本仍可共用存档**；只有"逐字节比较"时需要把换行归一化（`test_demo.cpp` 里的 `normalizeNewlines()`） |
| **`reduceContent()` 的内部约分** | 求秩时会把分子分母共有的**数值内容**约掉（纯为控制中间表达式规模的内部运算，不用于显示） | sympy 不做这种约分。它不改变值、也不改变秩，只是让 C++ 侧的中间结果更小；打印出来的表达式仍然保持"未约分"的样子 |
| **`simplify()` 是恒等操作** | 本实现构造时即完成归一，因此 `simplify()` 直接返回自身 | sympy 的 `simplify` 会做更多代数变换。对本游戏用到的输入，两者结果一致；`simplify()` 这个名字只是为了与原文的调用位置对齐 |
| **`matrixRank` 的消元顺序** | 本实现用"先按行消分母 + 无分式消元" | 与 sympy 内部的消元策略不同，但**秩的定义是唯一的**，全部 150 条 `RANK` 向量逐一相等 |

### 11.4 未实现的部分

v1.4 的文档在这里列的是"v1.6/v1.7 新增、尚未移植"的内容。**这些现在都已经实现了**：

| 曾经的待办 | 现状 |
|---|---|
| sympy 符号运算 | ✅ 用自研有理函数内核实现（`expr.*`、`matrixRank`） |
| 第四个模式 demo 模式 | ✅ `game_mode4.*`（970 行）+ `test_demo.cpp`（1256 行） |
| `help_texts.py` 帮助文本集中管理 | ✅ `help_texts.*` |
| 设置项（全屏、显示边框） | ✅ `gamesettings.h` + `ProgressStore` 的 `settings` 字段 + `SettingsWindow` |
| 界面细节调整（启动器垂直居中、步骤记录可撤销等） | ✅ 启动器居中最化、结构化步骤 + 同步撤销、`Ctrl+0` 选第 10 行、阶数上限 10 |

因此当前 C++ 版的功能面与 v1.7 **完全对齐**。仍然**有意不做**的只有：

- **不引入真正的计算机代数系统**。若将来要支持 `sin` / `sqrt` / 因式分解 / 符号化简，需要的是一个完整的 CAS，而不是在 `Expr` 上打补丁——超出课程设计范围；
- **不做 Python 版没有的东西**（多语言、主题切换、网络对战等），见下一章。

---

## 12. 可扩展方向

1. **新增游戏模式**：若模式是"n×n 方阵 + 行变换 + 有通关条件"，继承 `GameBase`，实现 `refreshDisplayImpl()` / `checkWin()` 两个函数，再在 `launcher` 里加一个按钮即可；若像演示模式那样差异较大（任意 m×n、无通关条件），就照 `game_mode4.*` 的样子单独实现——**这也是上游原程序的选择**。

2. **矩阵阶数上限**：目前上限 10 有三处：`GameBase` 的 `min(n, 10)`、启动器的 `orderForPass()` 与 `askInteger(..., 1, 10, ...)`。改成别的值需要同时改这三处，因为"阶数"同时受"关卡公式"和"输入对话框范围"约束。

3. **数值类型泛化**：`Matrix` 内部是 `vector<vector<Expr>>`，而 `Expr` 的分母/分子又建立在 `Fraction` 上。若要换成浮点或任意精度整数，`Expr` 是最合适的切入点（它已经是唯一对外暴露的元素类型），不需要动 `Matrix` 以上的任何代码。

4. **符号内核的增强**：`Polynomial` 是一个"稀疏、无排序优化"的表示，`map<Monomial, Fraction>` 的乘法是朴素双重循环。若要跑更大的符号矩阵，可以引入单项式全序 + 提前剪枝、或在 `matrixRank` 里换用 Bareiss 算法。目前 10 阶以内、元素为短表达式的场景已足够（7 秒跑完全部语料）。

5. **存档格式升级**：`json.*` 已经是一个完整的读写器，加字段非常直接（`progress.cpp` 里加一个 `set` + 一个 `has` 分支即可）。同时 `json::parse` 对未知键是忽略的，向后兼容天然成立。

6. **界面主题**：所有配色集中在 `ui::color` 与 `ui::matrixcolor` 两个命名空间里，改主题只需改这几行常量。

7. **国际化**：界面文字目前是硬编码的宽字符串字面量，帮助文本集中在 `help_texts.cpp`。若要支持多语言，可以照 `help::Mode` 的做法把其余文本也集中成"id → 文本"的表。

8. **测试向 v1.7 原程序的**行为**对齐**：现在 `test_game` / `test_demo` 是"对着代码写的断言"，而 `test_expr` / `test_math` 是"对着另一份实现回放向量"。若要进一步收紧，可以像 `test_math` 那样为游戏状态机也生成"Python 驱动 + 向量回放"的对照测试（`demo_reference.json` 已经是一个雏形）。

---

## 附录：文件清单速查

### A.1 核心代码（`cpp/include` + `cpp/src`）

| 层 | 文件 | 行数 | 一句话职责 |
|---|---|---|---|
| 基础 | `fraction.h` / `.cpp` | 83 / 240 | 精确有理数，替代 `fractions.Fraction` |
| 基础 | `expr.h` / `.cpp` | 143 / 691 | 精确有理函数：多项式、解析、sympy 风格打印 |
| 基础 | `matrix.h` / `.cpp` | 102 / 255 | 矩阵类型 + 求秩 + 六种初等行变换 + 可逆性 |
| 基础 | `textutil.h` / `.cpp` | 27 / 43 | UTF-8 ↔ UTF-16 |
| 基础 | `json.h` / `.cpp` | 120 / 838 | 与 CPython 逐字节一致的 JSON 读写 |
| 基础 | `help_texts.h` / `.cpp` | 61 / 367 | 五份帮助文本 + 统一帮助窗口 |
| 基础 | `gamesettings.h` | 23 | 设置结构（`fullscreen` / `showBorder`） |
| 基础 | `progress.h` / `.cpp` | 71 / 205 | 关卡进度与设置存档 |
| 界面 | `win32ui.h` / `.cpp` | 265 / 900 | Win32 控件封装、消息循环、全局键盘、最大化/全屏 |
| 界面 | `matrixgrid.h` / `.cpp` | 85 / 104 | 矩阵单元格网格、行高亮、灰列 |
| 游戏 | `gamebase.h` / `.cpp` | 147 / 422 | 行变换游戏基类（状态机核心） |
| 游戏 | `game_mode1.h` / `.cpp` | 41 / 128 | 化简模式 |
| 游戏 | `game_mode2.h` / `.cpp` | 44 / 202 | 复原模式 |
| 游戏 | `game_mode3.h` / `.cpp` | 104 / 437 | 求逆模式 + 自定义矩阵编辑器 |
| 游戏 | `game_mode4.h` / `.cpp` | 255 / 970 | 演示模式 + 编辑器 + 存档管理窗口 |
| 应用 | `launcher.h` / `.cpp` | 95 / 503 | 启动器、进度/设置、关卡推进、窗口生命周期 |
| 应用 | `main.cpp` | 79 | 程序入口 |
| | **小计** | **1666 + 6390 = 8056** | 16 个头文件 + 16 个 .cpp |

### A.2 测试（`cpp/tests`）

| 文件 | 行数 | 说明 |
|---|---:|---|
| `test_expr.cpp` | 189 | 符号内核 1072 项对照测试（vs sympy 1.14） |
| `test_math.cpp` | 187 | 数值内核 3726 项对照测试（vs v1.4 `common.py`） |
| `test_game.cpp` | 1432 | 游戏逻辑 408 项测试 |
| `test_demo.cpp` | 1256 | 演示模式 194 项测试 |
| `test_json.cpp` | 452 | JSON 序列化逐字节对照（需 Python 驱动） |
| `test_json_fuzz.cpp` | 202 | 随机语料往返测试（需 Python 生成） |
| `test_json_roundtrip.cpp` | 90 | 存档跨语言往返小工具 |
| `test_help.cpp` | 153 | 帮助文本无损导出（需 Python 比对） |
| `capture_ui.cpp` | 194 | 界面自绘为图片（目视检查） |
| | **小计** | **4155** |

### A.3 合计

| 项目 | 行数 |
|---|---:|
| C++ 核心（`cpp/include` + `cpp/src`） | **8056** |
| 自动化测试（`cpp/tests/*.cpp`） | **4155** |
| **总计** | **12211** |

| 测试程序 | 断言数 |
|---|---:|
| `test_expr` | 1072 |
| `test_math` | 3726 |
| `test_game` | 408 |
| `test_demo` | 194 |
| **合计** | **5400（0 失败）** |

| 测试向量 / 参照文件 | 行数 / 大小 |
|---|---:|
| `cpp/tests/expr_vectors.txt` | 2031 行（其中 958 条仅显示形式不同） |
| `cpp/tests/math_vectors.txt` | 3409 行 |
| `cpp/tests/demo_reference.json` | 55 行（CPython 参照输出） |
