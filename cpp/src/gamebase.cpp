// =============================================================================
//  gamebase.cpp —— 行变换游戏基类实现
// -----------------------------------------------------------------------------
//  这里的每个函数都能在原 v1.7 common.py 的 class GameBase 里找到对应物，
//  注释给出了原文片段以便逐条对照。
// =============================================================================
#include "gamebase.h"

#include "textutil.h"

namespace lag {

// =============================================================================
//  构造 / 析构
// =============================================================================
GameBase::GameBase(std::unique_ptr<ui::Window> window, int n,
                   const GameSettings& settings, help::Mode helpMode)
    : win_(window.get()),
      n_(n < 10 ? n : 10),                 // 原：self.n = min(n, 10)  最高 10 阶
      settings_(settings),
      helpMode_(helpMode),
      windowOwner_(std::move(window)) {}

GameBase::~GameBase() {
    uninstallKeyHandler();
}

void GameBase::uninstallKeyHandler() {
    if (keyHandlerInstalled_) {
        ui::setGlobalKeyHandler(nullptr);
        ui::setEscapeHandler(nullptr);
        keyHandlerInstalled_ = false;
    }
}

// -----------------------------------------------------------------------------
//  建立全局键盘响应
//
//  原来每个模式的 __init__ 里都有一句 master.bind_all('<Key>', self.on_key_press)，
//  它让按键在整个程序范围内生效。C++ 侧等价物是 ui::setGlobalKeyHandler。
//
//  这里加了一个判断：只有游戏窗口本身处于活动状态时才响应。
//  原因是原程序用 bind_all 时，在"自定义矩阵"编辑框里输入 w/a/s/d 也会同步触发
//  行变换（因为 bind_all 不区分焦点控件）；C++ 版把这一处修正了。
// -----------------------------------------------------------------------------
void GameBase::installKeyHandler() {
    ui::setGlobalKeyHandler([this](wchar_t ch, bool ctrl) -> bool {
        if (GetActiveWindow() != win_->handle()) return false;   // 焦点不在本窗口
        return onKeyPress(ch, ctrl);
    });
    // 全屏时按 Esc 退出全屏（原程序：win.bind('<Escape>', ...)）
    ui::setEscapeHandler([this]() {
        if (win_ && win_->isFullscreen()) win_->setFullscreen(false);
    });
    keyHandlerInstalled_ = true;
}

// -----------------------------------------------------------------------------
//  按设置决定窗口形态
//  原程序：
//      if settings.get("fullscreen", False):
//          win.attributes('-fullscreen', True)
//          win.bind('<Escape>', lambda e: win.attributes('-fullscreen', False))
//      else:
//          win.state('zoomed')          # 最大化
// -----------------------------------------------------------------------------
void GameBase::applyWindowMode() {
    if (!win_) return;
    win_->show();
    if (settings_.fullscreen) win_->setFullscreen(true);
    else                      win_->maximize();
    // 最大化 / 全屏之后客户区远大于创建时请求的尺寸，必须重新取一次并重排，
    // 否则所有控件都会挤在左上角。
    win_->syncClientSize();
    layoutDefaultButtons();
    relayout();
}

// -----------------------------------------------------------------------------
//  公共按钮：右上角 "?"、右下角 "返回主界面"
//
//  原 GameBase.__init__：
//      self.help_button = tk.Button(master, text="?", font=("Arial", 14),
//                                   command=self.open_help, bg='white', fg='black', bd=1)
//      self.help_button.place(relx=1.0, x=-30, y=10, anchor='ne')
//      self.back_button = tk.Button(master, text="返回主界面", font=("Arial", 9),
//                                   command=self.back_to_main, bg='#cccccc', fg='black')
//      self.back_button.place(relx=0.95, rely=0.95, anchor='se')
// -----------------------------------------------------------------------------
// -----------------------------------------------------------------------------
//  让窗口尺寸变化时自动重新排版
//  （GameBase 不是 ui::Window 的派生类，所以走回调而不是覆写虚函数）
// -----------------------------------------------------------------------------
void GameBase::installResizeHandler() {
    if (!win_) return;
    win_->setResizeHandler([this](int, int) { layoutDefaultButtons(); relayout(); });
}
void GameBase::buildDefaultButtons() {
    ui::Style helpStyle;
    helpStyle.pointSize = 14;
    helpStyle.bg = ui::color::kWhite;
    helpStyle.fg = ui::color::kTextDark;
    // 先按占位坐标创建，紧接着由 layoutDefaultButtons() 摆到正确位置
    defaultButtons_.push_back(
        win_->addButton(L"?", 0, 10, 34, 32,
                        [this]() { help::show(L"操作说明", helpMode_); }, helpStyle));

    ui::Style backStyle;
    backStyle.pointSize = 9;
    backStyle.bg = ui::color::kGray;
    backStyle.fg = ui::color::kTextDark;
    defaultButtons_.push_back(
        win_->addButton(L"返回主界面", 0, 0, 98, 30,
                        [this]() { backToMain(); }, backStyle));

    layoutDefaultButtons();
}

// -----------------------------------------------------------------------------
//  重新摆放 "?" 与 "返回主界面"
//
//  原程序用 place(relx=1.0, x=-30, y=10, anchor='ne') 与
//  place(relx=0.95, rely=0.95, anchor='se')：两者都随窗口尺寸变化而移动。
//  Win32 这边没有相对布局，只能在每次尺寸变化后按 width()/height() 重算。
// -----------------------------------------------------------------------------
void GameBase::layoutDefaultButtons() {
    if (!win_ || defaultButtons_.size() < 2) return;
    const int w = win_->width();
    const int h = win_->height();
    // relx=1.0, x=-30：右上角再向左 30 像素
    win_->moveControl(defaultButtons_[0], w - 64, 10, 34, 32);
    // relx=0.95, rely=0.95, anchor='se'：
    // anchor='se' 指把按钮的**右下角**放到 (0.95w, 0.95h)，所以按钮并不是
    // 紧贴屏幕角落，而是留出 5% 的边距——窗口越大这个边距越明显。
    // 早期版本写成了 w-112 / h-46（即离右边 14、离下边 16 像素），
    // 小窗口下看不出差别，全屏之后位置就与原程序差出近百像素。
    const int right  = w * 95 / 100;
    const int bottom = h * 95 / 100;
    win_->moveControl(defaultButtons_[1], right - 98, bottom - 30, 98, 30);
}

void GameBase::backToMain() {
    win_->close();                       // 原：self.master.destroy()
}

// -----------------------------------------------------------------------------
//  键盘事件（对应 on_key_press）
//
//  原 v1.7：
//      if event.state & 0x4:
//          if event.keysym in [str(i) for i in range(1, 10)]:
//              row = int(event.keysym) - 1
//              if row < self.n: self.select_row(row, from_mouse=False); return
//          elif event.keysym == '0' and self.n >= 10:      # Ctrl+0 选第 10 行
//              self.select_row(9, from_mouse=False); return
//      key = event.keysym.lower()
//      if key == 'w': self.move_up()
//      elif ... else: self.reset_a_d_record()
// -----------------------------------------------------------------------------
bool GameBase::onKeyPress(wchar_t key, bool ctrl) {
    if (ctrl) {
        if (key >= L'1' && key <= L'9') {
            const int row = static_cast<int>(key - L'0') - 1;
            if (row < n_) {
                selectRow(row, false);
                return true;
            }
            return false;
        }
        if (key == L'0' && n_ >= 10) {          // v1.7 新增
            selectRow(9, false);
            return true;
        }
    }

    switch (key) {
    case L'w': moveUp();       return true;
    case L's': moveDown();     return true;
    case L'r': swapWithLast(); return true;
    case L'q': subtractLast(); return true;
    case L'e': addLast();      return true;
    case L'a': handleAKey();   return true;
    case L'd': handleDKey();   return true;
    case L'f': handleFKey();   return true;
    case L'z': undo();         return true;
    case L'x': redo();         return true;
    default:   resetAdRecord(); return true;    // 原：else: self.reset_a_d_record()
    }
}

// -----------------------------------------------------------------------------
//  行变换：对 boards_ 中每个矩阵施加同一种操作
//  这是求逆模式 apply_to_both(func, *args) 的推广
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
//  a / d 连续操作记录
// -----------------------------------------------------------------------------
void GameBase::resetAdRecord() {
    lastOpType_   = 0;
    lastOpFactor_ = 0;
    lastOpRow_    = kNoRow;
}

// -----------------------------------------------------------------------------
//  历史记录（save_state / undo / redo）
//
//  原 v1.7 GameBase：
//      def save_state(self): self.history.append(self.get_current_state())
//                            self.redo_stack.clear()
//                            if len(self.history) > 100: self.history.pop(0)
//      def undo(self): ... self.restore_state(self.history.pop()); self.refresh_display()
//  三个模式的 get/restore_current_state 分别是"当前矩阵"和"(左, 右, 操作记录)"，
//  C++ 里 boards_ 就是它们（求逆模式的历史另存 operations_，见 InverseGame）。
// -----------------------------------------------------------------------------
void GameBase::saveState() {
    history_.push_back(boards_);
    redoStack_.clear();
    if (history_.size() > 100) {
        history_.erase(history_.begin());   // 原：self.history.pop(0)
    }
}

void GameBase::undo() {
    if (history_.empty()) return;
    redoStack_.push_back(boards_);
    boards_ = history_.back();
    history_.pop_back();
    refreshDisplayImpl();
    resetAdRecord();
}

void GameBase::redo() {
    if (redoStack_.empty()) return;
    history_.push_back(boards_);
    boards_ = redoStack_.back();
    redoStack_.pop_back();
    refreshDisplayImpl();
    resetAdRecord();
}

// -----------------------------------------------------------------------------
//  a 键：当前行除以 2；连按则先撤销上一次除法，再除以 3,4,5...
// -----------------------------------------------------------------------------
void GameBase::handleAKey() {
    if (currentRow_ == kNoRow) return;
    saveState();
    const bool sameRow = (lastOpRow_ == currentRow_);
    int newFactor;
    if (lastOpType_ == L'a' && sameRow && lastOpFactor_ != 0) {
        const int divisor = lastOpFactor_;
        applyOp(Op::Scale, currentRow_, -1, Expr(divisor));   // 撤销上次除法
        newFactor = divisor + 1;
    } else {
        newFactor = 2;
    }
    applyOp(Op::Divide, currentRow_, -1, Expr(newFactor));
    lastOpType_   = L'a';
    lastOpFactor_ = newFactor;
    lastOpRow_    = currentRow_;
    logStep(L"divide", newFactor, currentRow_ + 1, 0);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  d 键：当前行乘以 2；连按则先撤销上一次乘法，再乘以 3,4,5...
// -----------------------------------------------------------------------------
void GameBase::handleDKey() {
    if (currentRow_ == kNoRow) return;
    saveState();
    const bool sameRow = (lastOpRow_ == currentRow_);
    int newFactor;
    if (lastOpType_ == L'd' && sameRow && lastOpFactor_ != 0) {
        const int factor = lastOpFactor_;
        applyOp(Op::Divide, currentRow_, -1, Expr(factor));   // 撤销上次乘法
        newFactor = factor + 1;
    } else {
        newFactor = 2;
    }
    applyOp(Op::Scale, currentRow_, -1, Expr(newFactor));
    lastOpType_   = L'd';
    lastOpFactor_ = newFactor;
    lastOpRow_    = currentRow_;
    logStep(L"multiply", newFactor, currentRow_ + 1, 0);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  f 键：当前行取负
// -----------------------------------------------------------------------------
void GameBase::handleFKey() {
    if (currentRow_ == kNoRow) return;
    saveState();
    applyOp(Op::Negate, currentRow_);
    resetAdRecord();
    logStep(L"negate", 0, currentRow_ + 1, 0);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  w 键：与上一行交换
//  原程序记录的是 "交换行 {current_row+1} 与 {current_row+2}"，其中 current_row
//  是自减之后的 0 起始下标；换成 1 起始正好是实际交换的那两行。
// -----------------------------------------------------------------------------
void GameBase::moveUp() {
    if (currentRow_ == kNoRow || currentRow_ == 0) return;
    saveState();
    applyOp(Op::SwapRows, currentRow_, currentRow_ - 1);
    --currentRow_;
    resetAdRecord();
    logStep(L"swap", 0, currentRow_ + 1, currentRow_ + 2);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  s 键：与下一行交换
//  原程序用的是"自增之后"的 current_row：记录 "交换行 {current_row} 与
//  {current_row+1}"。这里 current_row 虽然是 0 起始，但自增之后它恰好等于
//  实际交换的两行中较小者的 1 起始行号，因此下面这样写与原程序完全一致，
//  也与 move_up 的写法不对称 —— 这是原程序的既有特征。
// -----------------------------------------------------------------------------
void GameBase::moveDown() {
    if (currentRow_ == kNoRow || currentRow_ == n_ - 1) return;
    saveState();
    applyOp(Op::SwapRows, currentRow_, currentRow_ + 1);
    ++currentRow_;
    resetAdRecord();
    logStep(L"swap", 0, currentRow_, currentRow_ + 1);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  r 键：当前行与上一次选中的行交换
// -----------------------------------------------------------------------------
void GameBase::swapWithLast() {
    if (currentRow_ == kNoRow || lastRow_ == kNoRow || currentRow_ == lastRow_) return;
    saveState();
    applyOp(Op::SwapRows, currentRow_, lastRow_);
    const int newCur  = lastRow_;
    const int newLast = currentRow_;
    currentRow_ = newCur;
    lastRow_    = newLast;
    resetAdRecord();
    logStep(L"swap", 0, currentRow_ + 1, lastRow_ + 1);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  q 键：当前行减去上一次选中的行
// -----------------------------------------------------------------------------
void GameBase::subtractLast() {
    if (currentRow_ == kNoRow || lastRow_ == kNoRow) return;
    saveState();
    applyOp(Op::Sub, currentRow_, lastRow_);
    resetAdRecord();
    logStep(L"subtract", 0, currentRow_ + 1, lastRow_ + 1);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  e 键：当前行加上上一次选中的行
// -----------------------------------------------------------------------------
void GameBase::addLast() {
    if (currentRow_ == kNoRow || lastRow_ == kNoRow) return;
    saveState();
    applyOp(Op::Add, currentRow_, lastRow_);
    resetAdRecord();
    logStep(L"add", 0, currentRow_ + 1, lastRow_ + 1);
    finishOperation();
}

// -----------------------------------------------------------------------------
//  选择行（对应 select_row）
//
//  原 v1.7 的写法（修复了"多行变黄"的问题）：
//      if self.current_row is not None and row_idx != self.current_row:
//          self.reset_a_d_record()
//          old_current = self.current_row
//          old_last = self.last_row
//          self.last_row = self.current_row
//          self.current_row = row_idx
//          rows_to_update = {old_current, self.current_row}
//          if old_last is not None and old_last != old_current and old_last != self.current_row:
//              rows_to_update.add(old_last)
//          for r in rows_to_update: 更新该行单元格
//      elif self.current_row is None:
//          self.current_row = row_idx; 更新该行
//  本实现的 MatrixGrid::update 每次重建全部单元格的底色，效果等价。
// -----------------------------------------------------------------------------
void GameBase::selectRow(int rowIndex, bool /*fromMouse*/) {
    if (rowIndex < 0 || rowIndex >= n_) return;
    if (currentRow_ != kNoRow && rowIndex != currentRow_) {
        resetAdRecord();
        lastRow_    = currentRow_;      // 原来的当前行变成"上一次选中的行"（黄色）
        currentRow_ = rowIndex;         // 新当前行（绿色）
    } else if (currentRow_ == kNoRow) {
        currentRow_ = rowIndex;
    }
    // 点击同一行时不做任何变化
    refreshDisplayImpl();
}

// -----------------------------------------------------------------------------
//  一次操作的收尾：刷新显示 -> 判胜 -> 通知启动器进入下一关
// -----------------------------------------------------------------------------
void GameBase::finishOperation() {
    refreshDisplayImpl();
    if (checkWin()) {
        if (winHook_) {
            // winHook_ 会销毁本对象，调用后不得再访问任何成员
            winHook_();
        }
    }
}

}  // namespace lag
