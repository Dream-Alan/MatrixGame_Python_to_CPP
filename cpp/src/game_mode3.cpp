// =============================================================================
//  game_mode3.cpp —— 求逆模式实现
// =============================================================================
#include "game_mode3.h"

#include "textutil.h"

namespace lag {

namespace {

// 与复原模式相同的双矩阵窗口尺寸公式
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
    window->create(L"求逆模式 - " + toWString(n) + L"阶矩阵求逆",
                   windowWidthFor(n), windowHeightFor(n), false);
    return window;
}

}  // namespace

// =============================================================================
//  MatrixEditor —— 自定义矩阵编辑窗口
//  原 customize_matrix() 里的 Toplevel：n×n 个 Entry（width=10, Arial 12）
//  + 一行灰色提示 + "保存" 按钮。v1.7 允许输入符号表达式。
// =============================================================================
MatrixEditor::MatrixEditor(int n, const Matrix& initial, SaveHandler onSave)
    : n_(n), onSave_(std::move(onSave)) {
    setQuitOnDestroy(false);          // 关掉编辑窗不应结束整个程序

    const int cellW = 96;             // Entry width=10 字符（Arial 12）约 90 像素
    const int cellH = 32;
    int width  = n * cellW + 40;
    int height = n * cellH + 40 + 96;
    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (width  > screenW - 40) width  = screenW - 40;
    if (height > screenH - 60) height = screenH - 60;

    if (!create(L"自定义矩阵（支持符号: a, b, x, y 等）", width, height, false)) return;

    ui::Style entryStyle;
    entryStyle.pointSize = 12;
    entryStyle.bg = ui::color::kWhite;
    entryStyle.fg = ui::color::kTextDark;

    entries_.assign(static_cast<std::size_t>(n),
                    std::vector<HWND>(static_cast<std::size_t>(n), nullptr));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            // 原程序默认值：fmt(val)，也就是整数直接写、分数写 p/q
            const std::wstring defaultValue = widen(initial[i][j].toString());
            entries_[i][j] = addEdit(defaultValue, 20 + j * cellW, 18 + i * cellH,
                                     cellW - 8, cellH - 6, false, ES_CENTER, entryStyle);
        }
    }

    ui::Style hintStyle;
    hintStyle.pointSize = 9;
    hintStyle.bg = ui::color::kWhite;
    hintStyle.fg = ui::color::kTextGray;
    hintStyle.align = SS_CENTER;
    addLabel(L"可输入整数、分数(如-3/4)或含字母表达式(如2*a+1)。字母自动识别为符号。",
             12, 18 + n * cellH + 8, width - 24, 34, hintStyle);

    ui::Style saveStyle;
    saveStyle.pointSize = 11;
    saveStyle.bg = ui::color::kBlue;
    saveStyle.fg = ui::color::kTextDark;
    const int buttonW = 110;
    addButton(L"保存", (width - buttonW) / 2, 18 + n * cellH + 50, buttonW, 32,
              [this]() { submit(); }, saveStyle);
}

// -----------------------------------------------------------------------------
//  对应 save_custom()：
//      val = parse_expr(text)                 # 支持 2*a+1 这类表达式
//      若矩阵不可逆 -> "矩阵不可逆，请重新输入"
//      若解析异常   -> "输入无效: <异常>"
// -----------------------------------------------------------------------------
void MatrixEditor::submit() {
    Matrix candidate(n_);
    for (int i = 0; i < n_; ++i) {
        for (int j = 0; j < n_; ++j) {
            const std::wstring raw = text(entries_[i][j]);
            Expr value;
            std::string parseError;
            if (!Expr::tryParse(narrow(raw), value, &parseError)) {
                error(L"输入无效: " + widen(parseError), L"错误");
                setFocusTo(entries_[i][j]);
                selectAll(entries_[i][j]);
                return;
            }
            candidate[i][j] = value;
        }
    }

    if (!isInvertible(candidate)) {
        error(L"矩阵不可逆，请重新输入", L"错误");
        return;
    }

    if (onSave_) onSave_(candidate);
    close();                 // 对应 win.destroy()
}

// =============================================================================
//  InverseGame
// =============================================================================
InverseGame::InverseGame(int n, const GameSettings& settings)
    : GameBase(makeWindow(n), n, settings, help::Mode::Inverse) {
    // 左右两个矩阵都参与行变换：boards_[0] = 左矩阵，boards_[1] = 右矩阵
    boards_.resize(2);

    const int w = win_->width();
    const int gridW = n_ * kCellWidthPx;
    // 这里的初值只是占位：紧接着 applyWindowMode() 会触发 layoutWidgets()
    // 按最大化后的真实客户区重排，两个公式保持一致以免困惑。
    const int kGap = 40;
    const int kMargin = 20;
    const int totalW = 2 * gridW + kGap + 2 * kMargin;
    int leftX = (w - totalW) / 2 + kMargin;
    if (leftX < 4) leftX = 4;
    const int rightX = leftX + gridW + kGap;
    const int buttonY = 24 + n_ * kCellHeightPx + 14;

    ui::Style sideStyle;
    sideStyle.pointSize = 10;
    sideStyle.bg = ui::color::kWhite;
    sideStyle.fg = ui::color::kTextDark;

    // 左侧下方一排：自定义矩阵 / 随机矩阵
    customizeButton_ = win_->addButton(L"自定义矩阵", leftX, buttonY, 110, 30,
                                       [this]() { customizeMatrix(); }, sideStyle);
    randomButton_ = win_->addButton(L"随机矩阵", leftX + 118, buttonY, 100, 30,
                                    [this]() { randomMatrix(false); }, sideStyle);
    // 右侧下方：重置
    resetButton_ = win_->addButton(L"重置", rightX, buttonY, 80, 30,
                                   [this]() { resetToCustom(); }, sideStyle);

    buildDefaultButtons();
    installKeyHandler();
    installResizeHandler();

    // 初始化：随机生成一个可逆矩阵（原 after_init 里 self.random_matrix(init=True)）
    randomMatrix(true);
    applyWindowMode();
}

InverseGame::~InverseGame() {
    if (editor_) {
        editor_->destroyNow();
        editor_.reset();
    }
}

// -----------------------------------------------------------------------------
//  历史记录：v1.7 的快照是 (left, right, deepcopy(operations))，
//  所以这里在基类的矩阵历史之外再维护一份完全同步的操作步骤历史。
//  两个栈的入栈/出栈/上限（100）必须严格一致，否则撤销后步骤会错位。
// -----------------------------------------------------------------------------
void InverseGame::clearHistory() {
    history_.clear();
    redoStack_.clear();
    operationsHistory_.clear();
    operationsRedo_.clear();
}

void InverseGame::saveState() {
    GameBase::saveState();                    // 压 boards_、清空 redoStack_、限长 100
    operationsHistory_.push_back(operations_);
    operationsRedo_.clear();
    if (operationsHistory_.size() > 100) {
        operationsHistory_.erase(operationsHistory_.begin());
    }
}

void InverseGame::undo() {
    if (history_.empty()) return;
    // 先让步骤栈与矩阵栈同步，再交给基类做矩阵侧的回退
    operationsRedo_.push_back(operations_);
    operations_ = operationsHistory_.back();
    operationsHistory_.pop_back();
    GameBase::undo();
}

void InverseGame::redo() {
    if (redoStack_.empty()) return;
    operationsHistory_.push_back(operations_);
    operations_ = operationsRedo_.back();
    operationsRedo_.pop_back();
    GameBase::redo();
}

std::wstring InverseGame::operationsText() const {
    std::wstring text;
    formatOperations(text);
    return text;
}

// -----------------------------------------------------------------------------
//  对应 random_matrix(init)
//      new_left = generate_invertible_matrix(self.n)
//      左侧 = new_left，右侧 = 单位阵，清空选中 / 历史 / 操作记录
//      default_left = deepcopy(new_left)
//      refresh_display(); messagebox.showinfo("提示", "已生成随机可逆矩阵。")
//
//  注意：原程序的 showinfo 在两个分支之外，因此**初始化时也会弹一次**
//  "已生成随机可逆矩阵。"。这是 v1.7 的既有行为，此处原样保留。
// -----------------------------------------------------------------------------
void InverseGame::randomMatrix(bool init) {
    Matrix newLeft = generateInvertibleMatrix(n_);
    left()  = newLeft;
    right() = Matrix::identity(n_);
    currentRow_ = kNoRow;
    lastRow_    = kNoRow;
    clearHistory();
    resetAdRecord();
    operations_.clear();
    defaultLeft_ = newLeft;
    refreshDisplayImpl();
    (void)init;
    win_->info(L"已生成随机可逆矩阵。", L"提示");
}

// -----------------------------------------------------------------------------
//  左上角 "自定义矩阵"：打开编辑窗口
// -----------------------------------------------------------------------------
void InverseGame::customizeMatrix() {
    editor_.reset();
    editor_.reset(new MatrixEditor(n_, left(), [this](const Matrix& custom) {
        defaultLeft_ = custom;
        resetToCustom();
    }));
    editor_->show();
    editor_->bringToFront();
}

// -----------------------------------------------------------------------------
//  对应 reset_to_custom()：
//      左侧恢复为最近一次自定义（或随机）的矩阵，右侧恢复为单位阵，
//      清空历史与操作记录
// -----------------------------------------------------------------------------
void InverseGame::resetToCustom() {
    left()  = defaultLeft_;
    right() = Matrix::identity(n_);
    currentRow_ = kNoRow;
    lastRow_    = kNoRow;
    clearHistory();
    resetAdRecord();
    operations_.clear();
    refreshDisplayImpl();
}

// -----------------------------------------------------------------------------
//  记录一次结构化操作（对应 self.operations.append({...})）
// -----------------------------------------------------------------------------
void InverseGame::logStep(const wchar_t* kind, int factor, int row, int other) {
    InverseStep step;
    step.factor = factor;
    step.row    = row;
    step.other  = other;
    const std::wstring type(kind);
    if      (type == L"swap")     step.kind = InverseStep::Kind::Swap;
    else if (type == L"divide")   step.kind = InverseStep::Kind::Divide;
    else if (type == L"multiply") step.kind = InverseStep::Kind::Multiply;
    else if (type == L"negate")   step.kind = InverseStep::Kind::Negate;
    else if (type == L"add")      step.kind = InverseStep::Kind::Add;
    else if (type == L"subtract") step.kind = InverseStep::Kind::Subtract;
    else return;
    operations_.push_back(step);
}

// -----------------------------------------------------------------------------
//  对应 format_operations()：显示时动态计算步骤编号
//      swap     : 第 i 步：交换行 {row1} 与 {row2}
//      divide   : 第 i 步：行 {row} 除以 {factor}
//      multiply : 第 i 步：行 {row} 乘以 {factor}
//      negate   : 第 i 步：行 {row} 取负
//      add      : 第 i 步：行 {row} 加上行 {other}
//      subtract : 第 i 步：行 {row} 减去行 {other}
// -----------------------------------------------------------------------------
void InverseGame::formatOperations(std::wstring& out) const {
    if (operations_.empty()) {
        out = L"无操作";
        return;
    }
    out.clear();
    for (std::size_t i = 0; i < operations_.size(); ++i) {
        const InverseStep& step = operations_[i];
        if (i) out += L"\n";
        out += L"第 " + toWString(static_cast<int>(i) + 1) + L" 步：";
        switch (step.kind) {
        case InverseStep::Kind::Swap:
            out += L"交换行 " + toWString(step.row) + L" 与 " + toWString(step.other);
            break;
        case InverseStep::Kind::Divide:
            out += L"行 " + toWString(step.row) + L" 除以 " + toWString(step.factor);
            break;
        case InverseStep::Kind::Multiply:
            out += L"行 " + toWString(step.row) + L" 乘以 " + toWString(step.factor);
            break;
        case InverseStep::Kind::Negate:
            out += L"行 " + toWString(step.row) + L" 取负";
            break;
        case InverseStep::Kind::Add:
            out += L"行 " + toWString(step.row) + L" 加上行 " + toWString(step.other);
            break;
        case InverseStep::Kind::Subtract:
            out += L"行 " + toWString(step.row) + L" 减去行 " + toWString(step.other);
            break;
        }
    }
}

// -----------------------------------------------------------------------------
//  界面：左矩阵只显示，右矩阵可点击选中行
// -----------------------------------------------------------------------------
void InverseGame::refreshDisplayImpl() {
    if (!gridReady_ || rightGrid_.rows() != n_) {
        layoutWidgets();
        gridReady_ = true;
    }
    leftGrid_.update(left(), kNoRow, kNoRow, false);
    rightGrid_.update(right(), currentRow_, lastRow_, true);
}

// -----------------------------------------------------------------------------
//  客户区尺寸变化后重新排版
//  窗口在构造末尾会被最大化或切成全屏，客户区比创建时大得多；
//  用户之后也可以缩放窗口，因此统一在这里重建网格位置。
// -----------------------------------------------------------------------------
void InverseGame::relayout() {
    if (!gridReady_) return;          // 构造还没完成，忽略
    layoutWidgets();
    refreshDisplayImpl();
}

void InverseGame::layoutWidgets() {
    const int w = win_->width();
    const int h = win_->height();
    const int gridW = n_ * kCellWidthPx;
    // 与复原模式同理：两栏是 pack(side='left', padx=20) 紧挨着居中的，
    // 不是分别摆在窗口左右四分点（见 game_mode2.cpp 的同类注释）。
    const int kGap = 40;
    const int kMargin = 20;
    const int totalW = 2 * gridW + kGap + 2 * kMargin;
    int leftX = (w - totalW) / 2 + kMargin;
    if (leftX < 4) leftX = 4;
    const int rightX = leftX + gridW + kGap;

    // 原程序把左右两栏放进 place(relx=0.5, rely=0.5, anchor='center') 的容器，
    // 整块内容垂直居中（块高 = 网格 n*40 + 间距 14 + 按钮 30）。
    const int blockH = n_ * kCellHeightPx + 14 + 30;
    int gridY = (h - blockH) / 2;
    if (gridY < 20) gridY = 20;
    const int buttonY = gridY + n_ * kCellHeightPx + 14;

    win_->moveControl(customizeButton_, leftX, buttonY, 110, 30);
    win_->moveControl(randomButton_,    leftX + 118, buttonY, 100, 30);
    win_->moveControl(resetButton_,     rightX, buttonY, 80, 30);

    const int font   = matrixCellFontSize(n_);

    leftGrid_.create(win_, leftX, gridY, n_, n_,
                     kCellWidthPx, kCellHeightPx, font,
                     settings_.showBorder, false, nullptr);
    rightGrid_.create(win_, rightX, gridY, n_, n_,
                      kCellWidthPx, kCellHeightPx, font,
                      settings_.showBorder, true,
                      [this](int row) { selectRow(row, true); });
}

// -----------------------------------------------------------------------------
//  对应 check_win()：
//      if is_identity(self.left_matrix):
//          msg = "左侧矩阵已化为单位阵！\n\n操作步骤：\n{op_text}\n\n右侧矩阵即为原矩阵的逆矩阵："
//          inv_str = 右矩阵每行用两个空格连接
//          messagebox.showinfo("胜利", f"{msg}\n{inv_str}")
// -----------------------------------------------------------------------------
bool InverseGame::checkWin() {
    if (!isIdentity(left())) return false;

    std::wstring opText;
    formatOperations(opText);

    std::wstring invText;
    for (int i = 0; i < n_; ++i) {
        if (i) invText += L"\n";
        for (int j = 0; j < n_; ++j) {
            if (j) invText += L"  ";                 // 原：'  '.join(...)
            invText += widen(right()[i][j].toString());
        }
    }

    const std::wstring message =
        L"左侧矩阵已化为单位阵！\n\n操作步骤：\n" + opText +
        L"\n\n右侧矩阵即为原矩阵的逆矩阵：\n" + invText;
    win_->info(message, L"胜利");
    return true;
}

// -----------------------------------------------------------------------------
//  对应 inverse_mode.start_custom_game(main_window, settings)：
//      n = simpledialog.askinteger("阶数", "请输入矩阵阶数 (1~10):", 1, 10, parent=root)
//      if n is None: return
//      game = InverseGame(root, n, main_window, settings)
//      fullscreen 或 zoomed
// -----------------------------------------------------------------------------
std::unique_ptr<InverseGame> startCustomGame(const GameSettings& settings) {
    int n = 0;
    if (!ui::Window::askInteger(L"阶数", L"请输入矩阵阶数 (1~10):", 1, 10, n)) {
        return nullptr;                       // 用户取消
    }
    return std::unique_ptr<InverseGame>(new InverseGame(n, settings));
}

}  // namespace lag
