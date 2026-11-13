// =============================================================================
//  win32ui.h —— 极简 Win32 控件封装（用来替代原程序的 tkinter）
// -----------------------------------------------------------------------------
//  原程序用 tkinter 构建界面。C++ 这边不引入 Qt / MFC 等第三方库（课程设计环境
//  只有 MinGW），直接用 Windows 原生 API，把它包装成一套易用的类：
//
//      Window  —— 一个顶层窗口，负责控件创建、命令分发、关闭流程
//      addLabel / addButton / addEdit  —— 对应 tk.Label / tk.Button / tk.Entry
//      runMessageLoop()                —— 整个程序共用的消息循环（对应 mainloop）
//      setGlobalKeyHandler()           —— 对应 tkinter 的 bind_all('<Key>')
//
//  坐标系与原 tkinter 一致：以「客户区左上角」为原点的像素坐标，
//  并按 DPI 自动缩放，因此在 125% / 150% 缩放的屏幕上布局依然正确。
// =============================================================================
#ifndef LAG_WIN32UI_H
#define LAG_WIN32UI_H

#include <windows.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace lag {
namespace ui {

// 常用颜色（与原程序界面配色对应）
namespace color {
const COLORREF kWindowBg   = RGB(245, 247, 250);   // 窗口底色
const COLORREF kTextDark   = RGB( 33,  37,  41);   // 正文字色
const COLORREF kTextGray   = RGB(128, 128, 128);   // 提示文字
const COLORREF kPrimary    = RGB( 13, 110, 253);   // 主按钮蓝
const COLORREF kSuccess    = RGB(168, 230, 207);   // 化简模式按钮（#a8e6cf）
const COLORREF kOrange     = RGB(255, 211, 181);   // 复原模式按钮（#ffd3b5）
const COLORREF kBlue       = RGB(181, 216, 255);   // 求逆模式按钮（#b5d8ff）
const COLORREF kPink       = RGB(255, 204, 204);   // 重置按钮（#ffcccc）
const COLORREF kGray       = RGB(204, 204, 204);   // 返回按钮（#cccccc）
const COLORREF kPractice   = RGB(255, 255, 153);   // 练习按钮（#ffff99）
const COLORREF kDemo       = RGB(192, 224, 255);   // 演示模式按钮（#c0e0ff）
const COLORREF kWhite      = RGB(255, 255, 255);
}  // namespace color

// 控件文字样式
struct Style {
    int      pointSize  = 10;                    // 字号（磅）
    bool     bold       = false;
    COLORREF fg         = color::kTextDark;
    COLORREF bg         = color::kWindowBg;
    UINT     align      = SS_LEFT;               // 仅 Label 使用
    const wchar_t* face = L"Microsoft YaHei UI"; // 矩阵单元格用 Arial

    Style() {}
};

// 矩阵单元格配色（对应原 tkinter 的 lightgreen / lightyellow）
namespace matrixcolor {
const COLORREF kNormal  = RGB(255, 255, 255);
const COLORREF kCurrent = RGB(144, 238, 144);    // lightgreen：当前选中的行
const COLORREF kLast    = RGB(255, 255, 224);    // lightyellow：上一次选中的行
}  // namespace matrixcolor

// 按钮被点击时的回调
using Callback = std::function<void()>;

// 全局键盘回调：返回 true 表示按键已被处理，消息循环不再向下分发。
// 对应原程序 tkinter 的 bind_all('<Key>')——不管焦点在哪个控件上都能收到按键。
using GlobalKeyHandler = std::function<bool(wchar_t character, bool ctrl)>;

// 整个程序共用的消息循环（对应 tkinter 的 root.mainloop()）
int  runMessageLoop();
void setGlobalKeyHandler(GlobalKeyHandler handler);

// Esc 键回调（原程序用它退出全屏）
void setEscapeHandler(std::function<void()> handler);

// 静默模式：所有消息框都不弹出（info/warn/error 直接返回，
// confirm 返回 true，askInteger 返回 false）。
// 供 cpp/tests/test_game.cpp 做无界面自动化测试使用，正常运行时保持关闭。
void setSilentMode(bool silent);
bool silentMode();

// 消息框记录钩子（测试用）。装上之后 info/warn/error/confirm 不再真的弹窗，
// 而是把内容交给钩子，这样自动化测试就能断言“弹了几次、弹的是什么”。
// 钩子的 kind 取 L"info" / L"warn" / L"error" / L"confirm"。
using MessageHook = std::function<void(const wchar_t* kind,
                                       const std::wstring& text,
                                       const std::wstring& caption)>;
void setMessageHook(MessageHook hook);

class Window {
public:
    Window();
    virtual ~Window();

    // 创建窗口（此时还不显示）。width/height 为「逻辑像素」下的客户区尺寸。
    bool create(const std::wstring& title, int width, int height,
                bool resizable = false);

    HWND handle() const { return hwnd_; }
    int  width()  const { return clientW_; }
    int  height() const { return clientH_; }
    // 从真实客户区刷新 width()/height()。窗口被最大化或全屏之后，客户区会远大于
    // 创建时请求的尺寸，必须调用它才能拿到正确的排版基准。
    // 返回的是「逻辑像素」＝ 物理像素 / dpiScale_，与 create() 的入参同一单位。
    void syncClientSize();

    // 测试专用：强制 DPI 缩放系数并立刻触发一次重排。
    // 本机 dpiScale_ 通常正好是 1.0，"物理值当逻辑值用"的排版 bug 在 100% 缩放下
    // 完全不可见，回归测试只能靠它模拟 125% / 150% / 200% 的显示器。
    void setTestDpiScale(double value);
    double testDpiScale() const { return dpiScale_; }

    // ---- 控件工厂 ---------------------------------------------------------
    // extraStyle 用来自定义底层窗口风格，
    // 例如矩阵单元格传 WS_BORDER 就能得到原程序 relief='solid' 的边框效果
    //
    // addLabel / addClickableLabel 是 virtual：无界面测试要继承 Window 并
    // 记录每个单元格的句柄与逻辑坐标，才能断言"哪一行绿、哪一行黄、额外列灰"。
    // 行为完全不变（正常路径下没有派生类覆写它们）。
    virtual HWND addLabel(const std::wstring& text, int x, int y, int w, int h,
                          const Style& style = Style(), UINT extraStyle = 0);

    HWND addButton(const std::wstring& text, int x, int y, int w, int h,
                   Callback onClick, const Style& style = Style());

    // 可点击的 Label（矩阵单元格），对应 tkinter 的 label.bind('<Button-1>', ...)
    virtual HWND addClickableLabel(const std::wstring& text, int x, int y, int w, int h,
                                   Callback onClick, const Style& style = Style(),
                                   UINT extraStyle = 0);

    // 复选框，对应 tkinter 的 tk.Checkbutton
    HWND addCheckBox(const std::wstring& text, int x, int y, int w, int h,
                     bool checked, const Style& style = Style());
    bool isChecked(HWND box) const;
    void setChecked(HWND box, bool checked);

    // readOnly = true 时等价于只读展示框；
    // extraStyle 常用 ES_CENTER（居中）、ES_RIGHT（右对齐）、ES_MULTILINE
    HWND addEdit(const std::wstring& text, int x, int y, int w, int h,
                 bool readOnly = false, UINT extraStyle = ES_CENTER,
                 const Style& style = Style());

    // ---- 控件操作 ---------------------------------------------------------
    void setText(HWND control, const std::wstring& text);
    std::wstring text(HWND control) const;
    void setEnabled(HWND control, bool enabled);
    void setVisible(HWND control, bool visible);
    void setFocusTo(HWND control);
    void selectAll(HWND control);
    void moveControl(HWND control, int x, int y, int w, int h);
    void destroyControl(HWND control);
    // 销毁本窗口创建的所有控件，并清空内部记录。
    // 给"窗口尺寸变化后整体重建界面"的窗口用（启动器就是这种：
    // 原程序靠 place(relx=0.5, rely=0.5) 自动居中，Win32 只能重建）。
    void destroyChildControls();
    void setColors(HWND control, COLORREF fg, COLORREF bg);
    const std::vector<HWND>& children() const { return ownedControls_; }

    // ---- 显示 -------------------------------------------------------------
    void show(int cmdShow = SW_SHOW);
    void hide()  { show(SW_HIDE); }              // 对应 tkinter 的 withdraw()
    void close();                                // 触发关闭流程
    void bringToFront();                         // 显示并激活（对应 deiconify）
    void maximize();                             // 对应 tkinter 的 state('zoomed')
    // 无边框全屏（对应 attributes('-fullscreen', True)）；退出时恢复原样式
    void setFullscreen(bool fullscreen);
    bool isFullscreen() const { return fullscreen_; }
    // 立即销毁底层窗口句柄（对象本身仍然存在），用于安全地拆掉窗口
    void destroyNow();

    // ---- 列表框（对应 tkinter 的 Listbox，演示模式的"存档界面"用）--------
    HWND addListBox(int x, int y, int w, int h, const Style& style = Style());
    void listBoxAdd(HWND list, const std::wstring& text);
    void listBoxInsert(HWND list, int index, const std::wstring& text);
    void listBoxDelete(HWND list, int index);
    void listBoxClear(HWND list);
    int  listBoxCount(HWND list) const;
    int  listBoxSelection(HWND list) const;      // 没有选中时返回 -1
    void listBoxSetSelection(HWND list, int index);

    // ---- 模态文本输入框（对应 tkinter.simpledialog.askstring）-------------
    static bool askString(const std::wstring& title, const std::wstring& prompt,
                          std::wstring& value, const std::wstring& initial = L"");

    // ---- 消息框（对应 tkinter.messagebox）--------------------------------
    void info(const std::wstring& text,
              const std::wstring& caption = L"提示") const;
    void warn(const std::wstring& text,
              const std::wstring& caption = L"提示") const;
    void error(const std::wstring& text,
               const std::wstring& caption = L"错误") const;
    bool confirm(const std::wstring& text,
                 const std::wstring& caption = L"提示") const;

    // ---- 模态输入框（对应 tkinter.simpledialog.askinteger）----------------
    // 返回 false 表示用户点了取消
    static bool askInteger(const std::wstring& title, const std::wstring& prompt,
                           int minValue, int maxValue, int& value);
    // ---- 事件钩子（派生类覆写）-------------------------------------------
    void setOnClose(Callback cb) { onClose_ = std::move(cb); }

    // 客户区尺寸变化回调。GameBase 不是 Window 的子类，无法覆写 onResize，
    // 因此提供一个回调接口给它挂重新排版逻辑。
    void setResizeHandler(std::function<void(int, int)> handler) {
        onResize_ = std::move(handler);
    }

    // 该窗口销毁时是否结束整个程序（主窗口为 true，游戏窗口 / 对话框为 false）
    void setQuitOnDestroy(bool quit) { quitOnDestroy_ = quit; }

protected:
    virtual void onCreated() {}                                  // 窗口创建完成
    virtual bool onCommand(int id, int notifyCode);              // 派生类可拦截
    virtual bool onMessage(UINT /*message*/, WPARAM /*wp*/, LPARAM /*lp*/) { return false; }
    // 客户区尺寸变化（最大化 / 全屏 / 用户拖拽边框）。派生类在这里重新排版。
    virtual void onResize(int /*width*/, int /*height*/) {}
    virtual void onDestroy() {}                                  // 窗口销毁

    int scale(int value) const;                                  // 逻辑像素 -> 物理像素

    // 供派生类建立子窗口（自定义矩阵编辑器 / 操作说明）
    static LRESULT CALLBACK childProcStatic(HWND, UINT, WPARAM, LPARAM);

private:
    static LRESULT CALLBACK wndProcStatic(HWND, UINT, WPARAM, LPARAM);
    LRESULT wndProc(HWND, UINT, WPARAM, LPARAM);

    void drawOwnerButton(LPDRAWITEMSTRUCT dis);
    HFONT fontFor(const Style& style);
    HBRUSH brushFor(COLORREF color);
    void bindFont(HWND control, const Style& style);

    struct ControlInfo {
        Style style;
        Callback onClick;
        bool ownerDraw = false;
    };

    HWND hwnd_    = nullptr;
    int  clientW_ = 0;
    int  clientH_ = 0;
    int  nextId_  = 1000;

    std::map<int, ControlInfo>  controls_;       // 控件 id -> 信息
    std::map<HWND, int>         hwndToId_;       // 句柄 -> 控件 id
    std::map<std::wstring, HFONT> fontCache_;    // "字体名|字号|粗体" -> 字体
    std::map<COLORREF, HBRUSH>  brushCache_;     // 颜色 -> 画刷
    std::vector<HWND>           ownedControls_;

    Callback onClose_;
    std::function<void(int, int)> onResize_;
    double   dpiScale_ = 1.0;
    bool     quitOnDestroy_ = false;

    // 全屏状态（进入前的窗口样式与位置，退出时恢复）
    bool  fullscreen_ = false;
    DWORD savedStyle_ = 0;
    RECT  savedRect_ = {0, 0, 0, 0};
};

}  // namespace ui
}  // namespace lag

#endif  // LAG_WIN32UI_H
