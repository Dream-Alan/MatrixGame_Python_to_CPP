// =============================================================================
//  game_mode4.cpp —— 演示模式实现（对应原 v1.7 demo_mode.py）
// -----------------------------------------------------------------------------
//  每个函数上方都注明了原 Python 的对应片段，方便逐条核对行为与文案。
//  两处刻意的实现差异（都不改变任何用户可见行为）：
//    1) 原 refresh_display() 每次都销毁并重建 rows×cols 个 Label；
//       这里复用 MatrixGrid，只改文字与底色（与其它三个模式保持一致）。
//       顺序仍然是"先取灰底、后判高亮"，因此额外列在选中行里照样变绿/变黄。
//    2) 文件读写走 progress.h 的 Win32 宽字符接口：程序目录含中文
//       （…\C++课程设计\），std::ofstream 会静默失败。
// =============================================================================
#include "game_mode4.h"

#include <algorithm>
#include <utility>

#include "help_texts.h"
#include "progress.h"
#include "textutil.h"

namespace lag {

namespace {

// -----------------------------------------------------------------------------
//  布局常量
//  原程序用 pack/grid 让 tkinter 自动排版；这里改为绝对定位，
//  单元格尺寸沿用 adjust_window_size() 里的 50×40 比例（略微收窄以适配 10 列）。
// -----------------------------------------------------------------------------
const int kCellWidthPx  = 48;
const int kCellHeightPx = 36;
const int kGridX        = 16;
const int kGridY        = 16;
const int kButtonWidth  = 88;
const int kButtonHeight = 30;
const int kButtonGap    = 8;

// 存档文件里的一个条目，缺字段时的默认值与原程序一致
const int kArchiveDefaultRows = 0;
const int kArchiveDefaultCols = 0;

std::wstring archiveName(const json::Value& item) {
    if (item.isObject() && item.has("name") && item.get("name").isString()) {
        return widen(item.get("name").asString());
    }
    return L"未命名";                       // 原：item.get("name", "未命名")
}

int archiveInt(const json::Value& item, const char* key, int fallback) {
    if (item.isObject() && item.has(key) && item.get(key).isNumber()) {
        return static_cast<int>(item.get(key).asInt());
    }
    return fallback;
}

// 对应 Python 的 str.strip()：去掉首尾空白。
// 原程序在两处用它：save_matrix() 判断"名称不能为空"，rename_matrix() 同理。
// 只处理 ASCII 空白，与原程序面对的输入（普通空格/制表符/换行）一致。
std::wstring trim(const std::wstring& text) {
    const std::size_t begin = text.find_first_not_of(L" \t\r\n\f\v");
    if (begin == std::wstring::npos) return std::wstring();
    const std::size_t end = text.find_last_not_of(L" \t\r\n\f\v");
    return text.substr(begin, end - begin + 1);
}

// 原：display = f"{name}  ({rows}×{cols})"
std::wstring archiveDisplayText(const json::Value& item) {
    return archiveName(item) + L"  (" +
           toWString(archiveInt(item, "rows", kArchiveDefaultRows)) + L"×" +
           toWString(archiveInt(item, "cols", kArchiveDefaultCols)) + L")";
}

// 把 Matrix 变成 [[str, ...], ...]（原：[[str(self.matrix[i][j]) ...]])
json::Value matrixToStringArray(const Matrix& matrix) {
    json::Value outer = json::Value::array();
    for (int i = 0; i < matrix.rows(); ++i) {
        json::Value row = json::Value::array();
        for (int j = 0; j < matrix.cols(); ++j) {
            row.push_back(json::Value(matrix[i][j].toString()));
        }
        outer.push_back(row);
    }
    return outer;
}

// 原 get_cell_size(n) 的字号部分在 C++ 里是 matrixCellFontSize(n)；
// 演示模式取 max(rows, cols) 作为 n（原 refresh_display 里就是这么传的）
int demoFontSize(int rows, int cols) {
    return matrixCellFontSize(std::max(rows, cols));
}

}  // namespace

// =============================================================================
//  DemoMatrixEditor
//  原 customize_matrix()：
//      win = Toplevel(self.master); win.title("自定义矩阵（支持符号: a, b, x, y 等）")
//      for i, j: e = tk.Entry(win, width=10, font=("Arial", 12)); e.insert(0, fmt(val))
//      tk.Label(win, text="可输入整数、分数(如-3/4)或含字母表达式(如2*a+1)。字母自动识别为符号。",
//               font=("Arial", 9), fg='gray').grid(row=rows, column=0, columnspan=cols)
//      tk.Button(win, text="保存", command=save_custom).grid(row=rows+1, ...)
//      save_custom(): parse_expr(每个格子)；异常 -> showerror("错误", f"输入无效: {e}")
// =============================================================================
DemoMatrixEditor::DemoMatrixEditor(int rows, int cols, const Matrix& initial,
                                   SaveHandler onSaved)
    : rows_(rows), cols_(cols), onSaved_(std::move(onSaved)) {
    setQuitOnDestroy(false);              // 关掉编辑窗不应结束整个程序

    const int cellW = 96;                 // 原 Entry width=10（Arial 12）约 90 像素
    const int cellH = 34;
    const int stepX = cellW;
    const int stepY = cellH;

    int width  = 2 * 16 + cols * stepX;
    int height = 16 + rows * stepY + 90;  // 底部留给提示行与"保存"按钮

    // 原程序直接让窗口自适应内容；屏幕放不下时这里夹一下，避免窗口跑到屏幕外
    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (width  > screenW - 40) width  = screenW - 40;
    if (height > screenH - 60) height = screenH - 60;
    if (width  < 320) width  = 320;
    if (height < 240) height = 240;

    if (!create(L"自定义矩阵（支持符号: a, b, x, y 等）", width, height, false)) return;

    ui::Style entryStyle;
    entryStyle.pointSize = 12;
    entryStyle.bg = ui::color::kWhite;
    entryStyle.fg = ui::color::kTextDark;

    entries_.assign(static_cast<std::size_t>(rows),
                    std::vector<HWND>(static_cast<std::size_t>(cols), nullptr));
    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < cols; ++j) {
            // 原：default = fmt(val)，也就是整数直接写、分数写 p/q、符号写表达式
            const std::wstring defaultValue = widen(initial[i][j].toString());
            entries_[i][j] = addEdit(defaultValue, 16 + j * stepX, 14 + i * stepY,
                                     cellW - 8, cellH - 6, false, ES_CENTER, entryStyle);
        }
    }

    ui::Style hintStyle;
    hintStyle.pointSize = 9;
    hintStyle.bg = ui::color::kWhite;
    hintStyle.fg = ui::color::kTextGray;
    hintStyle.align = SS_CENTER;
    addLabel(L"可输入整数、分数(如-3/4)或含字母表达式(如2*a+1)。字母自动识别为符号。",
             12, 14 + rows * stepY + 6, width - 24, 34, hintStyle);

    ui::Style saveStyle;
    saveStyle.pointSize = 11;
    saveStyle.bg = ui::color::kBlue;
    saveStyle.fg = ui::color::kTextDark;
    addButton(L"保存", (width - 110) / 2, 14 + rows * stepY + 46, 110, 32,
              [this]() { submit(); }, saveStyle);
}

HWND DemoMatrixEditor::entryAt(int row, int col) const {
    if (row < 0 || row >= rows_ || col < 0 || col >= cols_) return nullptr;
    return entries_[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];
}

void DemoMatrixEditor::submit() {
    // 原 save_custom() 是"先把整张矩阵解析完再赋值"：任何一个格子出错，
    // self.matrix 保持不变。这里同样先构造候选矩阵，全部成功后才回调。
    Matrix candidate(rows_, cols_);
    for (int i = 0; i < rows_; ++i) {
        for (int j = 0; j < cols_; ++j) {
            const std::wstring raw = text(entries_[i][j]);
            Expr value;
            std::string parseError;
            if (!Expr::tryParse(narrow(raw), value, &parseError)) {
                // 原：messagebox.showerror("错误", f"输入无效: {e}")
                error(L"输入无效: " + widen(parseError), L"错误");
                setFocusTo(entries_[i][j]);
                selectAll(entries_[i][j]);
                return;
            }
            candidate[i][j] = value;
        }
    }

    if (onSaved_) onSaved_(candidate);
    close();                              // 原：win.destroy()
}

// =============================================================================
//  ArchiveWindow
//  原 open_archive() 里的 Toplevel：500x400、白底、Listbox + 四个按钮。
// =============================================================================
ArchiveWindow::ArchiveWindow(DemoGame* game) : game_(game) {
    setQuitOnDestroy(false);
    if (!create(L"存档管理", 500, 400, false)) return;

    ui::Style listStyle;
    listStyle.pointSize = 10;
    listStyle.bg = ui::color::kWhite;
    listStyle.fg = ui::color::kTextDark;
    list_ = addListBox(14, 14, 456, 286, listStyle);

    buildList();

    const int buttonW = 100;
    const int buttonH = 34;
    const int buttonY = 330;
    // 四个按钮总宽 4*100 + 3*8 = 424，居中于 500 宽 -> x = 38
    const int startX = (500 - (4 * buttonW + 3 * 8)) / 2;

    ui::Style btnStyle;
    btnStyle.pointSize = 10;
    btnStyle.bg = ui::color::kWhite;
    btnStyle.fg = ui::color::kTextDark;

    addButton(L"重命名", startX + 0 * (buttonW + 8), buttonY, buttonW, buttonH,
              [this]() { renameSelected(); }, btnStyle);
    addButton(L"删除", startX + 1 * (buttonW + 8), buttonY, buttonW, buttonH,
              [this]() { deleteSelected(); }, btnStyle);
    addButton(L"加载", startX + 2 * (buttonW + 8), buttonY, buttonW, buttonH,
              [this]() { loadSelected(); }, btnStyle);
    addButton(L"关闭", startX + 3 * (buttonW + 8), buttonY, buttonW, buttonH,
              [this]() { close(); }, btnStyle);
}

void ArchiveWindow::buildList() {
    if (!list_ || !game_) return;
    listBoxClear(list_);
    // 原：for idx, item in enumerate(data): listbox.insert(tk.END, f"{name}  ({rows}×{cols})")
    for (const json::Value& item : game_->archiveRows()) {
        listBoxAdd(list_, archiveDisplayText(item));
    }
}

// 原 rename_matrix()：
//      selection 为空 -> showwarning("警告", "请先选择一个矩阵")
//      new_name = askstring("重命名", "请输入新名称:", initialvalue=old_name)
//      非空 -> 改名字、更新列表项、写回文件、showinfo("成功", "已重命名")
//      空串 -> showwarning("警告", "名称不能为空")
void ArchiveWindow::renameSelected() {
    if (!game_) return;
    const int index = listBoxSelection(list_);
    if (index < 0) {
        warn(L"请先选择一个矩阵", L"警告");
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(index);
    if (idx >= game_->archiveRows().size()) return;

    std::wstring newName;
    const std::wstring oldName = archiveName(game_->archiveRows()[idx]);
    if (!game_->promptName(L"重命名", L"请输入新名称:", newName, oldName)) return;

    // 原：if new_name and new_name.strip(): ... elif new_name is not None: "名称不能为空"
    const std::wstring trimmed = trim(newName);
    if (!trimmed.empty()) {
        // 原：items[idx][1]["name"] = new_name.strip() -> 更新列表项 -> 写回文件
        game_->renameArchiveRow(idx, trimmed);
        listBoxDelete(list_, index);
        listBoxInsert(list_, index, archiveDisplayText(game_->archiveRows()[idx]));
        info(L"已重命名", L"成功");
    } else {
        warn(L"名称不能为空", L"警告");     // 用户点了确定，但内容为空
    }
}

// 原 delete_matrix()：
//      selection 为空 -> showwarning("警告", "请先选择一个矩阵")
//      askyesno("确认删除", f"确定要删除矩阵 '{name}' 吗？") -> 删除 + 写回 + "已删除"
void ArchiveWindow::deleteSelected() {
    if (!game_) return;
    const int index = listBoxSelection(list_);
    if (index < 0) {
        warn(L"请先选择一个矩阵", L"警告");
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(index);
    if (idx >= game_->archiveRows().size()) return;

    const std::wstring name = archiveName(game_->archiveRows()[idx]);
    if (!confirm(L"确定要删除矩阵 '" + name + L"' 吗？", L"确认删除")) return;

    game_->removeArchiveRow(idx);
    listBoxDelete(list_, index);
    info(L"已删除", L"成功");
}

// 原 load_matrix()：
//      selection 为空 -> showwarning("警告", "请先选择一个矩阵")
//      rows/cols 与当前窗口不符 -> showerror("错误", f"矩阵尺寸不匹配！当前窗口为
//          {self.rows}×{self.cols}，保存的为 {rows}×{cols}。\n请先关闭当前窗口，重新选择匹配尺寸。")
//      否则逐个 parse_expr，load_matrix(new_mat) + showinfo("成功", "已加载矩阵")
//      解析异常 -> showerror("错误", f"加载失败: {e}")
void ArchiveWindow::loadSelected() {
    if (!game_) return;
    const int index = listBoxSelection(list_);
    if (index < 0) {
        warn(L"请先选择一个矩阵", L"警告");
        return;
    }
    const std::size_t idx = static_cast<std::size_t>(index);
    if (idx >= game_->archiveRows().size()) return;

    const json::Value& item = game_->archiveRows()[idx];
    const int rows = archiveInt(item, "rows", kArchiveDefaultRows);
    const int cols = archiveInt(item, "cols", kArchiveDefaultCols);

    if (rows != game_->rows() || cols != game_->cols()) {
        error(L"矩阵尺寸不匹配！当前窗口为 " + toWString(game_->rows()) + L"×" +
                  toWString(game_->cols()) + L"，保存的为 " + toWString(rows) + L"×" +
                  toWString(cols) + L"。\n请先关闭当前窗口，重新选择匹配尺寸。",
              L"错误");
        return;
    }

    const json::Value& matStr = item.has("matrix") ? item.get("matrix")
                                                   : json::Value::array();
    if (!matStr.isArray() || static_cast<int>(matStr.size()) < rows) {
        error(L"加载失败: 存档中的矩阵数据不完整", L"错误");
        return;
    }

    Matrix newMatrix(rows, cols);
    for (int i = 0; i < rows; ++i) {
        const json::Value& rowValue = matStr.at(static_cast<std::size_t>(i));
        if (!rowValue.isArray() || static_cast<int>(rowValue.size()) < cols) {
            error(L"加载失败: 存档中的矩阵数据不完整", L"错误");
            return;
        }
        for (int j = 0; j < cols; ++j) {
            const std::string cellText = rowValue.at(static_cast<std::size_t>(j)).asString();
            Expr value;
            std::string parseError;
            if (!Expr::tryParse(cellText, value, &parseError)) {
                error(L"加载失败: " + widen(parseError), L"错误");
                return;
            }
            newMatrix[i][j] = value;
        }
    }

    game_->loadMatrix(newMatrix);
    close();                              // 原：win.destroy()
    info(L"已加载矩阵", L"成功");
}

// =============================================================================
//  DemoGame
// =============================================================================
DemoGame::DemoGame(int rows, int cols, const GameSettings& settings)
    : rows_(rows), cols_(cols), active_cols_(std::min(rows, cols)),
      matrix_(rows, cols), savePath_(executableDirectory() + L"\\saved_matrices.json") {
    buildUi(settings);
    newRandomMatrix();                    // 原：self.new_random_matrix()
    refreshDisplay();
    installKeyHandler();
    // 窗口尺寸变化（最大化 / 全屏 / 用户缩放）后重新排版
    win_->setResizeHandler([this](int, int) { relayout(); });
    applyWindowMode(settings);
}

DemoGame::~DemoGame() {
    // 先拆编辑窗口：它是本窗口的子窗口，留着会让控件生命周期含糊不清
    if (editor_) {
        editor_->destroyNow();
        editor_.reset();
    }
    if (archive_) {
        archive_->destroyNow();
        archive_.reset();
    }
    if (keyHandlerInstalled_) {
        ui::setGlobalKeyHandler(nullptr);
        ui::setEscapeHandler(nullptr);
        keyHandlerInstalled_ = false;
    }
}

// -----------------------------------------------------------------------------
//  窗口与固定控件
//  原 __init__：
//      master.title(f"演示模式 - {rows}×{cols} 矩阵"); master.configure(bg='white')
//      main_frame(白色, padx=20, pady=20) / matrix_frame(居中) / button_frame(pady=10)
//      三个按钮"自定义矩阵 / 保存矩阵 / 存档界面"（bg='#e0e0e0'）
//      右上角 "?" (Arial 14)、右下角 "返回主界面" (Arial 9, bg='#cccccc')
//      adjust_window_size(): 50*cols+200 与 40*rows+150，下限 500x400，不超出屏幕
// -----------------------------------------------------------------------------
void DemoGame::buildUi(const GameSettings& settings) {
    (void)settings;                       // 设置只影响窗口形态，见 applyWindowMode

    int width  = cols_ * 50 + 200;
    int height = rows_ * 40 + 150;
    if (width  < 500) width  = 500;
    if (height < 400) height = 400;
    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (width  > screenW) width  = screenW - 50;
    if (height > screenH) height = screenH - 50;

    win_.reset(new ui::Window());
    win_->create(L"演示模式 - " + toWString(rows_) + L"×" + toWString(cols_) + L" 矩阵",
                 width, height, false);

    // 三个功能按钮（居中排在矩阵下方）
    const int buttonRowW = 3 * kButtonWidth + 2 * kButtonGap;
    const int buttonX0   = (width - buttonRowW) / 2;
    int buttonY = kGridY + rows_ * kCellHeightPx + 10;
    if (buttonY > height - kButtonHeight - 8) buttonY = height - kButtonHeight - 8;
    if (buttonY < 0) buttonY = 0;

    ui::Style buttonStyle;
    buttonStyle.pointSize = 10;
    buttonStyle.bg = RGB(0xE0, 0xE0, 0xE0);      // 原 bg='#e0e0e0'
    buttonStyle.fg = ui::color::kTextDark;

    customButton_ = win_->addButton(L"自定义矩阵", buttonX0, buttonY, kButtonWidth, kButtonHeight,
                    [this]() { customizeMatrix(); }, buttonStyle);
    saveButton_ = win_->addButton(L"保存矩阵", buttonX0 + kButtonWidth + kButtonGap, buttonY,
                    kButtonWidth, kButtonHeight,
                    [this]() { saveMatrix(); }, buttonStyle);
    archiveButton_ = win_->addButton(L"存档界面", buttonX0 + 2 * (kButtonWidth + kButtonGap), buttonY,
                    kButtonWidth, kButtonHeight,
                    [this]() { openArchive(); }, buttonStyle);

    // 右上角 "?"（原 place(relx=1.0, x=-30, y=10, anchor='ne')）
    ui::Style helpStyle;
    helpStyle.pointSize = 14;
    helpStyle.bg = ui::color::kWhite;
    helpStyle.fg = ui::color::kTextDark;
    helpButton_ = win_->addButton(L"?", width - 64, 10, 34, 32,
                    [this]() { openHelp(); }, helpStyle);

    // 右下角 "返回主界面"（原 place(relx=0.95, rely=0.95, anchor='se')）
    ui::Style backStyle;
    backStyle.pointSize = 9;
    backStyle.bg = ui::color::kGray;
    backStyle.fg = ui::color::kTextDark;
    backButton_ = win_->addButton(L"返回主界面", width - 112, height - 46, 98, 30,
                    [this]() { backToMain(); }, backStyle);
}

// -----------------------------------------------------------------------------
//  键盘：原 __init__ 的 master.bind_all('<Key>', self.on_key_press)
//
//  与 GameBase::installKeyHandler 一样加了一层"焦点在本窗口才响应"的判断：
//  原程序的 bind_all 会让"自定义矩阵"编辑框里输入的 w/a/s/d 也触发行变换。
// -----------------------------------------------------------------------------
void DemoGame::installKeyHandler() {
    ui::setGlobalKeyHandler([this](wchar_t ch, bool ctrl) -> bool {
        if (GetActiveWindow() != win_->handle()) return false;
        return onKeyPress(ch, ctrl);
    });
    ui::setEscapeHandler([this]() {
        if (win_ && win_->isFullscreen()) win_->setFullscreen(false);
    });
    keyHandlerInstalled_ = true;
}

// -----------------------------------------------------------------------------
//  原 start_demo_mode 末尾：
//      if settings.get("fullscreen"): root.attributes('-fullscreen', True)
//      else: root.update_idletasks(); root.state('zoomed')
//  返回后由启动器显示窗口（原程序也是先 deiconify 再 mainloop）。
// -----------------------------------------------------------------------------
void DemoGame::applyWindowMode(const GameSettings& settings) {
    if (!win_) return;
    if (settings.fullscreen) win_->setFullscreen(true);
    else                     win_->maximize();
}

// -----------------------------------------------------------------------------
//  对应 refresh_display()：
//      self.active_cols = min(self.rows, self.cols)
//      bg_color = '#f0f0f0' if j >= self.active_cols else 'white'
//      ...
//      if i == self.current_row: label.config(bg='lightgreen')
//      elif i == self.last_row:  label.config(bg='lightyellow')
//  MatrixGrid::create(grayColumns) + update(highlight) 的次序与这里完全一致。
// -----------------------------------------------------------------------------
void DemoGame::refreshDisplay() {
    if (!win_) return;
    active_cols_ = std::min(rows_, cols_);        // 原：每次刷新都重算
    relayout();
    grid_.update(matrix_, currentRow_, lastRow_, true);
}

// -----------------------------------------------------------------------------
//  重新排版：原程序用 pack(expand=True) 让矩阵与按钮整体居中，
//  而 C++ 版是按绝对像素摆放的，因此每次客户区变化都要重算一次。
//  窗口在构造末尾会被最大化或切成全屏，用户之后也可能缩放窗口。
// -----------------------------------------------------------------------------
void DemoGame::relayout() {
    if (!win_ || !win_->handle()) return;

    const int clientW = win_->width();
    const int clientH = win_->height();
    const int gridW = cols_ * kCellWidthPx;
    const int gridH = rows_ * kCellHeightPx;
    const int buttonRowW = 3 * kButtonWidth + 2 * kButtonGap;

    int gridX = (clientW - gridW) / 2;
    int gridY = (clientH - gridH - kButtonHeight - 40) / 2;
    if (gridX < 8) gridX = 8;
    if (gridY < 10) gridY = 10;

    const int font = demoFontSize(rows_, cols_);
    if (!grid_.created() || grid_.rows() != rows_ || grid_.cols() != cols_ ||
        gridX != gridOriginX_ || gridY != gridOriginY_) {
        gridOriginX_ = gridX;
        gridOriginY_ = gridY;
        grid_.create(win_.get(), gridX, gridY, rows_, cols_,
                     kCellWidthPx, kCellHeightPx, font,
                     true /* showBorder：与原程序默认的 relief='solid' 一致 */,
                     true /* clickable：点格子即选中该行 */,
                     [this](int row) { selectRow(row, true); }, active_cols_);
    }

    int buttonY = gridY + gridH + 10;
    if (buttonY > clientH - kButtonHeight - 8) buttonY = clientH - kButtonHeight - 8;
    if (buttonY < 0) buttonY = 0;
    const int buttonX0 = (clientW - buttonRowW) / 2;
    if (customButton_) {
        win_->moveControl(customButton_, buttonX0, buttonY, kButtonWidth, kButtonHeight);
    }
    if (saveButton_) {
        win_->moveControl(saveButton_, buttonX0 + kButtonWidth + kButtonGap, buttonY,
                          kButtonWidth, kButtonHeight);
    }
    if (archiveButton_) {
        win_->moveControl(archiveButton_, buttonX0 + 2 * (kButtonWidth + kButtonGap), buttonY,
                          kButtonWidth, kButtonHeight);
    }
    if (helpButton_) {
        win_->moveControl(helpButton_, clientW - 64, 10, 34, 32);      // relx=1.0, x=-30
    }
    if (backButton_) {
        win_->moveControl(backButton_, clientW - 112, clientH - 46, 98, 30);  // 右下角
    }
}

// =============================================================================
//  矩阵初始化与加载
// =============================================================================

// 原 new_random_matrix()：random.randint(-3, 3)，并清空选中 / 历史 / 连击记录
void DemoGame::newRandomMatrix() {
    matrix_ = generateRandomMatrix(rows_, cols_);
    currentRow_ = -1;
    lastRow_ = -1;
    history_.clear();
    redoStack_.clear();
    resetAdRecord();
}

// 原 load_matrix(mat)：
//      if len(mat) != rows or len(mat[0]) != cols:
//          messagebox.showerror("错误", "矩阵尺寸不匹配，无法加载"); return False
//      否则深拷贝、清空选中 / 历史 / 连击记录、refresh_display() -> True
bool DemoGame::loadMatrix(const Matrix& mat) {
    if (mat.rows() != rows_ || mat.cols() != cols_) {
        win_->error(L"矩阵尺寸不匹配，无法加载", L"错误");
        return false;
    }
    matrix_ = mat;                        // Matrix 值语义即 deepcopy
    currentRow_ = -1;
    lastRow_ = -1;
    history_.clear();
    redoStack_.clear();
    resetAdRecord();
    refreshDisplay();
    return true;
}

// =============================================================================
//  自定义矩阵
// =============================================================================
void DemoGame::customizeMatrix() {
    editor_.reset();
    editor_.reset(new DemoMatrixEditor(rows_, cols_, matrix_, [this](const Matrix& custom) {
        // 原 save_custom() 成功分支：直接换矩阵并清空选中 / 历史 / 连击记录
        matrix_ = custom;
        currentRow_ = -1;
        lastRow_ = -1;
        history_.clear();
        redoStack_.clear();
        resetAdRecord();
        refreshDisplay();
    }));
    editor_->show();
    editor_->bringToFront();
}

// =============================================================================
//  保存矩阵到 JSON
//  原 save_matrix_to_file(name)：读旧文件 -> 同名则 askyesno 覆盖 / 否则 append
//      -> json.dump(data, f, ensure_ascii=False, indent=2) -> showinfo("成功", ...)
// =============================================================================
bool DemoGame::loadArchive() {
    archiveRows_.clear();
    std::string text;
    if (!readWholeFile(savePath_, text)) return false;
    if (text.empty()) return false;

    json::Value root;
    if (!json::parse(text, root, nullptr)) return false;
    if (!root.isArray()) return false;

    archiveRows_.reserve(root.size());
    for (std::size_t i = 0; i < root.size(); ++i) {
        archiveRows_.push_back(root.at(i));
    }
    return true;
}

bool DemoGame::writeArchive() {
    json::Value root = json::Value::array();
    for (const json::Value& item : archiveRows_) root.push_back(item);
    // 与原程序一致：ensure_ascii=False + indent=2（中文原样输出）
    return writeWholeFile(savePath_, root.dumpIndented(2));
}

// 原 rename_matrix() 里改完名字后直接写回文件；这里把它拆成"改内存 + 写文件"，
// 供存档管理窗口调用（窗口自己不碰文件）。
bool DemoGame::renameArchiveRow(std::size_t index, const std::wstring& newName) {
    if (index >= archiveRows_.size()) return false;
    // 原：items[idx][1]["name"] = new_name.strip()
    archiveRows_[index].set("name", json::Value(narrow(newName)));
    return writeArchive();
}

bool DemoGame::removeArchiveRow(std::size_t index) {
    if (index >= archiveRows_.size()) return false;
    archiveRows_.erase(archiveRows_.begin() + static_cast<std::ptrdiff_t>(index));
    return writeArchive();
}

void DemoGame::saveMatrixToFile(const std::wstring& name) {
    loadArchive();                        // 文件不存在 / 损坏时等同于 data = []

    const json::Value newMatrix = matrixToStringArray(matrix_);
    bool replaced = false;
    for (json::Value& item : archiveRows_) {
        if (item.isObject() && item.has("name") && item.get("name").isString() &&
            widen(item.get("name").asString()) == name) {
            if (!askOverwrite(name)) return;
            // 原程序只改这三个字段，其余键（如果有）保持不动
            item.set("rows", json::Value(static_cast<long long>(rows_)));
            item.set("cols", json::Value(static_cast<long long>(cols_)));
            item.set("matrix", newMatrix);
            replaced = true;
            break;
        }
    }
    if (!replaced) {
        json::Value item = json::Value::object();
        item.set("name", json::Value(narrow(name)));
        item.set("rows", json::Value(static_cast<long long>(rows_)));
        item.set("cols", json::Value(static_cast<long long>(cols_)));
        item.set("matrix", newMatrix);
        archiveRows_.push_back(item);
    }

    writeArchive();
    win_->info(L"矩阵 '" + name + L"' 已保存", L"成功");
}

// 原 save_matrix()：
//      name = askstring("保存矩阵", "请输入矩阵名称:", parent=self.master)
//      if name and name.strip(): save_matrix_to_file(name.strip())
//      elif name is not None: showwarning("警告", "名称不能为空")
//
//  注意顺序：先 strip 再判断是否为空。只输入空格时走的是"名称不能为空"
//  那条分支，而不是保存一个名字全是空格、文件名看起来一样的条目。
void DemoGame::saveMatrix() {
    std::wstring name;
    if (!promptName(L"保存矩阵", L"请输入矩阵名称:", name)) return;

    const std::wstring trimmed = trim(name);
    if (!trimmed.empty()) {
        saveMatrixToFile(trimmed);
    } else {
        win_->warn(L"名称不能为空", L"警告");
    }
}

// =============================================================================
//  存档界面
//  原 open_archive()：文件不存在 -> showinfo("提示", "暂无保存的矩阵")；
//  解析失败 -> showerror("错误", "无法读取存档文件")；否则开 500x400 的 Toplevel
// =============================================================================
void DemoGame::openArchive() {
    std::string text;
    if (!readWholeFile(savePath_, text)) {
        win_->info(L"暂无保存的矩阵", L"提示");
        return;
    }
    if (!loadArchive()) {
        win_->error(L"无法读取存档文件", L"错误");
        return;
    }

    archive_.reset();
    archive_.reset(new ArchiveWindow(this));
    archive_->show();
    archive_->bringToFront();
}

// =============================================================================
//  帮助 / 返回
// =============================================================================
void DemoGame::openHelp() {
    help::show(L"操作说明", help::Mode::Demo);      // 原：show_help(master, "demo")
}

// 原 back_to_main()：主窗口 deiconify + zoomed，然后销毁自己
// （C++ 侧主窗口的恢复由启动器在收到 WM_LAG_GAME_CLOSED 后处理）
void DemoGame::backToMain() {
    if (win_) win_->close();
}

// =============================================================================
//  询问（名称 / 覆盖确认）
// =============================================================================
bool DemoGame::promptName(const std::wstring& title, const std::wstring& prompt,
                          std::wstring& value, const std::wstring& initial) {
    if (promptHook_) return promptHook_(title, prompt, value, initial);
    return ui::Window::askString(title, prompt, value, initial);
}

// 原：messagebox.askyesno("覆盖", f"矩阵 '{name}' 已存在，是否覆盖？")
bool DemoGame::askOverwrite(const std::wstring& name) {
    return win_->confirm(L"矩阵 '" + name + L"' 已存在，是否覆盖？", L"覆盖");
}

// =============================================================================
//  a / d 连击
//  原 handle_a_key()：
//      if current_row is None: return
//      save_state()
//      same_row = (last_op_row == current_row)
//      if last_op_type == 'a' and same_row and last_op_factor is not None:
//          divisor = last_op_factor; row_scale(current_row, divisor); new_factor = divisor+1
//      else: new_factor = 2
//      row_divide(current_row, new_factor); 记录 a / new_factor / current_row
// =============================================================================
void DemoGame::resetAdRecord() {
    lastOpType_ = 0;
    lastOpFactor_ = 0;
    lastOpRow_ = -1;
}

void DemoGame::handleAKey() {
    if (currentRow_ < 0) return;
    saveState();
    const bool sameRow = (lastOpRow_ == currentRow_);
    int newFactor;
    if (lastOpType_ == L'a' && sameRow && lastOpFactor_ != 0) {
        const int divisor = lastOpFactor_;
        rowScale(matrix_, currentRow_, Expr(static_cast<long long>(divisor)));  // 撤销上次除法
        newFactor = divisor + 1;
    } else {
        newFactor = 2;
    }
    rowDivide(matrix_, currentRow_, Expr(static_cast<long long>(newFactor)));
    lastOpType_ = L'a';
    lastOpFactor_ = newFactor;
    lastOpRow_ = currentRow_;
    refreshDisplay();
}

// 原 handle_d_key()：与 handle_a_key 对称
void DemoGame::handleDKey() {
    if (currentRow_ < 0) return;
    saveState();
    const bool sameRow = (lastOpRow_ == currentRow_);
    int newFactor;
    if (lastOpType_ == L'd' && sameRow && lastOpFactor_ != 0) {
        const int factor = lastOpFactor_;
        rowDivide(matrix_, currentRow_, Expr(static_cast<long long>(factor)));  // 撤销上次乘法
        newFactor = factor + 1;
    } else {
        newFactor = 2;
    }
    rowScale(matrix_, currentRow_, Expr(static_cast<long long>(newFactor)));
    lastOpType_ = L'd';
    lastOpFactor_ = newFactor;
    lastOpRow_ = currentRow_;
    refreshDisplay();
}

// 原 handle_f_key()：取负并清空 a/d 记录
void DemoGame::handleFKey() {
    if (currentRow_ < 0) return;
    saveState();
    rowNegate(matrix_, currentRow_);
    resetAdRecord();
    refreshDisplay();
}

// =============================================================================
//  其它行操作（原 move_up / move_down / swap_with_last / subtract_last / add_last）
// =============================================================================
void DemoGame::moveUp() {
    if (currentRow_ < 0 || currentRow_ == 0) return;
    saveState();
    swapRows(matrix_, currentRow_, currentRow_ - 1);
    --currentRow_;
    resetAdRecord();
    refreshDisplay();
}

void DemoGame::moveDown() {
    if (currentRow_ < 0 || currentRow_ == rows_ - 1) return;
    saveState();
    swapRows(matrix_, currentRow_, currentRow_ + 1);
    ++currentRow_;
    resetAdRecord();
    refreshDisplay();
}

void DemoGame::swapWithLast() {
    if (currentRow_ < 0 || lastRow_ < 0 || currentRow_ == lastRow_) return;
    saveState();
    swapRows(matrix_, currentRow_, lastRow_);
    const int newCurrent = lastRow_;
    const int newLast    = currentRow_;
    currentRow_ = newCurrent;
    lastRow_    = newLast;
    resetAdRecord();
    refreshDisplay();
}

void DemoGame::subtractLast() {
    if (currentRow_ < 0 || lastRow_ < 0) return;
    saveState();
    rowSub(matrix_, currentRow_, lastRow_);
    resetAdRecord();
    refreshDisplay();
}

void DemoGame::addLast() {
    if (currentRow_ < 0 || lastRow_ < 0) return;
    saveState();
    rowAdd(matrix_, currentRow_, lastRow_);
    resetAdRecord();
    refreshDisplay();
}

// =============================================================================
//  选择行（原 select_row）
//      if row_idx < 0 or row_idx >= self.rows: return
//      if current_row is not None and row_idx != current_row:
//          reset_a_d_record(); last_row = current_row; current_row = row_idx
//      elif current_row is None: current_row = row_idx
//      点击同一行不做任何变化
// =============================================================================
void DemoGame::selectRow(int rowIndex, bool /*fromMouse*/) {
    if (rowIndex < 0 || rowIndex >= rows_) return;
    if (currentRow_ >= 0 && rowIndex != currentRow_) {
        resetAdRecord();
        lastRow_ = currentRow_;
        currentRow_ = rowIndex;
    } else if (currentRow_ < 0) {
        currentRow_ = rowIndex;
    }
    refreshDisplay();
}

// =============================================================================
//  历史记录（原 save_state / undo / redo）
//      save_state: history.append(deepcopy(matrix)); redo_stack.clear();
//                  if len(history) > 100: history.pop(0)
// =============================================================================
void DemoGame::saveState() {
    history_.push_back(matrix_);          // Matrix 值语义即 deepcopy
    redoStack_.clear();
    if (history_.size() > 100) {
        history_.erase(history_.begin()); // 原：self.history.pop(0)
    }
}

void DemoGame::undo() {
    if (history_.empty()) return;
    redoStack_.push_back(matrix_);
    matrix_ = history_.back();
    history_.pop_back();
    refreshDisplay();
    resetAdRecord();
}

void DemoGame::redo() {
    if (redoStack_.empty()) return;
    history_.push_back(matrix_);
    matrix_ = redoStack_.back();
    redoStack_.pop_back();
    refreshDisplay();
    resetAdRecord();
}

// =============================================================================
//  键盘事件（原 on_key_press）
//
//  注意 Ctrl 分支的两个细节，必须原样保留：
//    * Ctrl+1..9 只在 row < self.rows 时才 return；否则**继续往下走**
//      （键名是 '3' 之类，落到 else 分支 reset_a_d_record）。
//    * Ctrl+0 只有 rows >= 10 时才成立。
// =============================================================================
bool DemoGame::onKeyPress(wchar_t key, bool ctrl) {
    if (ctrl) {
        if (key >= L'1' && key <= L'9') {
            const int row = static_cast<int>(key - L'0') - 1;
            if (row < rows_) {
                selectRow(row, false);
                return true;
            }
        } else if (key == L'0' && rows_ >= 10) {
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
    default:   resetAdRecord(); return true;   // 原：else: self.reset_a_d_record()
    }
}

// =============================================================================
//  start_demo_mode
//  原 python：
//      rows = simpledialog.askinteger("行数", "请输入矩阵行数 (1~10):", 1, 10)
//      if rows is None: return
//      cols = simpledialog.askinteger("列数", "请输入矩阵列数 (1~10):", 1, 10)
//      if cols is None: return
//      if cols > rows: messagebox.showinfo("提示", f"列数({cols})大于行数({rows})，"
//          f"行变换仅对前{rows}列方阵部分有意义。\n其余列会跟随变化，但以灰色显示。")
//      game = DemoGame(root, rows, cols, settings, main_window)
// =============================================================================
std::unique_ptr<DemoGame> startDemoMode(const GameSettings& settings) {
    int rows = 0;
    if (!ui::Window::askInteger(L"行数", L"请输入矩阵行数 (1~10):", 1, 10, rows)) {
        return nullptr;                   // 用户取消
    }
    int cols = 0;
    if (!ui::Window::askInteger(L"列数", L"请输入矩阵列数 (1~10):", 1, 10, cols)) {
        return nullptr;                   // 用户取消
    }
    if (cols > rows) {
        // 这条提示只在"列数大于行数"时出现，是原程序里唯一说明灰列含义的地方。
        // 此时游戏窗口还没建立，因此直接用 MessageBoxW（静默模式下自动跳过）。
        if (!ui::silentMode()) {
            const std::wstring message =
                L"列数(" + toWString(cols) + L")大于行数(" + toWString(rows) +
                L")，行变换仅对前" + toWString(rows) +
                L"列方阵部分有意义。\n其余列会跟随变化，但以灰色显示。";
            MessageBoxW(nullptr, message.c_str(), L"提示", MB_OK | MB_ICONINFORMATION);
        }
    }
    return std::unique_ptr<DemoGame>(new DemoGame(rows, cols, settings));
}

}  // namespace lag
