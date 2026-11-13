// =============================================================================
//  launcher.cpp —— 启动器实现（对应原 v1.7 main.py）
// =============================================================================
#include "launcher.h"

#include "game_mode1.h"
#include "game_mode2.h"
#include "game_mode3.h"
#include "game_mode4.h"
#include "help_texts.h"
#include "textutil.h"

namespace lag {

namespace {

// 自定义消息：全部用 PostMessage 异步投递，
// 避免在游戏对象自身的调用栈里把它销毁（原程序用 master.after(10, ...) 达到同样目的）
const UINT WM_LAG_GAME_CLOSED  = WM_APP + 1;   // 游戏窗口被关闭
const UINT WM_LAG_WIN_MODE1    = WM_APP + 2;   // 化简模式通关
const UINT WM_LAG_WIN_MODE2    = WM_APP + 3;   // 复原模式通关

const int kMODE1_MIN = GameProgress::kMode1Min;
const int kMODE1_MAX = GameProgress::kMode1Max;
const int kMODE2_MIN = GameProgress::kMode2Min;
const int kMODE2_MAX = GameProgress::kMode2Max;

// 关卡号 -> 阶数：第 1、2 关是 2 阶，第 3、4 关是 3 阶 …… 上限 10 阶
int orderForPass(int pass) {
    int n = 2 + (pass - 1) / 2;
    if (n > 10) n = 10;
    return n;
}

}  // namespace

// -----------------------------------------------------------------------------
//  构造：对应 GameLauncher.__init__(master)
// -----------------------------------------------------------------------------
GameLauncher::GameLauncher() {
    setQuitOnDestroy(true);          // 启动器关闭 -> 整个程序退出
    // v1.7 的启动器是可缩放的，并在显示时最大化（master.state('zoomed')）
    create(L"线性代数小游戏 - 模式选择", 900, 640, true);
    progress_ = store_.load();       // 原：self.progress = self.load_progress()
}

bool GameLauncher::start() {
    // 先最大化，再按最大化之后的真实客户区尺寸排版。
    // 原程序的内容放在 place(relx=0.5, rely=0.5, anchor='center') 的容器里，
    // 窗口尺寸一变内容自动跟着居中；Win32 没有相对布局，
    // 所以必须等最终尺寸定下来之后再摆控件，否则内容会停在 900x640 的位置上。
    maximize();                      // 原：maximize_main_window() -> state('zoomed')
    buildUi();
    return true;
}

// -----------------------------------------------------------------------------
//  界面：整体放在一个垂直居中的容器里
//  原程序用 place(relx=0.5, rely=0.5, anchor='center') + pack，
//  这里换算成等价的手工像素坐标（以最大化后的客户区为基准重新居中）。
// -----------------------------------------------------------------------------
void GameLauncher::buildUi() {
    const int w = width();
    const int h = height();

    const int contentW = 470;
    const int left = (w - contentW) / 2;
    int y = (h - 430) / 2;
    if (y < 16) y = 16;

    // ---- 标题（Arial 18 加粗，pady 15）----
    ui::Style titleStyle;
    titleStyle.pointSize = 18;
    titleStyle.bold = true;
    titleStyle.bg = ui::color::kWhite;
    titleStyle.align = SS_CENTER;
    titleLabel_ = addLabel(L"选择游戏模式", 0, y, w, 40, titleStyle);
    y += 62;

    // ---- 第 1 行：化简模式 + 练习 ----
    ui::Style smallBtn;                 // ↺
    smallBtn.pointSize = 12;
    smallBtn.bg = ui::color::kPink;     // #ffcccc
    smallBtn.fg = ui::color::kTextDark;

    ui::Style mode1Style;               // #a8e6cf
    mode1Style.pointSize = 12;
    mode1Style.bg = ui::color::kSuccess;
    mode1Style.fg = ui::color::kTextDark;

    ui::Style practiceStyle;            // #ffff99
    practiceStyle.pointSize = 10;
    practiceStyle.bg = ui::color::kPractice;
    practiceStyle.fg = ui::color::kTextDark;

    resetMode1Btn_    = addButton(L"↺", left, y, 44, 34,
                                  [this]() { resetMode1Progress(); }, smallBtn);
    mode1Btn_         = addButton(L"", left + 52, y, 310, 34,
                                  [this]() { startMode1(); }, mode1Style);
    practiceMode1Btn_ = addButton(L"练习", left + 372, y, 88, 34,
                                  [this]() { practiceMode1(); }, practiceStyle);
    y += 44;

    // ---- 第 2 行：复原模式 + 练习 ----
    ui::Style mode2Style;               // #ffd3b5
    mode2Style.pointSize = 12;
    mode2Style.bg = ui::color::kOrange;
    mode2Style.fg = ui::color::kTextDark;

    resetMode2Btn_    = addButton(L"↺", left, y, 44, 34,
                                  [this]() { resetMode2Progress(); }, smallBtn);
    mode2Btn_         = addButton(L"", left + 52, y, 310, 34,
                                  [this]() { startMode2(); }, mode2Style);
    practiceMode2Btn_ = addButton(L"练习", left + 372, y, 88, 34,
                                  [this]() { practiceMode2(); }, practiceStyle);
    y += 44;

    // ---- 第 3 行：求逆模式（#b5d8ff）----
    ui::Style mode3Style;
    mode3Style.pointSize = 12;
    mode3Style.bg = ui::color::kBlue;
    mode3Style.fg = ui::color::kTextDark;
    mode3Btn_ = addButton(L"求逆模式 (自定义矩阵, 1~10阶)", left, y, contentW, 34,
                          [this]() { startMode3(); }, mode3Style);
    y += 44;

    // ---- 第 4 行：演示模式（#c0e0ff）----
    ui::Style mode4Style;
    mode4Style.pointSize = 12;
    mode4Style.bg = ui::color::kDemo;
    mode4Style.fg = ui::color::kTextDark;
    mode4Btn_ = addButton(L"演示模式 (自由矩阵)", left, y, contentW, 34,
                          [this]() { startMode4(); }, mode4Style);
    y += 52;

    // ---- 重置所有进度 ----
    ui::Style resetStyle;
    resetStyle.pointSize = 10;
    resetStyle.bg = ui::color::kPink;
    resetStyle.fg = ui::color::kTextDark;
    resetAllBtn_ = addButton(L"重置所有进度", (w - 160) / 2, y, 160, 30,
                             [this]() { resetAllProgress(); }, resetStyle);
    y += 44;

    // ---- 说明标签 ----
    ui::Style hintStyle;
    hintStyle.pointSize = 10;
    hintStyle.bg = ui::color::kWhite;
    hintStyle.fg = ui::color::kTextDark;
    hintStyle.align = SS_CENTER;
    const std::wstring hint =
        L"化简：随机矩阵→单位矩阵 | 复原：单位矩阵→目标矩阵 | "
        L"求逆：行变换求逆矩阵 | 演示：自由矩阵练习";
    int hintW = w - 40;
    if (hintW > 820) hintW = 820;
    addLabel(hint, (w - hintW) / 2, y, hintW, 24, hintStyle);

    // ---- 右上角：⚙️ 设置 与 ? 帮助 ----
    ui::Style toolStyle;
    toolStyle.pointSize = 14;
    toolStyle.bg = ui::color::kWhite;
    toolStyle.fg = ui::color::kTextDark;
    addButton(L"⚙️", w - 100, 10, 40, 34,
              [this]() { openSettings(); }, toolStyle);
    addButton(L"?", w - 54, 10, 40, 34,
              [this]() { help::show(L"操作说明", help::Mode::Main); }, toolStyle);

    // ---- 底部：作者与版本 ----
    ui::Style infoStyle;
    infoStyle.pointSize = 10;
    infoStyle.bg = ui::color::kWhite;
    infoStyle.fg = ui::color::kTextDark;
    infoStyle.align = SS_CENTER;
    infoLabel_ = addLabel(L"作者: hhjjyy  |  版本: 1.7", 0, h - 38, w, 24, infoStyle);

    refreshMode1Label();
    refreshMode2Label();

    uiBuilt_ = true;
    layoutW_ = w;
    layoutH_ = h;
}

// -----------------------------------------------------------------------------
//  客户区尺寸变化：按新尺寸整体重建界面
//
//  原程序的容器用 place(relx=0.5, rely=0.5, anchor='center')，
//  最大化 / 缩放窗口时内容会自动重新居中；Win32 这边所有坐标都是一次性算好的
//  绝对值，只能在尺寸变了之后把控件全部拆掉重建一遍。
// -----------------------------------------------------------------------------
void GameLauncher::onResize(int width, int height) {
    if (!uiBuilt_) return;                       // maximize() 里会先触发一次，此时还没建界面
    if (width == layoutW_ && height == layoutH_) return;
    destroyChildControls();
    uiBuilt_ = false;
    titleLabel_ = resetMode1Btn_ = mode1Btn_ = practiceMode1Btn_ = nullptr;
    resetMode2Btn_ = mode2Btn_ = practiceMode2Btn_ = nullptr;
    mode3Btn_ = mode4Btn_ = resetAllBtn_ = infoLabel_ = nullptr;
    buildUi();
}

// -----------------------------------------------------------------------------
//  按钮文字（v1.7 两个模式都是 1~18 关）
//      f"化简模式 (1-{MODE1_MAX}关) 当前进度: {self.progress['mode1']}/{MODE1_MAX}"
//      f"复原模式 (1-{MODE2_MAX}关) 当前进度: {self.progress['mode2']}/{MODE2_MAX}"
// -----------------------------------------------------------------------------
void GameLauncher::refreshMode1Label() {
    setText(mode1Btn_, L"化简模式 (1-" + toWString(kMODE1_MAX) + L"关) 当前进度: " +
                       toWString(progress_.mode1) + L"/" + toWString(kMODE1_MAX));
}

void GameLauncher::refreshMode2Label() {
    setText(mode2Btn_, L"复原模式 (1-" + toWString(kMODE2_MAX) + L"关) 当前进度: " +
                       toWString(progress_.mode2) + L"/" + toWString(kMODE2_MAX));
}

// -----------------------------------------------------------------------------
//  进度更新
// -----------------------------------------------------------------------------
void GameLauncher::updateMode1Progress(int newTotal) {
    if (newTotal >= kMODE1_MIN && newTotal <= kMODE1_MAX) progress_.mode1 = newTotal;
    else progress_.mode1 = (newTotal < kMODE1_MIN) ? kMODE1_MIN : kMODE1_MAX;
    store_.save(progress_);
    refreshMode1Label();
}

void GameLauncher::updateMode2Progress(int newTotal) {
    if (newTotal >= kMODE2_MIN && newTotal <= kMODE2_MAX) progress_.mode2 = newTotal;
    else progress_.mode2 = (newTotal < kMODE2_MIN) ? kMODE2_MIN : kMODE2_MAX;
    store_.save(progress_);
    refreshMode2Label();
}

// -----------------------------------------------------------------------------
//  重置进度
// -----------------------------------------------------------------------------
void GameLauncher::resetMode1Progress() {
    if (confirm(L"确定要重置化简模式的进度吗？将回到第1关。", L"确认重置")) {
        progress_.mode1 = kMODE1_MIN;
        store_.save(progress_);
        setText(mode1Btn_, L"化简模式 (1-" + toWString(kMODE1_MAX) +
                           L"关) 当前进度: 1/" + toWString(kMODE1_MAX));
        info(L"化简模式进度已重置为第1关", L"重置成功");
    }
}

void GameLauncher::resetMode2Progress() {
    if (confirm(L"确定要重置复原模式的进度吗？将回到第1关。", L"确认重置")) {
        progress_.mode2 = kMODE2_MIN;
        store_.save(progress_);
        setText(mode2Btn_, L"复原模式 (1-" + toWString(kMODE2_MAX) +
                           L"关) 当前进度: 1/" + toWString(kMODE2_MAX));
        info(L"复原模式进度已重置为第1关", L"重置成功");
    }
}

void GameLauncher::resetAllProgress() {
    if (confirm(L"确定要重置所有游戏进度吗？", L"确认重置")) {
        progress_.mode1 = kMODE1_MIN;
        progress_.mode2 = kMODE2_MIN;
        store_.save(progress_);                 // 设置项保留（与原程序一致）
        setText(mode1Btn_, L"化简模式 (1-" + toWString(kMODE1_MAX) +
                           L"关) 当前进度: 1/" + toWString(kMODE1_MAX));
        setText(mode2Btn_, L"复原模式 (1-" + toWString(kMODE2_MAX) +
                           L"关) 当前进度: 1/" + toWString(kMODE2_MAX));
        info(L"所有进度已重置为第1关", L"重置成功");
    }
}

// -----------------------------------------------------------------------------
//  设置窗口（对应 open_settings）
// -----------------------------------------------------------------------------
namespace {

class SettingsWindow : public ui::Window {
public:
    SettingsWindow(const GameSettings& current,
                   std::function<void(const GameSettings&)> onSave)
        : onSave_(std::move(onSave)) {
        setQuitOnDestroy(false);
        if (!create(L"设置", 340, 230, false)) return;

        ui::Style style;
        style.pointSize = 10;
        style.bg = ui::color::kWhite;
        style.fg = ui::color::kTextDark;

        fullscreenBox_ = addCheckBox(L"打开游戏时全屏显示", 24, 28, 292, 28,
                                     current.fullscreen, style);
        borderBox_ = addCheckBox(L"显示数字单元格边框", 24, 66, 292, 28,
                                 current.showBorder, style);

        ui::Style saveStyle;
        saveStyle.pointSize = 10;
        saveStyle.bg = ui::color::kBlue;
        saveStyle.fg = ui::color::kTextDark;
        addButton(L"保存", 120, 150, 100, 34, [this]() { save(); }, saveStyle);
    }

private:
    void save() {
        GameSettings result;
        result.fullscreen = isChecked(fullscreenBox_);
        result.showBorder = isChecked(borderBox_);
        if (onSave_) onSave_(result);
        close();
    }

    std::function<void(const GameSettings&)> onSave_;
    HWND fullscreenBox_ = nullptr;
    HWND borderBox_ = nullptr;
};

}  // namespace

void GameLauncher::openSettings() {
    // 窗口自身持有生命周期：关闭即销毁（与原 tkinter Toplevel 行为一致）
    SettingsWindow* window = new SettingsWindow(
        progress_.settings, [this](const GameSettings& updated) {
            progress_.settings = updated;
            store_.save(progress_);
            // 对应 Python 里 save_settings() 内部的 showinfo：
            //      messagebox.showinfo("设置已保存",
            //                          "设置已生效，下次打开游戏窗口将应用新设置。")
            //      settings_window.destroy()
            // 必须放在“保存”的回调里 —— 放在 open_settings 里会让设置窗口
            // 一打开就弹提示（什么也没点也弹）。
            info(L"设置已生效，下次打开游戏窗口将应用新设置。", L"设置已保存");
        });
    window->setOnClose([window]() { window->destroyNow(); });
    window->show();
    window->bringToFront();
}

// -----------------------------------------------------------------------------
//  模式 1：化简模式
//  原 start_mode1(current_pass=None)
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
//  模式 2：复原模式
// -----------------------------------------------------------------------------
void GameLauncher::startMode2(int currentPass) {
    if (currentPass < 0) currentPass = progress_.mode2;
    if (currentPass > kMODE2_MAX) {
        returnToLauncher();
        info(L"已完成所有复原关卡！", L"恭喜");
        return;
    }
    hide();
    pendingPass_ = currentPass;
    adoptGame(std::unique_ptr<GameBase>(
                  new RestoreGame(orderForPass(currentPass), progress_.settings, false)),
              WM_LAG_WIN_MODE2);
}

// -----------------------------------------------------------------------------
//  模式 3：求逆模式（无关卡进度）
// -----------------------------------------------------------------------------
void GameLauncher::startMode3() {
    hide();
    std::unique_ptr<InverseGame> mode = startCustomGame(progress_.settings);
    if (!mode) {
        returnToLauncher();
        return;
    }
    adoptGame(std::move(mode), 0);          // 求逆模式无关卡进度，不需要通关消息
}

// -----------------------------------------------------------------------------
//  模式 4：演示模式（无关卡进度）
// -----------------------------------------------------------------------------
void GameLauncher::startMode4() {
    hide();
    std::unique_ptr<DemoGame> mode = startDemoMode(progress_.settings);
    if (!mode) {
        returnToLauncher();
        return;
    }
    // DemoGame 不是 GameBase 的派生类，单独接进来
    ui::Window* window = mode->window();
    window->setOnClose([this]() { PostMessageW(handle(), WM_LAG_GAME_CLOSED, 0, 0); });
    demoGame_ = std::move(mode);
    window->bringToFront();
}

// -----------------------------------------------------------------------------
//  练习模式：只问阶数，通关后直接关窗，不推进进度
// -----------------------------------------------------------------------------
void GameLauncher::practiceMode1() {
    int n = 0;
    if (!ui::Window::askInteger(L"练习阶数", L"请输入矩阵阶数 (1~10):", 1, 10, n)) return;
    hide();
    pendingPass_ = -1;
    adoptGame(std::unique_ptr<GameBase>(
                  new SimplifyGame(n, progress_.settings, true)),
              0);                            // 0 = 练习模式：通关只关窗
}

void GameLauncher::practiceMode2() {
    int n = 0;
    if (!ui::Window::askInteger(L"练习阶数", L"请输入矩阵阶数 (1~10):", 1, 10, n)) return;
    hide();
    pendingPass_ = -1;
    adoptGame(std::unique_ptr<GameBase>(
                  new RestoreGame(n, progress_.settings, true)),
              0);
}

// -----------------------------------------------------------------------------
//  接管一个新创建的游戏：绑定关闭回调与通关回调并显示窗口
//    winMessage = 0      -> 练习模式 / 无关卡模式：通关直接关窗
//    winMessage = WM_... -> 正式关卡：通关后投递该消息，由启动器推进进度
// -----------------------------------------------------------------------------
void GameLauncher::adoptGame(std::unique_ptr<GameBase> game, unsigned int winMessage) {
    game_ = std::move(game);
    ui::Window* window = game_->window();
    // 游戏窗口关闭 -> 异步通知启动器恢复自己
    window->setOnClose([this]() { PostMessageW(handle(), WM_LAG_GAME_CLOSED, 0, 0); });

    if (winMessage == 0) {
        game_->setWinHook([this]() { PostMessageW(handle(), WM_LAG_GAME_CLOSED, 0, 0); });
    } else {
        const UINT message = winMessage;
        game_->setWinHook([this, message]() { PostMessageW(handle(), message, 0, 0); });
    }
    window->bringToFront();
}

// -----------------------------------------------------------------------------
//  安全地销毁当前游戏窗口与游戏对象
// -----------------------------------------------------------------------------
void GameLauncher::closeGameWindow() {
    if (demoGame_) {
        ui::Window* window = demoGame_->window();
        if (window) {
            window->setOnClose(nullptr);
            window->destroyNow();
        }
        demoGame_.reset();
    }
    if (!game_) return;
    ui::Window* window = game_->window();
    if (window) {
        window->setOnClose(nullptr);
        window->destroyNow();          // 先拆掉窗口句柄，再销毁对象
    }
    game_.reset();                     // ~GameBase 会解除全局键盘绑定
}

void GameLauncher::returnToLauncher() {
    bringToFront();                    // 原：self.master.deiconify()
    maximize();                        // 原：maximize_main_window()
}

// -----------------------------------------------------------------------------
//  自定义消息处理
// -----------------------------------------------------------------------------
bool GameLauncher::onMessage(UINT message, WPARAM, LPARAM) {
    switch (message) {
    case WM_LAG_GAME_CLOSED:
        // 对应 on_game_close / on_practice_close
        closeGameWindow();
        returnToLauncher();
        return true;

    case WM_LAG_WIN_MODE1: {
        const int newTotal = pendingPass_ + 1;
        updateMode1Progress(newTotal);
        closeGameWindow();
        if (newTotal <= kMODE1_MAX) startMode1(newTotal);
        else { returnToLauncher(); info(L"已完成所有化简关卡！", L"恭喜"); }
        return true;
    }

    case WM_LAG_WIN_MODE2: {
        const int newTotal = pendingPass_ + 1;
        updateMode2Progress(newTotal);
        closeGameWindow();
        if (newTotal <= kMODE2_MAX) startMode2(newTotal);
        else { returnToLauncher(); info(L"已完成所有复原关卡！", L"恭喜"); }
        return true;
    }

    default:
        return false;
    }
}

}  // namespace lag
