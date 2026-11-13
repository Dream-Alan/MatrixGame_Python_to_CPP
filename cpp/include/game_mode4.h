// =============================================================================
//  game_mode4.h —— 演示模式（对应原 v1.7 demo_mode.py 的 DemoGame）
// -----------------------------------------------------------------------------
//  演示模式在 v1.7 里**不是** common.GameBase 的派生类：它支持任意 m×n 矩阵
//  （1~10 行 × 1~10 列）、没有通关条件，还多了"自定义 / 保存 / 存档界面"三件事，
//  于是原程序在 demo_mode.py 里把键盘处理、历史记录、a/d 连击又抄了一份。
//
//  这里保持同样的结构：DemoGame 自己实现那套状态机，不继承 GameBase。
//  好处是逻辑与原文件能一行一行对照；代价是 GameBase 里那些公共代码无法复用。
//
//  与原程序的对应关系：
//      __init__            -> DemoGame(rows, cols, settings)
//      new_random_matrix   -> newRandomMatrix
//      load_matrix         -> loadMatrix
//      customize_matrix    -> customizeMatrix + MatrixEditor
//      save_matrix(_to_file) -> saveMatrix / saveMatrixToFile
//      open_archive        -> openArchive + ArchiveWindow
//      refresh_display     -> refreshDisplay
//      on_key_press        -> onKeyPress
//      start_demo_mode     -> startDemoMode
//
//  非方阵的关键约定：
//      active_cols = min(rows, cols)，列下标 >= active_cols 的列是"额外列"，
//      用浅灰底 (#f0f0f0) 绘制；被选中的行**整行**（含额外列）高亮成
//      绿/黄 —— 原程序的顺序是"先取灰底，后判高亮"，此处必须一样。
// =============================================================================
#ifndef LAG_GAME_MODE4_H
#define LAG_GAME_MODE4_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gamesettings.h"
#include "json.h"
#include "matrix.h"
#include "matrixgrid.h"
#include "win32ui.h"

namespace lag {

class DemoGame;

// =============================================================================
//  DemoMatrixEditor —— "自定义矩阵"编辑窗口
//  原 customize_matrix() 里的 Toplevel：
//      rows×cols 个 Entry（width=10, Arial 12，预填 fmt(val)）
//      + 一行灰色提示（"可输入整数、分数(如-3/4)或含字母表达式(如2*a+1)。..."）
//      + "保存"按钮
//  与原程序一样**不检查可逆性**（演示模式的矩阵可以是奇异的）。
//  保存成功后回调 onSaved，由 DemoGame 接管状态（清历史、刷新显示）。
//
//  命名说明：求逆模式（game_mode3.h）已有一个 MatrixEditor，那个只处理 n×n
//  方阵且要求可逆；演示模式要支持任意 m×n，因此是独立的一份实现。
// =============================================================================
class DemoMatrixEditor : public ui::Window {
public:
    using SaveHandler = std::function<void(const Matrix&)>;

    DemoMatrixEditor(int rows, int cols, const Matrix& initial, SaveHandler onSaved);

    // 供测试查询：本窗口是否真的创建过编辑框
    bool hasEntries() const { return !entries_.empty(); }
    HWND entryAt(int row, int col) const;
    // 直接触发"保存"（等价于点按钮）。供无界面测试驱动，正常路径由按钮调用。
    void submitForTest() { submit(); }

private:
    void submit();

    int rows_ = 0;
    int cols_ = 0;
    SaveHandler onSaved_;
    std::vector<std::vector<HWND>> entries_;
};

// =============================================================================
//  ArchiveWindow —— "存档管理"窗口（500×400）
//  原 open_archive() 里的 Toplevel：Listbox + 滚动条（Windows 的 ListBox 自带
//  WS_VSCROLL，不必再单独摆一个控件）+ 重命名/删除/加载/关闭 四个按钮。
//  数据由 DemoGame 持有（archiveRows_），窗口只负责显示与回调。
// =============================================================================
class ArchiveWindow : public ui::Window {
public:
    ArchiveWindow(DemoGame* game);

    // 供测试查询
    HWND listBox() const { return list_; }

private:
    void buildList();
    void renameSelected();
    void deleteSelected();
    void loadSelected();

    DemoGame* game_ = nullptr;
    HWND list_ = nullptr;
};

// =============================================================================
//  DemoGame
// =============================================================================
class DemoGame {
public:
    // rows/cols：矩阵行数与列数（1~10）。
    // 窗口由本类自己创建，并按 settings 决定"最大化"还是"全屏"。
    DemoGame(int rows, int cols, const GameSettings& settings);
    ~DemoGame();

    DemoGame(const DemoGame&) = delete;
    DemoGame& operator=(const DemoGame&) = delete;

    ui::Window* window() const { return win_.get(); }

    // ---- 尺寸与选中状态 ---------------------------------------------------
    int rows() const { return rows_; }
    int cols() const { return cols_; }
    // 方阵部分的列数（原 active_cols = min(rows, cols)，每次 refresh_display 重算）。
    // 列下标 >= activeCols() 的列用浅灰底显示。
    int activeCols() const { return active_cols_; }
    int currentRow() const { return currentRow_; }
    int lastRow() const { return lastRow_; }

    // ---- 矩阵内容 ---------------------------------------------------------
    // 单元格显示的文字就是 common.fmt(val)，在 C++ 里即 Expr::toString()
    const Matrix& matrix() const { return matrix_; }
    std::string matrixText() const { return matrix_.toString(); }

    // ---- 历史记录 ---------------------------------------------------------
    // 演示模式只有一张矩阵，因此历史栈就是"矩阵的快照"，与 Python 的
    // history = [deepcopy(mat), ...] 一一对应。
    std::size_t historySize() const { return history_.size(); }
    std::size_t redoSize() const { return redoStack_.size(); }

    // ---- 键盘。对应 on_key_press(event)；返回 true 表示按键已被消费 -------
    bool onKeyPress(wchar_t key, bool ctrl);

    // ---- 原程序里的公开方法（测试与调试需要）------------------------------
    void newRandomMatrix();
    bool loadMatrix(const Matrix& mat);        // 行列不匹配时弹窗并返回 false
    void selectRow(int rowIndex, bool fromMouse = true);
    void resetAdRecord();
    void undo();
    void redo();
    void saveMatrixToFile(const std::wstring& name);

    // "自定义矩阵"按钮：打开编辑窗口（与求逆模式的编辑器同一套写法）
    void customizeMatrix();
    DemoMatrixEditor* editor() { return editor_.get(); }

    // "保存矩阵"按钮：先 askString 问名称，再写存档
    void saveMatrix();
    // "存档界面"按钮
    void openArchive();
    // 右上角 "?" 按钮
    void openHelp();
    // 右下角 "返回主界面"
    void backToMain();

    // 供测试使用的钩子：覆盖 askString（静默模式下它一律返回"取消"，
    // 于是保存 / 重命名这两条路径无法在无界面测试里走通）。
    // 参数与 ui::Window::askString 完全一致；未设置时走真正的输入框。
    using PromptHook = std::function<bool(const std::wstring& title,
                                          const std::wstring& prompt,
                                          std::wstring& value,
                                          const std::wstring& initial)>;
    void setPromptHook(PromptHook hook) { promptHook_ = std::move(hook); }

    // ---- 存档文件（saved_matrices.json，与 exe 同目录）--------------------
    const std::wstring& savePath() const { return savePath_; }
    // 读文件并解析成 {name, rows, cols, matrix} 列表；文件不存在或损坏时返回 false
    bool loadArchive();
    const std::vector<json::Value>& archiveRows() const { return archiveRows_; }

    // 存档界面用到的三个操作（改名 / 删除 / 写回）。
    // 放在公开区是因为"存档管理"窗口是一个独立的类，它只持有 DemoGame*；
    // 原程序里这三个动作是 Toplevel 内部的闭包，直接改外层函数的 items 列表。
    bool promptName(const std::wstring& title, const std::wstring& prompt,
                    std::wstring& value, const std::wstring& initial = L"");
    bool renameArchiveRow(std::size_t index, const std::wstring& newName);
    bool removeArchiveRow(std::size_t index);
    // 把存档列表写回文件（对应 json.dump([it[1] for it in items], f, ...)）
    bool writeArchive();

private:
    void buildUi(const GameSettings& settings);
    void installKeyHandler();
    void applyWindowMode(const GameSettings& settings);
    // 对应 refresh_display：刷新单元格文字与底色
    void refreshDisplay();
    // 客户区尺寸变化后重新排版（窗口会被最大化或切成全屏）
    void relayout();

    void handleAKey();
    void handleDKey();
    void handleFKey();
    void moveUp();
    void moveDown();
    void swapWithLast();
    void subtractLast();
    void addLast();

    void saveState();
    // 覆盖确认；默认走 ui::Window::confirm（yes/no 消息框）
    bool askOverwrite(const std::wstring& name);

    // ---- 状态（与原 Python 的同名属性一一对应）----------------------------
    std::unique_ptr<ui::Window> win_;
    int rows_ = 1;
    int cols_ = 1;
    int active_cols_ = 1;                 // 原 active_cols
    Matrix matrix_;                       // 原 matrix（sympy 元素 -> Expr）
    int currentRow_ = -1;                 // 原 current_row（None -> -1）
    int lastRow_ = -1;                    // 原 last_row
    std::vector<Matrix> history_;         // 原 history
    std::vector<Matrix> redoStack_;       // 原 redo_stack

    // a/d 连续操作记录
    wchar_t lastOpType_ = 0;              // 原 last_op_type（None -> 0）
    int     lastOpFactor_ = 0;            // 原 last_op_factor
    int     lastOpRow_ = -1;              // 原 last_op_row

    MatrixGrid grid_;
    int gridOriginX_ = 0;              // 当前网格左上角（随客户区居中）
    int gridOriginY_ = 0;
    HWND customButton_  = nullptr;
    HWND saveButton_    = nullptr;
    HWND archiveButton_ = nullptr;
    HWND helpButton_    = nullptr;
    HWND backButton_    = nullptr;

    std::unique_ptr<DemoMatrixEditor> editor_;
    std::unique_ptr<ArchiveWindow> archive_;

    std::wstring savePath_;
    std::vector<json::Value> archiveRows_;

    PromptHook promptHook_;
    bool keyHandlerInstalled_ = false;
};

// =============================================================================
//  对应 demo_mode.start_demo_mode(main_window, settings)：
//      先问行数（标题"行数"），取消返回 nullptr；
//      再问列数（标题"列数"），取消返回 nullptr；
//      列数大于行数时先提示一句"行变换仅对前 rows 列方阵部分有意义"；
//      然后创建游戏窗口并返回（窗口的显示/最大化由调用方负责，与原程序里
//      main_window.withdraw() 之后才 deiconify 的顺序一致）。
// =============================================================================
std::unique_ptr<DemoGame> startDemoMode(const GameSettings& settings);

}  // namespace lag

#endif  // LAG_GAME_MODE4_H
