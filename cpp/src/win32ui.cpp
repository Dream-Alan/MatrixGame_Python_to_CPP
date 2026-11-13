// =============================================================================
//  win32ui.cpp —— Win32 控件封装的实现
// =============================================================================
#include "win32ui.h"

#include <algorithm>

#include "textutil.h"

namespace lag {
namespace ui {

namespace {

const wchar_t* kWindowClass = L"LagGameWindowClass";

// 整个进程共用的键盘回调（对应 tkinter 的 bind_all）
GlobalKeyHandler& globalKeyHandler() {
    static GlobalKeyHandler handler;
    return handler;
}

// Esc 键回调
std::function<void()>& escapeHandler() {
    static std::function<void()> handler;
    return handler;
}

}  // namespace

void setGlobalKeyHandler(GlobalKeyHandler handler) {
    globalKeyHandler() = std::move(handler);
}

void setEscapeHandler(std::function<void()> handler) {
    escapeHandler() = std::move(handler);
}

namespace {
bool& silentFlag() {
    static bool silent = false;
    return silent;
}
}  // namespace

void setSilentMode(bool silent) { silentFlag() = silent; }
bool silentMode() { return silentFlag(); }

// -----------------------------------------------------------------------------
//  消息循环：全程序只有一个，所有窗口共用（对应 tkinter 的 mainloop）
// -----------------------------------------------------------------------------
int runMessageLoop() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // 先给全局键盘回调一次机会，这样即使按钮拿到了焦点，游戏快捷键依然有效
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_ESCAPE && escapeHandler()) {
                escapeHandler()();
                continue;
            }
            if (globalKeyHandler()) {
                const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                wchar_t ch = 0;
                const UINT vk = static_cast<UINT>(msg.wParam);
                if (vk >= 'A' && vk <= 'Z') {
                    ch = static_cast<wchar_t>(vk - 'A' + L'a');   // 统一成小写
                } else if (vk >= '0' && vk <= '9') {
                    ch = static_cast<wchar_t>(vk);
                }
                if (ch != 0 && globalKeyHandler()(ch, ctrl)) {
                    continue;                                     // 已被游戏消费
                }
            }
        }
        // 让 Tab / 方向键在窗口内的控件之间正常导航
        HWND root = msg.hwnd ? GetAncestor(msg.hwnd, GA_ROOT) : nullptr;
        if (root && IsDialogMessageW(root, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

// -----------------------------------------------------------------------------
//  构造 / 析构
// -----------------------------------------------------------------------------
Window::Window() {}

Window::~Window() {
    destroyNow();                 // 兜底：确保窗口句柄被释放
    for (auto& kv : fontCache_)  if (kv.second) DeleteObject(kv.second);
    for (auto& kv : brushCache_) if (kv.second) DeleteObject(kv.second);
    fontCache_.clear();
    brushCache_.clear();
}

void Window::destroyNow() {
    if (hwnd_ && IsWindow(hwnd_)) {
        HWND dying = hwnd_;
        hwnd_ = nullptr;
        // 先断开 this 指针，之后即使还有消息进来也不会访问正在析构的对象
        SetWindowLongPtrW(dying, GWLP_USERDATA, 0);
        DestroyWindow(dying);
    }
    hwnd_ = nullptr;
}

// -----------------------------------------------------------------------------
//  创建窗口
// -----------------------------------------------------------------------------
bool Window::create(const std::wstring& title, int width, int height,
                    bool resizable) {
    clientW_ = width;
    clientH_ = height;

    // 让程序在 125% / 150% 缩放的屏幕上依然按逻辑像素布局
    HDC screen = GetDC(nullptr);
    if (screen) {
        dpiScale_ = static_cast<double>(GetDeviceCaps(screen, LOGPIXELSX)) / 96.0;
        ReleaseDC(nullptr, screen);
    }
    if (dpiScale_ < 1.0) dpiScale_ = 1.0;

    static bool classRegistered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);

    if (!classRegistered) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize        = sizeof(wc);
        wc.style         = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc   = &Window::wndProcStatic;
        wc.hInstance     = inst;
        wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = CreateSolidBrush(color::kWindowBg);
        wc.lpszClassName = kWindowClass;
        if (!RegisterClassExW(&wc)) return false;
        classRegistered = true;
    }

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    if (resizable) style |= WS_THICKFRAME | WS_MAXIMIZEBOX;

    // 按客户区尺寸反推整个窗口尺寸
    RECT rect = {0, 0, scale(width), scale(height)};
    AdjustWindowRectEx(&rect, style, FALSE, 0);

    hwnd_ = CreateWindowExW(
        0, kWindowClass, title.c_str(), style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, inst, this);
    if (!hwnd_) return false;

    onCreated();
    return true;
}

LRESULT CALLBACK Window::wndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Window* self = nullptr;
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<Window*>(cs->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    return self->wndProc(hwnd, msg, wp, lp);
}

LRESULT Window::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        const int id  = LOWORD(wp);
        const int code = HIWORD(wp);
        if (onCommand(id, code)) return 0;
        auto it = controls_.find(id);
        if (it != controls_.end() && it->second.onClick) {
            if (code == BN_CLICKED || code == 0) {
                it->second.onClick();
                return 0;
            }
        }
        return 0;
    }

    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lp);
        if (dis->CtlType == ODT_BUTTON) {
            drawOwnerButton(dis);
            return TRUE;
        }
        break;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HWND control = reinterpret_cast<HWND>(lp);
        auto hit = hwndToId_.find(control);
        if (hit != hwndToId_.end()) {
            auto it = controls_.find(hit->second);
            if (it != controls_.end()) {
                HDC dc = reinterpret_cast<HDC>(wp);
                SetTextColor(dc, it->second.style.fg);
                SetBkColor(dc, it->second.style.bg);
                return reinterpret_cast<LRESULT>(brushFor(it->second.style.bg));
            }
        }
        break;
    }

    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wp);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, brushFor(color::kWindowBg));
        return 1;
    }

    case WM_SIZE:
        // 最大化 / 全屏 / 用户拖拽边框都会走到这里
        syncClientSize();
        onResize(clientW_, clientH_);
        // GameBase 不是 ui::Window 的派生类，只能用回调注册重排；
        // 少了这一句，拖动边框改变窗口大小时游戏界面就不会跟着重排。
        if (onResize_) onResize_(clientW_, clientH_);
        return 0;

    case WM_CLOSE:
        if (onClose_) {
            onClose_();          // 派生类可以决定是否真的关闭
        } else {
            DestroyWindow(hwnd);
        }
        return 0;

    case WM_DESTROY:
        onDestroy();
        if (quitOnDestroy_) PostQuitMessage(0);   // 主窗口关闭 -> 结束消息循环
        return 0;

    default:
        if (onMessage(msg, wp, lp)) return 0;
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// -----------------------------------------------------------------------------
//  字体 / 画刷缓存
// -----------------------------------------------------------------------------
HFONT Window::fontFor(const Style& style) {
    std::wstring key = std::wstring(style.face ? style.face : L"") + L"|" +
                       std::to_wstring(style.pointSize) + L"|" +
                       (style.bold ? L"1" : L"0");
    auto it = fontCache_.find(key);
    if (it != fontCache_.end()) return it->second;

    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfHeight  = -MulDiv(style.pointSize, static_cast<int>(dpiScale_ * 96), 72);
    lf.lfWeight  = style.bold ? FW_BOLD : FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    if (style.face) wcsncpy(lf.lfFaceName, style.face, LF_FACESIZE - 1);

    HFONT font = CreateFontIndirectW(&lf);
    fontCache_[key] = font;
    return font;
}

HBRUSH Window::brushFor(COLORREF color) {
    auto it = brushCache_.find(color);
    if (it != brushCache_.end()) return it->second;
    HBRUSH brush = CreateSolidBrush(color);
    brushCache_[color] = brush;
    return brush;
}

void Window::bindFont(HWND control, const Style& style) {
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(fontFor(style)), TRUE);
}

int Window::scale(int value) const {
    return static_cast<int>(value * dpiScale_ + 0.5);
}

bool Window::onCommand(int, int) { return false; }

// -----------------------------------------------------------------------------
//  控件工厂
// -----------------------------------------------------------------------------
HWND Window::addLabel(const std::wstring& text, int x, int y, int w, int h,
                      const Style& style, UINT extraStyle) {
    const int id = nextId_++;
    const UINT align = style.align & SS_TYPEMASK;
    UINT winAlign = SS_LEFT;
    if (align == SS_CENTER)     winAlign = SS_CENTER;
    else if (align == SS_RIGHT) winAlign = SS_RIGHT;

    HWND control = CreateWindowExW(
        0, L"Static", text.c_str(),
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | winAlign | extraStyle,
        scale(x), scale(y), scale(w), scale(h),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ControlInfo info;
    info.style = style;
    controls_[id] = info;
    hwndToId_[control] = id;
    ownedControls_.push_back(control);
    bindFont(control, style);
    return control;
}

HWND Window::addButton(const std::wstring& text, int x, int y, int w, int h,
                       Callback onClick, const Style& style) {
    const int id = nextId_++;
    // BS_OWNERDRAW：自己画背景色，才能还原 tkinter 按钮的配色
    HWND control = CreateWindowExW(
        0, L"Button", text.c_str(),
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        scale(x), scale(y), scale(w), scale(h),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ControlInfo info;
    info.style   = style;
    info.onClick = std::move(onClick);
    info.ownerDraw = true;
    controls_[id] = info;
    hwndToId_[control] = id;
    ownedControls_.push_back(control);
    bindFont(control, style);
    return control;
}

HWND Window::addClickableLabel(const std::wstring& text, int x, int y, int w, int h,
                               Callback onClick, const Style& style, UINT extraStyle) {
    const int id = nextId_++;
    const UINT align = style.align & SS_TYPEMASK;
    UINT winAlign = SS_LEFT;
    if (align == SS_CENTER)     winAlign = SS_CENTER;
    else if (align == SS_RIGHT) winAlign = SS_RIGHT;

    // SS_NOTIFY 让静态控件在被点击时向父窗口发送 WM_COMMAND
    HWND control = CreateWindowExW(
        0, L"Static", text.c_str(),
        WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_NOTIFY | winAlign | extraStyle,
        scale(x), scale(y), scale(w), scale(h),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ControlInfo info;
    info.style   = style;
    info.onClick = std::move(onClick);
    controls_[id] = info;
    hwndToId_[control] = id;
    ownedControls_.push_back(control);
    bindFont(control, style);
    return control;
}

HWND Window::addEdit(const std::wstring& text, int x, int y, int w, int h,
                     bool readOnly, UINT extraStyle, const Style& style) {
    const int id = nextId_++;
    const bool multiline = (extraStyle & ES_MULTILINE) != 0;

    DWORD dwStyle = WS_CHILD | WS_VISIBLE;
    if (multiline) {
        dwStyle |= ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_LEFT;
    } else {
        dwStyle |= ES_AUTOHSCROLL | (extraStyle & (ES_CENTER | ES_RIGHT | ES_LEFT));
    }
    if (readOnly) dwStyle |= ES_READONLY;

    HWND control = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"Edit", text.c_str(), dwStyle,
        scale(x), scale(y), scale(w), scale(h),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ControlInfo info;
    info.style = style;
    if (readOnly && !multiline) info.style.bg = color::kWindowBg;
    controls_[id] = info;
    hwndToId_[control] = id;
    ownedControls_.push_back(control);
    bindFont(control, style);
    return control;
}

// -----------------------------------------------------------------------------
//  控件操作
// -----------------------------------------------------------------------------
void Window::setText(HWND control, const std::wstring& text) {
    if (control) SetWindowTextW(control, text.c_str());
}

std::wstring Window::text(HWND control) const {
    if (!control) return std::wstring();
    const int len = GetWindowTextLengthW(control);
    std::wstring buffer(static_cast<std::size_t>(len) + 1, L'\0');
    GetWindowTextW(control, &buffer[0], len + 1);
    buffer.resize(static_cast<std::size_t>(len));
    return buffer;
}

void Window::setEnabled(HWND control, bool enabled) {
    if (control) EnableWindow(control, enabled ? TRUE : FALSE);
}

void Window::setVisible(HWND control, bool visible) {
    if (control) ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
}

void Window::setFocusTo(HWND control) {
    if (control) SetFocus(control);
}

void Window::selectAll(HWND control) {
    if (control) SendMessageW(control, EM_SETSEL, 0, -1);
}

void Window::moveControl(HWND control, int x, int y, int w, int h) {
    if (control) MoveWindow(control, scale(x), scale(y), scale(w), scale(h), TRUE);
}

void Window::destroyControl(HWND control) {
    if (!control) return;
    auto hit = hwndToId_.find(control);
    if (hit != hwndToId_.end()) {
        controls_.erase(hit->second);
        hwndToId_.erase(hit);
    }
    ownedControls_.erase(
        std::remove(ownedControls_.begin(), ownedControls_.end(), control),
        ownedControls_.end());
    DestroyWindow(control);
}

void Window::destroyChildControls() {
    std::vector<HWND> copy = ownedControls_;
    for (HWND control : copy) destroyControl(control);
    ownedControls_.clear();
    controls_.clear();
    hwndToId_.clear();
}

void Window::setColors(HWND control, COLORREF fg, COLORREF bg) {
    auto hit = hwndToId_.find(control);
    if (hit == hwndToId_.end()) return;
    auto it = controls_.find(hit->second);
    if (it == controls_.end()) return;
    it->second.style.fg = fg;
    it->second.style.bg = bg;
    InvalidateRect(control, nullptr, TRUE);      // 立即重绘
}

// -----------------------------------------------------------------------------
//  自绘按钮：还原 tkinter 按钮的底色
// -----------------------------------------------------------------------------
void Window::drawOwnerButton(LPDRAWITEMSTRUCT dis) {
    auto hit = hwndToId_.find(dis->hwndItem);
    if (hit == hwndToId_.end()) return;
    auto it = controls_.find(hit->second);
    if (it == controls_.end()) return;

    const Style& style = it->second.style;
    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;

    const bool pressed  = (dis->itemState & ODS_SELECTED) != 0;
    const bool disabled = (dis->itemState & ODS_DISABLED) != 0;

    COLORREF face = style.bg;
    COLORREF textColor = style.fg;
    if (disabled) {
        face = RGB(200, 200, 200);
        textColor = RGB(130, 130, 130);
    } else if (pressed) {
        face = RGB(GetRValue(face) * 8 / 10,
                   GetGValue(face) * 8 / 10,
                   GetBValue(face) * 8 / 10);
    }

    HBRUSH brush = CreateSolidBrush(face);
    FillRect(dc, &rc, brush);
    DeleteObject(brush);

    // 边框
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(GetRValue(face) * 7 / 10,
                                           GetGValue(face) * 7 / 10,
                                           GetBValue(face) * 7 / 10));
    HPEN oldPen = reinterpret_cast<HPEN>(SelectObject(dc, pen));
    HBRUSH oldBrush = reinterpret_cast<HBRUSH>(SelectObject(dc, GetStockObject(NULL_BRUSH)));
    Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);

    // 文本
    wchar_t caption[256] = {0};
    GetWindowTextW(dis->hwndItem, caption, 255);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, textColor);
    HFONT font = fontFor(style);
    HFONT oldFont = reinterpret_cast<HFONT>(SelectObject(dc, font));
    DrawTextW(dc, caption, -1, &rc,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(dc, oldFont);

    if (dis->itemState & ODS_FOCUS) {
        RECT focus = rc;
        InflateRect(&focus, -3, -3);
        DrawFocusRect(dc, &focus);
    }
}

// -----------------------------------------------------------------------------
//  显示
// -----------------------------------------------------------------------------
void Window::show(int cmdShow) {
    if (!hwnd_) return;
    ShowWindow(hwnd_, cmdShow);
    UpdateWindow(hwnd_);
}

void Window::close() {
    if (hwnd_) PostMessageW(hwnd_, WM_CLOSE, 0, 0);
}

void Window::bringToFront() {
    if (!hwnd_) return;
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    UpdateWindow(hwnd_);
}

// 从真实客户区刷新尺寸。窗口最大化 / 全屏之后必须调用，
// 否则 width()/height() 还是创建时请求的那对小尺寸，排版会全部挤在左上角。
void Window::syncClientSize() {
    if (!hwnd_) return;
    RECT rc;
    if (GetClientRect(hwnd_, &rc)) {
        // GetClientRect 给的是**物理像素**，而 width()/height() 的所有调用方
        // （各模式的居中排版）都把它当**逻辑像素**用，算完再交给 scale() 转成物理值。
        // 所以这里必须先除回逻辑值；否则在 125% / 150% 缩放的屏幕上，
        // 排版算出的偏移量会被 scale() 再乘一遍 dpiScale_，控件整体跑到右下角。
        // （100% 缩放下 dpiScale_ == 1，两种写法结果相同，问题完全看不出来。）
        clientW_ = static_cast<int>((rc.right - rc.left) / dpiScale_ + 0.5);
        clientH_ = static_cast<int>((rc.bottom - rc.top) / dpiScale_ + 0.5);
    }
}

// 测试专用：强制 DPI 缩放系数并立刻触发一次重排。
// 本机的 dpiScale_ 通常正好是 1.0，"物理值当逻辑值用"的排版 bug 在 100% 缩放下
// 完全不可见，回归测试只能靠它模拟 125% / 150% / 200% 的显示器。
void Window::setTestDpiScale(double value) {
    if (value < 1.0) value = 1.0;
    dpiScale_ = value;
    syncClientSize();
    onResize(clientW_, clientH_);
    if (onResize_) onResize_(clientW_, clientH_);
}

// 对应 tkinter 的 master.state('zoomed')
void Window::maximize() {
    if (!hwnd_) return;
    ShowWindow(hwnd_, SW_SHOWMAXIMIZED);
    syncClientSize();
    onResize(clientW_, clientH_);
    UpdateWindow(hwnd_);
}

// 对应 tkinter 的 attributes('-fullscreen', True)
// Win32 没有内置全屏，做法是记住原样式/位置，改成无边框 WS_POPUP 并铺满显示器。
void Window::setFullscreen(bool fullscreen) {
    if (!hwnd_ || fullscreen_ == fullscreen) return;

    if (fullscreen) {
        savedStyle_ = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
        GetWindowRect(hwnd_, &savedRect_);

        MONITORINFO info;
        ZeroMemory(&info, sizeof(info));
        info.cbSize = sizeof(info);
        GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &info);

        SetWindowLongPtrW(hwnd_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd_, HWND_TOP,
                     info.rcMonitor.left, info.rcMonitor.top,
                     info.rcMonitor.right - info.rcMonitor.left,
                     info.rcMonitor.bottom - info.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        fullscreen_ = true;
    } else {
        SetWindowLongPtrW(hwnd_, GWL_STYLE, savedStyle_);
        SetWindowPos(hwnd_, nullptr,
                     savedRect_.left, savedRect_.top,
                     savedRect_.right - savedRect_.left,
                     savedRect_.bottom - savedRect_.top,
                     SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
        fullscreen_ = false;
    }
    syncClientSize();
    onResize(clientW_, clientH_);
}

// -----------------------------------------------------------------------------
//  列表框（对应 tkinter 的 Listbox）
// -----------------------------------------------------------------------------
HWND Window::addListBox(int x, int y, int w, int h, const Style& style) {
    const int id = nextId_++;
    HWND control = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"ListBox", L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS,
        scale(x), scale(y), scale(w), scale(h),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ControlInfo info;
    info.style = style;
    controls_[id] = info;
    hwndToId_[control] = id;
    ownedControls_.push_back(control);
    bindFont(control, style);
    return control;
}

void Window::listBoxAdd(HWND list, const std::wstring& text) {
    if (list) SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
}

void Window::listBoxInsert(HWND list, int index, const std::wstring& text) {
    if (list) SendMessageW(list, LB_INSERTSTRING, static_cast<WPARAM>(index),
                           reinterpret_cast<LPARAM>(text.c_str()));
}

void Window::listBoxDelete(HWND list, int index) {
    if (list) SendMessageW(list, LB_DELETESTRING, static_cast<WPARAM>(index), 0);
}

void Window::listBoxClear(HWND list) {
    if (list) SendMessageW(list, LB_RESETCONTENT, 0, 0);
}

int Window::listBoxCount(HWND list) const {
    return list ? static_cast<int>(SendMessageW(list, LB_GETCOUNT, 0, 0)) : 0;
}

int Window::listBoxSelection(HWND list) const {
    if (!list) return -1;
    const LRESULT result = SendMessageW(list, LB_GETCURSEL, 0, 0);
    return (result == LB_ERR) ? -1 : static_cast<int>(result);
}

void Window::listBoxSetSelection(HWND list, int index) {
    if (list) SendMessageW(list, LB_SETCURSEL, static_cast<WPARAM>(index), 0);
}

// -----------------------------------------------------------------------------
//  复选框（对应 tkinter 的 tk.Checkbutton）
//  注意用 BS_AUTOCHECKBOX 而不是 BS_OWNERDRAW，这样由系统负责勾选状态与绘制；
//  状态用 BM_GETCHECK / BM_SETCHECK 读写。
// -----------------------------------------------------------------------------
HWND Window::addCheckBox(const std::wstring& text, int x, int y, int w, int h,
                         bool checked, const Style& style) {
    const int id = nextId_++;
    HWND control = CreateWindowExW(
        0, L"Button", text.c_str(),
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_LEFT | BS_VCENTER,
        scale(x), scale(y), scale(w), scale(h),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);

    ControlInfo info;
    info.style = style;
    info.style.bg = style.bg;
    controls_[id] = info;
    hwndToId_[control] = id;
    ownedControls_.push_back(control);
    bindFont(control, style);
    SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
    return control;
}

bool Window::isChecked(HWND box) const {
    if (!box) return false;
    return SendMessageW(box, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void Window::setChecked(HWND box, bool checked) {
    if (box) SendMessageW(box, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

// -----------------------------------------------------------------------------
//  消息框
// -----------------------------------------------------------------------------
// 消息框记录钩子（测试用）：非空时接管所有消息框，不真的弹窗。
static MessageHook& messageHook() {
    static MessageHook hook;
    return hook;
}

void setMessageHook(MessageHook hook) { messageHook() = std::move(hook); }

void Window::info(const std::wstring& text, const std::wstring& caption) const {
    if (messageHook()) { messageHook()(L"info", text, caption); return; }
    if (silentMode()) return;
    MessageBoxW(hwnd_, text.c_str(), caption.c_str(), MB_OK | MB_ICONINFORMATION);
}

void Window::warn(const std::wstring& text, const std::wstring& caption) const {
    if (messageHook()) { messageHook()(L"warn", text, caption); return; }
    if (silentMode()) return;
    MessageBoxW(hwnd_, text.c_str(), caption.c_str(), MB_OK | MB_ICONWARNING);
}

void Window::error(const std::wstring& text, const std::wstring& caption) const {
    if (messageHook()) { messageHook()(L"error", text, caption); return; }
    if (silentMode()) return;
    MessageBoxW(hwnd_, text.c_str(), caption.c_str(), MB_OK | MB_ICONERROR);
}

bool Window::confirm(const std::wstring& text, const std::wstring& caption) const {
    if (messageHook()) { messageHook()(L"confirm", text, caption); return true; }
    if (silentMode()) return true;
    return MessageBoxW(hwnd_, text.c_str(), caption.c_str(),
                       MB_YESNO | MB_ICONQUESTION) == IDYES;
}

// -----------------------------------------------------------------------------
//  模态输入框：对应 tkinter.simpledialog.askinteger
// -----------------------------------------------------------------------------
namespace {

// 专用的小对话框窗口：Enter 确定，Esc 取消
class InputDialog : public Window {
public:
    int  minValue = 0;
    int  maxValue = 0;
    int  value    = 0;
    bool integerMode = true;             // false 时按字符串处理（askString）
    std::wstring textValue;
    bool accepted = false;
    HWND edit     = nullptr;
    HWND okBtn    = nullptr;

    void submit() {
        const std::wstring raw = text(edit);
        if (!integerMode) {
            if (raw.empty()) {
                info(L"内容不能为空。", L"提示");
                setFocusTo(edit);
                selectAll(edit);
                return;
            }
            textValue = raw;
            accepted = true;
            DestroyWindow(handle());
            return;
        }

        int parsed = _wtoi(raw.c_str());
        if (parsed < minValue || parsed > maxValue) {
            std::wstring msg = L"请输入 " + std::to_wstring(minValue) + L" 到 " +
                               std::to_wstring(maxValue) + L" 之间的整数。";
            info(msg, L"阶数");
            setFocusTo(edit);
            selectAll(edit);
            return;
        }
        value = parsed;
        accepted = true;
        DestroyWindow(handle());
    }

    bool onCommand(int id, int notifyCode) override {
        if (okBtn && GetDlgCtrlID(okBtn) == id && (notifyCode == BN_CLICKED || notifyCode == 0)) {
            submit();
            return true;
        }
        return false;
    }
};

}  // namespace

bool Window::askInteger(const std::wstring& title, const std::wstring& prompt,
                        int minValue, int maxValue, int& value) {
    if (silentMode()) return false;      // 静默模式下等同于「用户取消」
    InputDialog dlg;
    dlg.minValue = minValue;
    dlg.maxValue = maxValue;
    dlg.value = minValue;

    const int w = 340;
    const int h = 150;
    if (!dlg.create(title, w, h)) return false;

    Style promptStyle;
    promptStyle.pointSize = 11;
    dlg.addLabel(prompt, 20, 22, w - 40, 24, promptStyle);

    Style editStyle;
    editStyle.pointSize = 12;
    editStyle.bg = color::kWhite;
    dlg.edit = dlg.addEdit(toWString(minValue), 20, 54, w - 40, 28, false, ES_CENTER, editStyle);

    Style okStyle;
    okStyle.bg = color::kBlue;
    dlg.okBtn = dlg.addButton(L"确定", w - 200, 98, 80, 32,
                              [&dlg]() { dlg.submit(); }, okStyle);
    Style cancelStyle;
    cancelStyle.bg = color::kPink;
    dlg.addButton(L"取消", w - 106, 98, 80, 32,
                  [&dlg]() { dlg.accepted = false; DestroyWindow(dlg.handle()); },
                  cancelStyle);

    dlg.show();
    dlg.setFocusTo(dlg.edit);
    dlg.selectAll(dlg.edit);

    // 模态消息循环：窗口销毁后退出
    MSG msg;
    while (IsWindow(dlg.handle()) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && (msg.wParam == VK_RETURN || msg.wParam == VK_ESCAPE)) {
            if (msg.wParam == VK_RETURN) dlg.submit();
            else DestroyWindow(dlg.handle());
            continue;
        }
        if (IsDialogMessageW(dlg.handle(), &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (dlg.accepted) value = dlg.value;
    return dlg.accepted;
}

// -----------------------------------------------------------------------------
//  模态文本输入框：对应 tkinter.simpledialog.askstring
// -----------------------------------------------------------------------------
bool Window::askString(const std::wstring& title, const std::wstring& prompt,
                       std::wstring& value, const std::wstring& initial) {
    if (silentMode()) return false;
    InputDialog dlg;
    dlg.integerMode = false;
    dlg.textValue = initial;

    const int w = 380;
    const int h = 150;
    if (!dlg.create(title, w, h)) return false;

    Style promptStyle;
    promptStyle.pointSize = 11;
    dlg.addLabel(prompt, 20, 22, w - 40, 24, promptStyle);

    Style editStyle;
    editStyle.pointSize = 12;
    editStyle.bg = color::kWhite;
    dlg.edit = dlg.addEdit(initial, 20, 54, w - 40, 28, false, ES_LEFT, editStyle);

    Style okStyle;
    okStyle.bg = color::kBlue;
    dlg.okBtn = dlg.addButton(L"确定", w - 200, 98, 80, 32,
                              [&dlg]() { dlg.submit(); }, okStyle);
    Style cancelStyle;
    cancelStyle.bg = color::kPink;
    dlg.addButton(L"取消", w - 106, 98, 80, 32,
                  [&dlg]() { dlg.accepted = false; DestroyWindow(dlg.handle()); },
                  cancelStyle);

    dlg.show();
    dlg.setFocusTo(dlg.edit);
    dlg.selectAll(dlg.edit);

    MSG msg;
    while (IsWindow(dlg.handle()) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && (msg.wParam == VK_RETURN || msg.wParam == VK_ESCAPE)) {
            if (msg.wParam == VK_RETURN) dlg.submit();
            else DestroyWindow(dlg.handle());
            continue;
        }
        if (IsDialogMessageW(dlg.handle(), &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (dlg.accepted) value = dlg.textValue;
    return dlg.accepted;
}

}  // namespace ui
}  // namespace lag
