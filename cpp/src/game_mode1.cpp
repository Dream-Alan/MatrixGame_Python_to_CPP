// =============================================================================
//  game_mode1.cpp —— 化简模式实现
// =============================================================================
#include "game_mode1.h"

#include "textutil.h"

namespace lag {

namespace {

// 原 common.adjust_single_window(master, n)：
//     cell_width_px = 80; cell_height_px = 45; margin = 60
//     win_width  = max(450, n*cell_width_px + margin)
//     win_height = max(450, n*cell_height_px + margin + 80)
const int kCellWidthPx  = 80;
const int kCellHeightPx = 45;

int windowWidthFor(int n)  { return (n * kCellWidthPx + 60 > 450) ? n * kCellWidthPx + 60 : 450; }
int windowHeightFor(int n) { return (n * kCellHeightPx + 140 > 450) ? n * kCellHeightPx + 140 : 450; }

std::unique_ptr<ui::Window> makeWindow(int n) {
    std::unique_ptr<ui::Window> window(new ui::Window());
    window->create(L"化简模式 - " + toWString(n) + L"阶矩阵化为单位矩阵",
                   windowWidthFor(n), windowHeightFor(n), false);
    return window;
}

}  // namespace

// -----------------------------------------------------------------------------
//  构造：对应 SimplifyGame.__init__ + after_init
// -----------------------------------------------------------------------------
SimplifyGame::SimplifyGame(int n, const GameSettings& settings, bool /*practice*/)
    : GameBase(makeWindow(n), n, settings, help::Mode::Simplify) {
    boards_.resize(1);                   // 只有一个矩阵参与行变换

    // 左上角 ↺ 重新出题（Arial 14，place(relx=0, x=10, y=10, anchor='nw')）
    ui::Style resetStyle;
    resetStyle.pointSize = 14;
    resetStyle.bg = ui::color::kWhite;
    resetStyle.fg = ui::color::kTextDark;
    resetButton_ = win_->addButton(L"↺", 10, 10, 34, 34,
                                   [this]() { resetLevel(); }, resetStyle);

    buildDefaultButtons();               // 右上角 ? 与右下角 返回主界面
    installKeyHandler();
    installResizeHandler();                 // 对应 master.bind_all('<Key>', ...)

    newGame();                           // 生成第一道题并绘制矩阵
    applyWindowMode();                   // 全屏或最大化
}

// -----------------------------------------------------------------------------
//  对应 new_game()：
//      self.matrix = generate_invertible_matrix(self.n)
//      self.current_row = None; self.last_row = None
//      self.history.clear(); self.redo_stack.clear()
//      self.reset_a_d_record(); self.refresh_display()
// -----------------------------------------------------------------------------
void SimplifyGame::newGame() {
    boards_[0] = generateInvertibleMatrix(n_);
    currentRow_ = kNoRow;
    lastRow_    = kNoRow;
    history_.clear();
    redoStack_.clear();
    resetAdRecord();
    refreshDisplayImpl();
}

void SimplifyGame::resetLevel() {
    newGame();
}

// -----------------------------------------------------------------------------
//  矩阵显示：n×n 单元格居中排布
// -----------------------------------------------------------------------------
void SimplifyGame::refreshDisplayImpl() {
    if (!gridReady_ || grid_.rows() != n_) {
        layoutWidgets();
        gridReady_ = true;
    }
    grid_.update(boards_[0], currentRow_, lastRow_, true);
}

// -----------------------------------------------------------------------------
//  客户区尺寸变化后重新排版
//  窗口在构造末尾会被最大化或切成全屏，客户区比创建时大得多；
//  用户之后也可以缩放窗口，因此统一在这里重建网格位置。
// -----------------------------------------------------------------------------
void SimplifyGame::relayout() {
    if (!gridReady_) return;          // 构造还没完成，忽略
    layoutWidgets();
    refreshDisplayImpl();
}

void SimplifyGame::layoutWidgets() {
    const int w = win_->width();
    const int h = win_->height();

    // 水平居中；垂直方向上在"顶部按钮以下、返回按钮以上"的区间里居中
    const int gridW = n_ * kCellWidthPx;
    const int gridH = n_ * kCellHeightPx;
    const int originX = (w - gridW) / 2;
    int originY = 56 + (h - 56 - 66 - gridH) / 2;
    if (originY < 56) originY = 56;

    grid_.create(win_, originX, originY, n_, n_,
                 kCellWidthPx, kCellHeightPx, matrixCellFontSize(n_),
                 settings_.showBorder, true,
                 [this](int row) { selectRow(row, true); });
}

// -----------------------------------------------------------------------------
//  对应 check_win()：
//      if is_identity(self.matrix):
//          messagebox.showinfo("胜利", f"恭喜！{self.n}阶矩阵已化为单位矩阵。")
//          return True
// -----------------------------------------------------------------------------
bool SimplifyGame::checkWin() {
    if (isIdentity(boards_[0])) {
        win_->info(L"恭喜！" + toWString(n_) + L"阶矩阵已化为单位矩阵。", L"胜利");
        return true;
    }
    return false;
}

}  // namespace lag
