// =============================================================================
//  help_texts.cpp —— 帮助文本表 + 统一的帮助窗口实现
// -----------------------------------------------------------------------------
//  文本来源：原 Python v1.7 的 help_texts.py。原文用三引号字符串书写，显示前
//  先 .strip()，所以这里同样去掉首尾空白，正文从第一行的【标题】开始，
//  中间的空白行与缩进全部保留（它们是正文的一部分）。
//
//  为什么用 LR"HELP(...)HELP" 这种带自定义分隔符的原始字符串：
//    * 正文里既有半角 " 也有全角 “”，若用默认的 LR"(...)"，
//      正文中任何一处 )" 都会提前结束字面量；
//    * 正文里有 / 和 ... 等字符，原始字符串不需要转义，逐字照抄最不容易出错；
//    * 原始字符串里的换行就是正文里的换行，因此行尾不能有多余空格。
//
//  文本里出现的特殊符号（都是正文内容，不是排版记号）：
//    • U+2022 项目符号     → U+2192 箭头     ↺ U+21BA 重置
//    ⚙️ U+2699 U+FE0F 设置按钮     × U+00D7 乘号     ≥ U+2265 大于等于
// =============================================================================
#include "help_texts.h"

#include <windows.h>

#include <cstddef>
#include <vector>

#include "win32ui.h"

namespace lag {
namespace help {

// =============================================================================
//  帮助正文
// =============================================================================
namespace {

// -----------------------------------------------------------------------------
//  主界面通用说明（对应 help_texts.py 的 main）
// -----------------------------------------------------------------------------
const wchar_t* const kMainText = LR"HELP(【游戏模式】
• 化简模式：将随机矩阵化为单位矩阵（1-18关，2→10阶）
• 复原模式：将单位矩阵变为随机目标矩阵（1-18关，2→10阶）
• 求逆模式：自定义可逆矩阵，通过行变换求逆矩阵（1-10阶）
• 演示模式：自由矩阵练习，无通关要求，支持任意m×n矩阵（1~10行，1~10列），可自定义、保存、加载矩阵

【练习模式】
化简模式和复原模式右侧的"练习"按钮：输入阶数（1~10）进行独立练习，不改变通关进度。

【通用操作】（需先选中当前矩阵的行）
• 选中行：鼠标单击 / Ctrl+数字键(1~阶数) / Ctrl+0(选第10行)
• 行操作：
    w/s    : 与上一行/下一行交换
    r      : 当前行与上一次选中的行交换
    q/e    : 当前行减去/加上上一次选中的行
    a/d    : 当前行除以/乘以 2，连续按则递增因子（3,4,5...）
    f      : 当前行取负
• 撤销/恢复：z / x
• 返回主界面：右下角按钮

【设置】
右上角⚙️按钮可切换全屏模式、数字单元格边框显示。

详细说明请在各模式内点击"?"按钮查看。)HELP";

// -----------------------------------------------------------------------------
//  化简模式说明（对应 help_texts.py 的 simplify）
// -----------------------------------------------------------------------------
const wchar_t* const kSimplifyText = LR"HELP(【游戏目标】
通过行变换将随机矩阵化为单位矩阵。最高阶数为 10 阶。

【选择行】
• 鼠标单击某行 → 选中（绿色）
• Ctrl + 数字键（1~当前阶数）→ 选中对应行
• Ctrl + 0（当阶数 ≥ 10 时）→ 选中第 10 行

【行操作】（需先选中当前行）
• w / s   : 与上一行/下一行交换
• r       : 当前行与上一次选中的行交换
• q       : 当前行减去上一次选中的行
• e       : 当前行加上上一次选中的行
• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...
• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...
• f       : 当前行取负（乘以 -1）

【撤销/恢复】
• z       : 撤销上一步
• x       : 恢复（重做）

【特殊规则】
• 乘除操作连续按同一键时因子递增；按其他键或鼠标点击不同行则重置为从2开始。
• 本模式共 18 关，每两关升一阶（2→3→...→10 阶）。

【提示】
• 上一次选中的行显示为黄色，当前行绿色。
• 右上角"?"按钮可随时查看此说明。
• 右下角"返回主界面"按钮可随时退出。)HELP";

// -----------------------------------------------------------------------------
//  复原模式说明（对应 help_texts.py 的 restore）
// -----------------------------------------------------------------------------
const wchar_t* const kRestoreText = LR"HELP(【游戏目标】
通过行变换将右侧的单位矩阵变为左侧的目标矩阵（随机生成的可逆矩阵）。最高阶数为 10 阶。

【界面布局】
• 左侧：目标矩阵（可独立重置）
• 右侧：当前矩阵（可独立重置为单位矩阵）
• 本模式共 18 关，每两关升一阶（2→3→...→10 阶）。

【选择行】（当前矩阵）
• 鼠标单击某行 → 选中（绿色）
• Ctrl + 数字键（1~当前阶数）→ 选中对应行
• Ctrl + 0（当阶数 ≥ 10 时）→ 选中第 10 行

【行操作】（需先选中当前行）
• w / s   : 与上一行/下一行交换
• r       : 当前行与上一次选中的行交换
• q       : 当前行减去上一次选中的行
• e       : 当前行加上上一次选中的行
• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...
• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...
• f       : 当前行取负（乘以 -1）

【撤销/恢复】
• z       : 撤销上一步
• x       : 恢复（重做）

【重置功能】
• 每个矩阵左上角都有 ↺ 按钮，分别重置对应矩阵（目标矩阵重新随机生成，当前矩阵恢复为单位矩阵）。

【提示】
• 上一次选中的行显示为黄色，当前行绿色。
• 右上角"?"按钮可随时查看此说明。
• 右下角"返回主界面"按钮可随时退出。)HELP";

// -----------------------------------------------------------------------------
//  求逆模式说明（对应 help_texts.py 的 inverse）
// -----------------------------------------------------------------------------
const wchar_t* const kInverseText = LR"HELP(【游戏目标】
通过行变换将左侧矩阵化为单位阵，右侧矩阵将同步记录变换过程，最终成为原矩阵的逆矩阵。
（这是线性代数中求逆矩阵的标准方法）最高阶数为 10 阶。

【初始设置】
• 打开程序后，首先输入矩阵阶数 n（1~10）。
• 左侧矩阵初始为随机生成的可逆整数矩阵，您也可以点击"自定义矩阵"按钮修改，或点击"随机矩阵"生成新的随机矩阵。
• 右侧矩阵为单位阵。

【操作方式】（作用于右侧矩阵，同时影响左侧）
• 鼠标单击右侧某行 → 选中（绿色）
• Ctrl + 数字键（1~当前阶数）→ 选中对应行
• Ctrl + 0（当阶数 ≥ 10 时）→ 选中第 10 行

【行操作】（需先选中右侧行）
• w / s   : 与上一行/下一行交换
• r       : 当前行与上一次选中的行交换
• q       : 当前行减去上一次选中的行
• e       : 当前行加上上一次选中的行
• a       : 当前行除以 2，连续按则先撤销上次除操作，再除以 3,4,5...
• d       : 当前行乘以 2，连续按则先撤销上次乘操作，再乘以 3,4,5...
• f       : 当前行取负（乘以 -1）

【撤销/恢复】
• z       : 撤销上一步
• x       : 恢复（重做）

【重置】
• 点击右侧"重置"按钮，将左侧矩阵恢复为最近一次自定义（或随机）的矩阵，右侧恢复为单位阵，并清空操作记录。

【胜利条件】
• 当左侧矩阵化为单位阵时，弹出窗口显示所有操作步骤以及右侧矩阵（即逆矩阵）。

【提示】
• 左侧矩阵不可直接点击，只能通过右侧操作间接改变。
• 操作步骤会按顺序记录，帮助您回顾求解过程。
• 右上角"?"按钮可随时查看此说明。
• 右下角"返回主界面"按钮可随时退出。)HELP";

// -----------------------------------------------------------------------------
//  演示模式说明（对应 help_texts.py 的 demo）
// -----------------------------------------------------------------------------
const wchar_t* const kDemoText = LR"HELP(【演示模式】
自由矩阵行变换练习，无通关要求。
• 支持任意 m×n 矩阵（1~10 行，1~10 列）
• 可自定义矩阵、保存到本地、加载历史矩阵
• 当列数大于行数时，额外列（超出方阵部分）将灰色显示——行变换对整行生效，但仅方阵部分有意义

【操作方式】（需先选中当前行）
• 选中行：鼠标单击 / Ctrl+数字键(1~行数) / Ctrl+0(选第10行)
• w/s    : 与上一行/下一行交换
• r      : 当前行与上一次选中的行交换
• q/e    : 当前行减去/加上上一次选中的行
• a/d    : 当前行除以/乘以 2，连续按则递增因子（3,4,5...）
• f      : 当前行取负
• z/x    : 撤销/恢复

【矩阵管理】
• 自定义矩阵：弹出表格编辑当前矩阵
• 保存矩阵：输入名称，保存到本地文件
• 存档界面：查看、重命名、删除、加载已保存的矩阵

【提示】
• 加载矩阵时，尺寸必须与当前窗口一致（否则需重新打开匹配尺寸的演示模式）。
• 右下角"返回主界面"按钮可随时退出。)HELP";

}  // namespace

// =============================================================================
//  按模式取正文
// -----------------------------------------------------------------------------
//  五份正文都是宽字符串字面量，编译器直接按执行字符集编码成 UTF-16，
//  中文、箭头、项目符号都不需要运行时转换，返回静态指针即可。
// =============================================================================
const wchar_t* text(Mode mode) {
    switch (mode) {
    case Mode::Main:     return kMainText;
    case Mode::Simplify: return kSimplifyText;
    case Mode::Restore:  return kRestoreText;
    case Mode::Inverse:  return kInverseText;
    case Mode::Demo:     return kDemoText;
    }
    return kMainText;    // 不可达：Mode 只有上面 5 个取值
}

// =============================================================================
//  帮助窗口
// =============================================================================
namespace {

// 帮助窗口的固定尺寸（逻辑像素，ui::Window 内部按 DPI 缩放）
const int kHelpWidth  = 550;
const int kHelpHeight = 500;

// 绕开一个名字遮蔽：ui::Window 有个成员函数也叫 text(HWND)，在派生类里
// 直接写 text(mode) 会优先解析到基类那个重载，所以统一走这个小包装。
const wchar_t* bodyOf(Mode mode) { return lag::help::text(mode); }

// 只读 EDIT 控件相对窗口的边距：四周 12，底部多留一点给滚动条
const int kHelpPadding   = 12;
const int kHelpBottomGap = 28;

// -----------------------------------------------------------------------------
//  进程内的帮助窗口登记表
//
//  show() 要能当一行语句调用，调用方不会接住窗口指针去 delete，所以所有权
//  只能留在这里。登记表是函数内的 static，程序退出时连同窗口一起析构
//  （ui::Window 的析构函数会 destroyNow，句柄一定被释放）。
//
//  窗口关闭时不能直接 delete 自己 —— 那一刻我们还在 Window::wndProc 的
//  WM_DESTROY 分支里，函数返回后还会读 this->quitOnDestroy_，删掉就是访问已
//  释放内存。因此 onDestroy 只把记录标记成"待回收"，等消息循环转回来
//  （或下一次 show）再真正 delete。
// -----------------------------------------------------------------------------
struct LiveHelpWindow {
    ui::Window* win = nullptr;
    bool        pendingDelete = false;   // 句柄已销毁，只等回收对象
    std::wstring title;                  // 用来判断能否复用
    Mode         mode = Mode::Main;
};

std::vector<LiveHelpWindow>& liveWindows() {
    static std::vector<LiveHelpWindow> list;
    return list;
}

// 回收所有已关闭的窗口对象。只应在不在 wndProc 栈上时调用。
void collectClosedWindows() {
    std::vector<LiveHelpWindow>& list = liveWindows();
    for (std::size_t i = 0; i < list.size();) {
        if (list[i].pendingDelete) {
            delete list[i].win;              // ~Window -> destroyNow（句柄已置空）
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

// 把刚销毁句柄的窗口标记为待回收（按指针查找，避免持有会失效的迭代器）
void markWindowClosed(ui::Window* win) {
    std::vector<LiveHelpWindow>& list = liveWindows();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].win == win) list[i].pendingDelete = true;
    }
}

// -----------------------------------------------------------------------------
//  帮助窗口本体：一个只读多行 EDIT
// -----------------------------------------------------------------------------
class HelpWindow : public ui::Window {
public:
    HelpWindow() {
        // 关闭帮助窗口绝不能结束程序，也不会影响调用它的游戏窗口
        setQuitOnDestroy(false);
    }

    ~HelpWindow() override {
        // 对象被回收时把自己从登记表里摘掉，只留一个空壳，免得被重复 delete
        std::vector<LiveHelpWindow>& list = liveWindows();
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (list[i].win == this) {
                list[i].win = nullptr;
                list[i].pendingDelete = true;
                break;
            }
        }
    }

    // 对应原 show_help 里那个 tk.Text：白底黑字、Arial 10、只读、可滚动
    void build(const std::wstring& title, Mode mode) {
        if (!create(title, kHelpWidth, kHelpHeight, true)) return;

        ui::Style style;
        style.pointSize = 10;
        style.bg = ui::color::kWhite;
        style.fg = RGB(0, 0, 0);
        style.face = L"Arial";

        HWND editor = addEdit(bodyOf(mode), kHelpPadding, kHelpPadding,
                              kHelpWidth - kHelpPadding * 2,
                              kHelpHeight - kHelpPadding - kHelpBottomGap,
                              true, ES_MULTILINE | ES_LEFT, style);

        // 光标与滚动条回到开头，否则打开时停在文本末尾
        SendMessageW(editor, EM_SETSEL, 0, 0);
        SendMessageW(editor, EM_SCROLLCARET, 0, 0);
    }

protected:
    void onDestroy() override { markWindowClosed(this); }
};

}  // namespace

// =============================================================================
//  show
// =============================================================================
ui::Window* show(const std::wstring& title, Mode mode) {
    collectClosedWindows();              // 先回收上一次关掉的窗口

    std::vector<LiveHelpWindow>& list = liveWindows();

    // 已经开着同样内容的说明：直接拿到最前面，不重复开窗
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].pendingDelete || !list[i].win) continue;
        if (list[i].title == title && list[i].mode == mode &&
            IsWindow(list[i].win->handle())) {
            list[i].win->bringToFront();
            return list[i].win;
        }
    }
    // 其余还开着的说明一律关掉，保证屏幕上只有一份帮助窗口
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (!list[i].pendingDelete && list[i].win) list[i].win->close();
    }

    HelpWindow* win = new HelpWindow();
    win->build(title, mode);

    LiveHelpWindow entry;
    entry.win   = win;
    entry.title = title;
    entry.mode  = mode;
    list.push_back(entry);

    win->show();
    return win;
}

}  // namespace help
}  // namespace lag
