// =============================================================================
//  gamebase.h —— 三种（+演示模式之外的）行变换游戏共用的基类
// -----------------------------------------------------------------------------
//  对应原 v1.7 common.py 里的 class GameBase。
//
//  v1.4 -> v1.7 的主要变化：
//    * 阶数上限由 15 降为 10（self.n = min(n, 10)）
//    * 新增 settings（show_border / fullscreen），由外部传入
//    * 帮助窗口改为统一的 help_texts.show_help(master, help_mode)
//    * Ctrl+0 可以选中第 10 行（阶数 ≥ 10 时）
//    * 操作后只更新受影响的单元格（update_cell）
//
//  本实现仍然沿用 v1.4 版引入的 boards_ 抽象：把"要同步施加行变换的矩阵"
//  统一成一张列表（化简/复原 1 张，求逆 2 张），于是 undo/redo、a/d 连击、
//  六种行变换、选行逻辑只需要一份实现；矩阵的显示交给 MatrixGrid，
//  它本身只更新变化的单元格，效果与 v1.7 的 update_cell 一致。
// =============================================================================
#ifndef LAG_GAMEBASE_H
#define LAG_GAMEBASE_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gamesettings.h"
#include "help_texts.h"
#include "matrix.h"
#include "matrixgrid.h"
#include "win32ui.h"

namespace lag {

// 未选中任何行（对应 Python 里的 None）
const int kNoRow = -1;

class GameBase {
public:
    virtual ~GameBase();

    // 通关后由启动器接管进度推进（等价于原程序对 check_win 的猴子补丁）
    using WinHook = std::function<void()>;
    void setWinHook(WinHook hook) { winHook_ = std::move(hook); }

    int  order() const { return n_; }
    const GameSettings& settings() const { return settings_; }
    ui::Window* window() const { return win_; }

    // 键盘入口，对应 on_key_press(event)；返回 true 表示按键已被消费
    bool onKeyPress(wchar_t key, bool ctrl);

    // 对应 back_to_main()：关闭游戏窗口
    virtual void backToMain();

    // ---- 只读状态访问（供自动化测试与调试查看）----------------------------
    const Matrix& board(std::size_t index) const { return boards_[index]; }
    std::size_t boardCount() const { return boards_.size(); }
    int  currentRow()  const { return currentRow_; }
    int  lastRow()     const { return lastRow_; }
    std::size_t historySize() const { return history_.size(); }
    std::size_t redoSize()    const { return redoStack_.size(); }

protected:
    // 基类接管窗口的所有权，派生类构造时创建好传进来
    GameBase(std::unique_ptr<ui::Window> window, int n,
             const GameSettings& settings, help::Mode helpMode);

    // ---- 子类必须实现 -----------------------------------------------------
    virtual void refreshDisplayImpl() = 0;   // 重画矩阵（对应 refresh_display）
    virtual bool checkWin() = 0;             // 通关检测（内部负责弹窗）

    // 子类可覆写：记录一次行变换。求逆模式用它生成"操作步骤"，
    // 步骤编号是显示时动态算出来的，因此撤销/重做之后编号仍然连续
    // （对应 v1.7 的 operations 结构化记录 + format_operations）。
    //   kind   : L"swap" / L"divide" / L"multiply" / L"negate" / L"add" / L"subtract"
    //   factor : 乘除因子（其它操作为 0）
    //   row/other : 1 起始的行号
    virtual void logStep(const wchar_t* kind, int factor, int row, int other) {
        (void)kind; (void)factor; (void)row; (void)other;
    }

    // ---- 公共界面元素 -----------------------------------------------------
    void buildDefaultButtons();       // 右上角 "?" 与右下角 "返回主界面"
    // 按当前客户区尺寸重新摆放上面两个按钮。它们的位置依赖 width()/height()，
    // 而窗口创建时还是小尺寸、随后才最大化/全屏，所以尺寸一变就得重摆。
    void layoutDefaultButtons();
    void installKeyHandler();         // 对应 master.bind_all('<Key>', ...)
    void applyWindowMode();           // 按设置应用"全屏"或"最大化"，并重新排版
    void installResizeHandler();      // 让窗口尺寸变化时自动重新排版
    // 客户区尺寸变化后重建控件位置（子类覆写）；构造未完成时会被忽略
    virtual void relayout() {}

    // ---- 六种初等行变换：对 boards_ 中每个矩阵同步施加 --------------------
    enum class Op { SwapRows, Add, Sub, Scale, Divide, Negate };
    void applyOp(Op op, int a, int b = -1, const Expr& factor = Expr(1));

    // ---- 与原程序同名的方法 ----------------------------------------------
    void resetAdRecord();
    // 这三个是虚函数：求逆模式的操作步骤列表也要随撤销/重做一起回退，
    // 因此 InverseGame 覆写它们，额外维护一份同步的历史栈。
    virtual void saveState();
    virtual void undo();
    virtual void redo();
    void handleAKey();
    void handleDKey();
    void handleFKey();
    void moveUp();
    void moveDown();
    void swapWithLast();
    void subtractLast();
    void addLast();
    void selectRow(int rowIndex, bool fromMouse = true);

    // 所有会写历史记录的操作，最后统一调用：刷新 -> 判胜 -> 通知启动器。
    // 注意 winHook_ 可能销毁本对象，因此它必须是操作方法的最后一步。
    void finishOperation();

    // ---- 状态（与原 Python 的同名属性一一对应）---------------------------
    ui::Window* win_ = nullptr;
    int n_ = 2;
    GameSettings settings_;
    help::Mode helpMode_ = help::Mode::Main;

    // 参与行变换的矩阵。化简/复原模式 1 个；求逆模式是 {左, 右}
    std::vector<Matrix> boards_;

    int currentRow_ = kNoRow;                    // 原 current_row
    int lastRow_    = kNoRow;                    // 原 last_row
    std::vector<std::vector<Matrix>> history_;    // 原 history
    std::vector<std::vector<Matrix>> redoStack_;  // 原 redo_stack

    wchar_t lastOpType_   = 0;                   // 原 last_op_type ('a'/'d'/None)
    int     lastOpFactor_ = 0;                   // 原 last_op_factor
    int     lastOpRow_    = kNoRow;              // 原 last_op_row

private:
    void uninstallKeyHandler();

    std::unique_ptr<ui::Window> windowOwner_;
    std::vector<HWND>           defaultButtons_;
    WinHook winHook_;
    bool    keyHandlerInstalled_ = false;
};

}  // namespace lag

#endif  // LAG_GAMEBASE_H
