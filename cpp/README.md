# 线性代数小游戏 · C++ 版

由 Python + tkinter 版改写而来的 C++ + Win32 版本，功能与 **v1.7** 原版一致。

功能基准：GitHub 仓库 [`hhjjyyOVO/matrix`](https://github.com/hhjjyyOVO/matrix) main 分支的 head，
commit `fa6d7be7deffdc390be535395a95f1ed5779b111`，源码归档于 `..\Python原版源码\v1.7\`。

## 快速开始

```bat
cd cpp
build.bat
```

编译产物：`cpp\build\LinearAlgebraGame.exe`（静态链接，约 2.8 MB，无需任何运行时库）。
双击即可运行；进度文件 `game_progress.json` 会生成在 exe 同目录，**与原 Python 版的存档格式完全相同，可以直接沿用原有进度**。演示模式的矩阵存档是 `saved_matrices.json`。

## 运行测试

```bat
build.bat test
```

会依次构建并运行四个测试程序：

| 测试 | 内容 | 结果 |
|---|---|---|
| `test_expr` | 符号表达式内核与**真实 sympy 1.14** 的对照（2031 条向量） | 1072 项全部通过 |
| `test_math` | 数值内核与 v1.4 `common.py` 参照实现的对照（3409 条向量） | 3726 项全部通过 |
| `test_game` | 游戏逻辑（状态机 / 撤销 / 连击 / 通关 / 存档 / 符号自定义矩阵） | 408 项全部通过 |
| `test_demo` | 演示模式（灰列配色 / 存档 JSON / 存档界面 / 编辑器） | 194 项全部通过 |

合计 **5400 项断言，0 失败**。

`src/json.cpp` / `src/help_texts.cpp` 另有一组「与 CPython 逐字节一致」的对照测试，需要先装好 Python 3（仅用于生成参照输出）：

```bat
mingw32-make test-json
```

| 测试 | 内容 |
|---|---|
| `test_json` | 各类数据在紧凑 / 缩进两种模式下的输出、解析、转义、数值边界 |
| `test_json_fuzz` | 随机 JSON 的「解析 → 重新序列化」往返 |
| `compare_json.py` | 与真 Python `json.dumps` 的输出逐字节比较 |
| `roundtrip_progress.py` | Python 写存档 → C++ 读改回 → Python 再读，验证两个版本共用同一个文件 |
| `compare_help.py` | 五份帮助文本与 `help_reference.py` 逐字节比较 |

界面自绘（把窗口渲染成 BMP 供目视检查）：

```bat
build.bat capture
```

## 环境要求

* Windows
* 支持 C++17 的 MinGW-w64 g++（本项目在 g++ 8.1.0 下开发验证）
* 无任何第三方库依赖
* 只有 JSON / 帮助文本的逐字节对照测试需要 Python 3

若 g++ 不在 `PATH` 中，编辑 `build.bat` 顶部的 `MINGW_BIN`，或先设置同名环境变量。

也可以使用 `mingw32-make` 或 CMake 构建，见 `Makefile` 与 `CMakeLists.txt`。

## 目录说明

| 目录 / 文件 | 内容 |
|---|---|
| `include/` | 头文件（16 个，1666 行） |
| `src/` | 实现文件（16 个 .cpp，6390 行） |
| `tests/` | 自动化测试（9 个 .cpp，4155 行）、测试向量与生成/比对脚本 |
| `build.bat` | 一键编译 / 测试（Windows） |
| `Makefile` / `CMakeLists.txt` | 其它构建方式 |

## 与 Python 版的对应关系

| Python（v1.7） | C++ |
|---|---|
| `common.py` 的符号兼容层（sympy） | `expr.*`（自研精确有理函数内核）+ `matrixRank()` |
| `common.py` 的矩阵工具与 `GameBase` | `matrix.*` / `fraction.*` / `gamebase.*` |
| `help_texts.py` | `help_texts.*` |
| `main.py` | `launcher.*` / `progress.*` / `gamesettings.h` |
| `simplify_mode.py` / `restore_mode.py` / `inverse_mode.py` | `game_mode1.*` / `game_mode2.*` / `game_mode3.*` |
| `demo_mode.py` | `game_mode4.*`（**不**继承 `GameBase`，与原程序一致） |
| `json.dump` / `json.load` | `json.*`（逐字节对齐 CPython） |
| `tkinter` | `win32ui.*` / `matrixgrid.*` |

## 操作方式

* **选行**：鼠标点击矩阵中任意一格，或 `Ctrl + 数字 1..9`，或 `Ctrl + 0` 选第 10 行（阶数 ≥ 10 时）。当前行显示绿色，上一次选中的行显示黄色。
* **行变换**：

  | 键 | 含义 |
  |---|---|
  | `w` / `s` | 与上一行 / 下一行交换 |
  | `r` | 与上一次选中的行交换 |
  | `q` | 当前行减去上一次选中的行 |
  | `e` | 当前行加上上一次选中的行 |
  | `a` | 当前行除以 2；连按则先撤销上次除法，再除以 3、4、5…… |
  | `d` | 当前行乘以 2；连按则先撤销上次乘法，再乘以 3、4、5…… |
  | `f` | 当前行取负 |
  | `z` / `x` | 撤销 / 重做 |

* 右上角 `?` 查看操作说明，右下角 `返回主界面` 退出当前模式，左上角 `↺` 重新出题。
* 启动器右上角 `⚙️` 可切换**全屏**与**单元格边框**；全屏时按 `Esc` 退出全屏。

## 四种模式

| 模式 | 目标 | 关卡 |
|---|---|---|
| 化简模式 | 把随机可逆矩阵化为**单位矩阵** | 1–18 关，阶数 2→10 |
| 复原模式 | 把单位矩阵变成**目标矩阵** | 1–18 关，阶数 2→10 |
| 求逆模式 | 左侧化为单位阵，右侧得到**逆矩阵**（矩阵可自定义，支持 `2*a+1` 这类符号） | 无进度 |
| 演示模式 | 自由矩阵练习，无通关要求（任意 m×n，可自定义 / 保存 / 加载） | 无进度 |

化简与复原模式右侧另有 `练习` 按钮：输入阶数（1~10）独立练习，不改变通关进度。

更详细的设计与实现说明见 `..\文档\C++版代码结构说明.md`。
