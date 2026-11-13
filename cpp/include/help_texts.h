// =============================================================================
//  help_texts.h —— 各模式的操作说明文本 + 统一的帮助窗口
// -----------------------------------------------------------------------------
//  对应原 Python v1.7 的 help_texts.py：
//      HELP_TEXTS = {"main": ..., "simplify": ..., }      // 文本字典
//      def show_help(parent, mode="main"): ...            // 帮助窗口
//
//  在 v1.4 的 C++ 版里，三种模式各自把说明文本硬编码在自己的 helpText() 里，
//  窗口尺寸也各不相同（400x500 / 450x550 / 500x600），"?"按钮的响应代码
//  则在 gamebase.cpp 里复制了一份 HelpWindow。这里把它们集中成一份：
//    * 文本用 latin1 窄字符串保存（见 .cpp 顶部注释），按 Mode 取用；
//    * 窗口尺寸、字体、配色只有一处定义，加新模式时不需要再抄一遍界面代码。
// =============================================================================
#ifndef LAG_HELP_TEXTS_H
#define LAG_HELP_TEXTS_H

#include <string>

// 帮助窗口需要返回 ui::Window*，这里把声明引进来即可，不必包含 win32ui.h
// （win32ui.h 会拖进 windows.h，容易污染包含它的翻译单元）
namespace lag {
namespace ui {
class Window;
}  // namespace ui
}  // namespace lag

namespace lag {
namespace help {

// 帮助文本的种类，对应原 Python 的 help_mode 字符串
enum class Mode { Main, Simplify, Restore, Inverse, Demo };

// 取某个模式的帮助正文（UTF-16，供 Win32 控件使用）
//
// 返回的指针指向静态存储区，调用方不需要释放，也不要在窗口存活期间修改它。
// 文本已经做过 strip（前后空白去掉），就是控件里应当逐字显示的内容。
const wchar_t* text(Mode mode);

// 打开标准化的帮助窗口（对应原 Python 的 show_help(parent, mode, title)）
//   title  : 窗口标题，默认 "操作说明"
//   size   : 550x500 逻辑像素（DPI 缩放由 ui::Window 负责）
//   内容   : 只读多行 EDIT 控件，白底黑字，Arial 10
//
// 用法（游戏窗口里一行即可）：
//     help::show(L"操作说明", help::Mode::Simplify);
//
// 生命周期说明（与项目里其它窗口的约定保持一致）：
//   * 帮助窗口 setQuitOnDestroy(false)，关闭它不会结束程序，
//     更不会影响调用方（游戏）窗口——它没有父窗口，两者互不隶属；
//   * 函数自己持有该窗口（文件内部唯一的 owner），调用方不需要 delete；
//   * 同一个进程同时只保留一个帮助窗口：再次调用会先关掉上一个，
//     然后把新窗口显示到最前，避免连点 "?" 堆出一排一模一样的窗。
//   * 返回新窗口的指针，方便测试或调用方 bringToFront / 查询内容；
//     正常使用时忽略返回值即可。窗口关闭后该指针失效，不要再使用。
ui::Window* show(const std::wstring& title = L"操作说明",
                 Mode mode = Mode::Main);

}  // namespace help
}  // namespace lag

#endif  // LAG_HELP_TEXTS_H
