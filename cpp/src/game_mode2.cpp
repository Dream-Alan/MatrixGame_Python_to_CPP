// =============================================================================
//  game_mode2.cpp —— 复原模式实现
// =============================================================================
#include "game_mode2.h"

#include "textutil.h"

namespace lag {

namespace {

// 原 common.adjust_double_window(master, n)：
//     cell_width_px = 50; cell_height_px = 40; margin_x = 250; margin_y = 180
//     win_width  = max(600, n*cell_width_px*2 + margin_x)
//     win_height = max(500, n*cell_height_px + margin_y)
//     再与「屏幕尺寸 - 50」取小
const int kCellWidthPx  = 50;
const int kCellHeightPx = 40;

int windowWidthFor(int n) {
    int w = n * kCellWidthPx * 2 + 250;
    if (w < 600) w = 600;
    const int screen = GetSystemMetrics(SM_CXSCREEN);
    if (w > screen) w = screen - 50;
    return w;
}

int windowHeightFor(int n) {
    int h = n * kCellHeightPx + 180;
    if (h < 500) h = 500;
    const int screen = GetSystemMetrics(SM_CYSCREEN);
    if (h > screen) h = screen - 50;
    return h;
}

std::unique_ptr<ui::Window> makeWindow(int n) {
    std::unique_ptr<ui::Window> window(new ui::Window());
    window->create(L"复原模式 - " + toWString(n) + L"阶矩阵恢复目标矩阵",
                   windowWidthFor(n), windowHeightFor(n), false);
    return window;
}

}  // namespace

// -----------------------------------------------------------------------------
//  构造：对应 RestoreGame.__init__ + after_init
//  （原程序把左右两个矩阵放进一个整体居中的 container 里）
// -----------------------------------------------------------------------------
RestoreGame::RestoreGame(int n, const GameSettings& settings, bool /*practice*/)
    : GameBase(makeWindow(n), n, settings, help::Mode::Restore) {
    boards_.resize(1);                   // 只有"当前矩阵"参与行变换，目标矩阵是参照物

    const int w = win_->width();
    const int gridW = n_ * kCellWidthPx;
    const int leftX  = (w / 2 - gridW) / 2;                 // 左半边居中
    const int rightX = w / 2 + (w / 2 - gridW) / 2;         // 右半边居中

    ui::Style resetStyle;
    resetStyle.pointSize = 14;
    resetStyle.bg = ui::color::kWhite;
    resetStyle.fg = ui::color::kTextDark;
    targetResetButton_ = win_->addButton(L"↺", leftX, 24, 34, 34,
                                         [this]() { resetTarget(); }, resetStyle);
    currentResetButton_ = win_->addButton(L"↺", rightX, 24, 34, 34,
                                          [this]() { resetCurrent(); }, resetStyle);

    buildDefaultButtons();
    installKeyHandler();
    installResizeHandler();

    newGame();
    applyWindowMode();
}

// -----------------------------------------------------------------------------
//  对应 new_game()：
//      循环生成随机可逆矩阵，直到与上一次的目标矩阵不同
//      self.matrix = create_identity(self.n)   # 当前矩阵重置为单位阵
//      清空历史与选中状态
// -----------------------------------------------------------------------------
void RestoreGame::newGame() {
    for (;;) {
        Matrix candidate = generateInvertibleMatrix(n_);
        if (!hasLastTarget_ || !matricesEqual(candidate, lastTarget_)) {
            target_        = candidate;
            lastTarget_    = candidate;
            hasLastTarget_ = true;
            break;
        }
    }
    boards_[0] = Matrix::identity(n_);
    currentRow_ = kNoRow;
    lastRow_    = kNoRow;
    history_.clear();
    redoStack_.clear();
    resetAdRecord();
    refreshDisplayImpl();
}

// -----------------------------------------------------------------------------
//  对应 reset_target()：只重新随机目标矩阵（保证与当前目标不同）
// -----------------------------------------------------------------------------
void RestoreGame::resetTarget() {
    for (;;) {
        Matrix candidate = generateInvertibleMatrix(n_);
        if (!matricesEqual(candidate, target_)) {
            target_        = candidate;
            lastTarget_    = candidate;
            hasLastTarget_ = true;
            break;
        }
    }
    refreshDisplayImpl();
}

// -----------------------------------------------------------------------------
//  对应 reset_current()：当前矩阵恢复为单位阵，并清空历史
// -----------------------------------------------------------------------------
void RestoreGame::resetCurrent() {
    boards_[0] = Matrix::identity(n_);
    currentRow_ = kNoRow;
    lastRow_    = kNoRow;
    history_.clear();
    redoStack_.clear();
    resetAdRecord();
    refreshDisplayImpl();
}

// -----------------------------------------------------------------------------
//  界面：左目标矩阵（只显示）、右当前矩阵（可点击选中行）
// -----------------------------------------------------------------------------
void RestoreGame::refreshDisplayImpl() {
    if (!gridReady_ || currentGrid_.rows() != n_) {
        layoutWidgets();
        gridReady_ = true;
    }
    targetGrid_.update(target_, kNoRow, kNoRow, false);          // 目标矩阵不染色、不可点
    currentGrid_.update(boards_[0], currentRow_, lastRow_, true);
}

// -----------------------------------------------------------------------------
//  客户区尺寸变化后重新排版
//  窗口在构造末尾会被最大化或切成全屏，客户区比创建时大得多；
//  用户之后也可以缩放窗口，因此统一在这里重建网格位置。
// -----------------------------------------------------------------------------
void RestoreGame::relayout() {
    if (!gridReady_) return;          // 构造还没完成，忽略
    layoutWidgets();
    refreshDisplayImpl();
}

void RestoreGame::layoutWidgets() {
    const int w = win_->width();
    const int h = win_->height();
    const int gridW = n_ * kCellWidthPx;
    // 原程序是 left_frame / right_frame 各自 pack(side='left', padx=20)，
    // 外层容器再 place(relx=0.5, rely=0.5, anchor='center')：
    //   两栏之间 = 20 + 20 = 40，容器两侧各留 20，整块内容水平居中。
    // 不能按 w/4 与 3w/4 摆——窗口最大化后两栏会被推到屏幕左右两侧，
    // 与原程序“两栏紧挨着居中”的观感完全不同。
    const int kGap = 40;
    const int kMargin = 20;
    const int totalW = 2 * gridW + kGap + 2 * kMargin;
    int leftX = (w - totalW) / 2 + kMargin;
    if (leftX < 4) leftX = 4;
    const int rightX = leftX + gridW + kGap;

    // 原程序把左右两栏放进一个 place(relx=0.5, rely=0.5, anchor='center') 的
    // 容器里，整块内容位于窗口正中。这里按同样方式垂直居中
    // （块高 = ↺ 按钮 34 + 间距 16 + 网格 n*40）。
    const int blockH = 34 + 16 + n_ * kCellHeightPx;
    int buttonY = (h - blockH) / 2;
    if (buttonY < 20) buttonY = 20;
    const int gridY = buttonY + 34 + 16;

    win_->moveControl(targetResetButton_,  leftX,  buttonY, 34, 34);
    win_->moveControl(currentResetButton_, rightX, buttonY, 34, 34);

    const int font = matrixCellFontSize(n_);
    targetGrid_.create(win_, leftX, gridY, n_, n_,
                       kCellWidthPx, kCellHeightPx, font,
                       settings_.showBorder, false, nullptr);
    currentGrid_.create(win_, rightX, gridY, n_, n_,
                        kCellWidthPx, kCellHeightPx, font,
                        settings_.showBorder, true,
                        [this](int row) { selectRow(row, true); });
}

// -----------------------------------------------------------------------------
//  对应 check_win()：
//      if matrices_equal(self.matrix, self.target_matrix):
//          messagebox.showinfo("胜利", f"恭喜！{self.n}阶矩阵已复原为目标矩阵。")
// -----------------------------------------------------------------------------
bool RestoreGame::checkWin() {
    if (matricesEqual(boards_[0], target_)) {
        win_->info(L"恭喜！" + toWString(n_) + L"阶矩阵已复原为目标矩阵。", L"胜利");
        return true;
    }
    return false;
}

}  // namespace lag
