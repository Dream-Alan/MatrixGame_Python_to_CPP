// =============================================================================
//  test_demo.cpp —— 演示模式（DemoGame）的无界面自动化测试
// -----------------------------------------------------------------------------
//  被测对象就是正式程序里的 DemoGame / DemoMatrixEditor / ArchiveWindow，
//  只是把窗口隐藏起来、关闭所有消息框（ui::setSilentMode），
//  然后像玩家按键一样调用 onKeyPress，检查矩阵、历史栈与显示状态。
//
//  覆盖：
//    * 初始矩阵是 rows×cols、元素落在 -3..3
//    * Ctrl+1..9 / Ctrl+0 选行；超出范围时按原程序语义"不处理"
//    * w s r q e a d f z x 十个键各自真的改变了矩阵
//    * a/d 连击的"先撤销上一次、因子再 +1"规则（含换行后重新从 2 开始）
//    * 撤销 / 重做恢复出完全相同的矩阵
//    * 保存 -> 加载 往返；且写出的 saved_matrices.json 与 CPython 的
//      json.dump(..., ensure_ascii=False, indent=2) **逐字节相同**（非方阵）
//    * 存档界面：列表文案、重命名、删除、尺寸不匹配的加载
//    * 自定义矩阵编辑器：预填 fmt(val)、2*a+1 这类符号表达式可用、
//      非法输入不会改动矩阵
//    * 灰列（列下标 >= min(rows, cols)）在选中行里也会变绿/变黄
//
//  与 test_game.cpp 的差异：演示模式不是 GameBase 派生类，所以这里用
//  ui::matrixcolor 里的具体颜色值来判断"哪一行被高亮"，而不是间接推断。
// =============================================================================
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "game_mode4.h"
#include "gamesettings.h"
#include "help_texts.h"
#include "matrix.h"
#include "matrixgrid.h"
#include "progress.h"
#include "textutil.h"
#include "win32ui.h"

using namespace lag;

namespace {

int g_pass = 0;
int g_fail = 0;
std::string g_log;

void check(bool condition, const std::string& what) {
    if (condition) {
        ++g_pass;
    } else {
        ++g_fail;
        g_log += "  FAIL: " + what + "\n";
        if (g_fail <= 60) std::printf("  FAIL: %s\n", what.c_str());
    }
}

// =============================================================================
//  测试用的窗口：记录每个控件创建时的窗口句柄与逻辑坐标。
//
//  演示模式自己创建 ui::Window，测试无法替换它；因此"单元格底色"这一项
//  单独用 MatrixGrid + 本记录窗口来验证（见 testSelectionAndColors 的 2.3），
//  这正是 game_mode4.cpp 里 refreshDisplay() 直接使用的那套绘制逻辑。
//
//  底色的读取方式：ui::Window 把 setColors() 写进内部的 style 表，
//  并在 WM_CTLCOLORSTATIC 里返回一个对应颜色的画刷。所以只要给控件发一条
//  WM_CTLCOLORSTATIC，把返回的画刷颜色取出来，就等于读到了"这个单元格现在
//  是什么底色"——不需要为了测试去改动 win32ui。
// =============================================================================
class RecordingWindow : public ui::Window {
public:
    struct Control {
        HWND hwnd = nullptr;
        int  x = 0;
        int  y = 0;
        int  w = 0;
        int  h = 0;
    };

    const std::vector<Control>& controls() const { return controls_; }

    // 该控件当前的画刷颜色（也就是 tkinter 里的 bg）
    COLORREF background(HWND control) const {
        HDC dc = GetDC(handle());
        HBRUSH brush = reinterpret_cast<HBRUSH>(
            SendMessageW(handle(), WM_CTLCOLORSTATIC,
                         reinterpret_cast<WPARAM>(dc),
                         reinterpret_cast<LPARAM>(control)));
        ReleaseDC(handle(), dc);
        if (!brush) return 0;

        LOGBRUSH lb;
        ZeroMemory(&lb, sizeof(lb));
        if (!GetObjectW(brush, sizeof(lb), &lb)) return 0;
        if (lb.lbStyle != BS_SOLID) return 0;
        return lb.lbColor;
    }

    HWND addLabel(const std::wstring& text, int x, int y, int w, int h,
                  const ui::Style& style = ui::Style(), UINT extraStyle = 0) {
        HWND hwnd = ui::Window::addLabel(text, x, y, w, h, style, extraStyle);
        Control c;
        c.hwnd = hwnd; c.x = x; c.y = y; c.w = w; c.h = h;
        controls_.push_back(c);
        return hwnd;
    }

    HWND addClickableLabel(const std::wstring& text, int x, int y, int w, int h,
                           ui::Callback onClick, const ui::Style& style = ui::Style(),
                           UINT extraStyle = 0) {
        HWND hwnd = ui::Window::addClickableLabel(text, x, y, w, h, std::move(onClick),
                                                  style, extraStyle);
        Control c;
        c.hwnd = hwnd; c.x = x; c.y = y; c.w = w; c.h = h;
        controls_.push_back(c);
        return hwnd;
    }

private:
    std::vector<Control> controls_;
};

// 与 game_mode4.cpp 里的布局常量保持一致（单元格 48×36）
const int kCellW = 48;
const int kCellH = 36;

// 枚举子窗口时用的探针（放在命名空间作用域，才能被无捕获 lambda 使用）
struct CellProbe {
    HWND* cells;                 // rows*cols 的行优先数组
    int rows;
    int cols;
};

struct Probes {
    HWND* list;
    HWND* rename;
    HWND* del;
    HWND* close;
};

// 在窗口的所有子孙控件里找 ListBox 与"重命名/删除/关闭"三个按钮
void collectArchiveControls(HWND root, Probes* probes) {
    EnumChildWindows(root, [](HWND hwnd, LPARAM param) -> BOOL {
        Probes* p = reinterpret_cast<Probes*>(param);
        wchar_t cls[64] = {0};
        GetClassNameW(hwnd, cls, 63);
        const std::wstring klass(cls);
        if (klass == L"ListBox") { *p->list = hwnd; return TRUE; }
        if (klass != L"Button") return TRUE;
        wchar_t text[64] = {0};
        GetWindowTextW(hwnd, text, 63);
        const std::wstring label(text);
        if (label == L"重命名")      *p->rename = hwnd;
        else if (label == L"删除")   *p->del = hwnd;
        else if (label == L"关闭")   *p->close = hwnd;
        return TRUE;
    }, reinterpret_cast<LPARAM>(probes));
}

Matrix intMatrix(const std::vector<std::vector<long long>>& values) {
    return Matrix::fromInts(values);
}

bool contains(const std::wstring& haystack, const std::wstring& needle) {
    return haystack.find(needle) != std::wstring::npos;
}

// 读取整个文件为 std::string（二进制），用于与 CPython 参照文件做字节比较
bool readBinary(const std::wstring& path, std::string& out) {
    out.clear();
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    char buffer[4096];
    std::size_t got = 0;
    while ((got = std::fread(buffer, 1, sizeof(buffer), f)) > 0) {
        out.append(buffer, got);
    }
    std::fclose(f);
    return true;
}

// 去掉 BOM，并把 CRLF 统一成 LF。
// 为什么必须归一化：CPython 的 json.dump() 写的是**文本模式**，
// Windows 上会把 '\n' 翻译成 '\r\n'（一个 54 行的存档就多出 54 个字节）；
// 本程序的 writeWholeFile() 走 Win32 WriteFile，写出的是 LF。
// 两种都是合法 JSON，且互相都能正确解析，因此比较时归一化换行，
// 剩下的差异才是真正的"序列化格式差异"。
std::string normalizeNewlines(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    std::size_t i = 0;
    if (in.size() >= 3 && static_cast<unsigned char>(in[0]) == 0xEF &&
        static_cast<unsigned char>(in[1]) == 0xBB &&
        static_cast<unsigned char>(in[2]) == 0xBF) {
        i = 3;
    }
    for (; i < in.size(); ++i) {
        if (in[i] == '\r' && i + 1 < in.size() && in[i + 1] == '\n') continue;
        out += in[i];
    }
    return out;
}

// 调用 CPython 生成参照文件。借助 cmd /c 先切到 tests 目录，
// 这样脚本内部不需要知道中文路径（cmd 的当前代码页处理中文很不可靠）。
int runPythonReference() {
    std::printf("  生成 CPython 参照文件 ...\n");
    const int rc = std::system(
        "cmd /c \"cd tests && "
        "C:\\Users\\DREAM\\AppData\\Local\\Programs\\Python\\Python314\\python.exe "
        "write_demo_reference.py demo_reference.json\"");
    return rc;
}

// =============================================================================
//  1. 初始矩阵
// =============================================================================
void testInitialMatrix() {
    seedRandom(20260621);

    RecordingWindow win;
    win.create(L"测试", 900, 700, false);
    DemoGame game(2, 3, GameSettings());
    // 演示模式自己建窗口，这里换不掉；但矩阵内容与窗口无关，直接查 game 即可。

    check(game.rows() == 2 && game.cols() == 3, "尺寸 2×3");
    check(game.matrix().rows() == 2 && game.matrix().cols() == 3,
          "矩阵是 rows×cols");
    check(game.activeCols() == 2, "active_cols = min(rows, cols) = 2");

    bool inRange = true;
    for (int i = 0; i < game.rows(); ++i) {
        for (int j = 0; j < game.cols(); ++j) {
            const Expr& v = game.matrix()[i][j];
            if (!v.isInteger()) { inRange = false; continue; }
            const long long n = static_cast<long long>(v.asFraction().numerator());
            if (n < -3 || n > 3) inRange = false;
        }
    }
    check(inRange, "初始元素都是 -3..3 的整数");

    // 随机性：两次生成的矩阵不应总是一样（用足够多的元素降低偶然性）
    Matrix first = game.matrix();
    game.newRandomMatrix();
    bool changed = false;
    for (int i = 0; i < game.rows() && !changed; ++i) {
        for (int j = 0; j < game.cols(); ++j) {
            if (game.matrix()[i][j] != first[i][j]) { changed = true; break; }
        }
    }
    check(changed, "newRandomMatrix 重新生成了矩阵");
    check(game.currentRow() == -1 && game.lastRow() == -1, "重新生成后清空选中");
    check(game.historySize() == 0, "重新生成后历史为空");

    // 1×1 与 10×10 的边界
    {
        DemoGame one(1, 1, GameSettings());
        check(one.rows() == 1 && one.cols() == 1 && one.activeCols() == 1, "1×1 边界");
    }
    {
        DemoGame ten(10, 10, GameSettings());
        check(ten.rows() == 10 && ten.cols() == 10 && ten.activeCols() == 10,
              "10×10 边界");
    }
    {
        DemoGame wide(1, 10, GameSettings());
        check(wide.activeCols() == 1, "1×10 时只有第 1 列是方阵部分");
    }
    std::printf("  初始矩阵 / 尺寸边界检查完成\n");
}

// =============================================================================
//  2. 选行状态机 + 单元格配色 + 灰列的高亮顺序
// =============================================================================
void testSelectionAndColors() {
    // 2.1 选行状态机：当前行（绿）/ 上一次行（黄）
    {
        DemoGame game(2, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 2, 3}, {4, 5, 6}}));
        check(game.currentRow() == -1, "载入后没有选中行");

        check(game.onKeyPress(L'2', true), "Ctrl+2 被消费");
        check(game.currentRow() == 1, "Ctrl+2 选中第 2 行（下标 1）");
        check(game.lastRow() == -1, "第一次选中没有上一次行");

        check(game.onKeyPress(L'1', true), "Ctrl+1 被消费");
        check(game.currentRow() == 0 && game.lastRow() == 1,
              "Ctrl+1 后当前行 0、上一次行 1");

        // 点同一行不做任何变化
        check(game.onKeyPress(L'1', true), "重复 Ctrl+1 被消费");
        check(game.currentRow() == 0 && game.lastRow() == 1, "点同一行状态不变");
    }

    // 2.2 2×3 的方阵部分是 2 列
    {
        DemoGame game(2, 3, GameSettings());
        check(game.activeCols() == 2, "2×3 的方阵部分为 2 列");
        game.selectRow(0);
        game.selectRow(1);
        check(game.currentRow() == 1 && game.lastRow() == 0, "选中第 2 行后第 1 行变黄");
    }

    // 2.2b Ctrl+0 选第 10 行（只有 rows >= 10 时才成立），
    //      以及 Ctrl+数字超出范围时的原程序语义："不处理，继续往下走"。
    {
        DemoGame ten(10, 3, GameSettings());
        check(ten.onKeyPress(L'0', true), "10 行时 Ctrl+0 被消费");
        check(ten.currentRow() == 9, "Ctrl+0 选中第 10 行（下标 9）");

        check(ten.onKeyPress(L'9', true), "Ctrl+9 被消费");
        check(ten.currentRow() == 8 && ten.lastRow() == 9, "Ctrl+9 选中第 9 行");
    }
    {
        // 只有 3 行时 Ctrl+0 不成立（rows < 10），会落到 switch 的 else 分支；
        // Ctrl+5 也超出范围（row=4 >= 3），同样继续往下走。
        DemoGame small(3, 3, GameSettings());
        small.selectRow(1);
        check(small.onKeyPress(L'5', true), "超出范围的 Ctrl+5 仍然被消费（原程序返回 True）");
        check(small.currentRow() == 1, "超出范围的 Ctrl+5 不改变选中行");

        small.selectRow(2);
        check(small.onKeyPress(L'0', true), "不足 10 行时 Ctrl+0 被消费（落到 else 分支）");
        check(small.currentRow() == 2, "不足 10 行时 Ctrl+0 不改变选中行");
    }

    // 2.2c 鼠标点击单元格（原 label.bind('<Button-1>', ...)）：
    //      直接向真实的单元格控件发一条 WM_LBUTTONDOWN，
    //      走的是 ui::Window 的点击标签 -> addClickableLabel 回调 -> selectRow。
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));

        HWND cells[3][3] = {{nullptr, nullptr, nullptr},
                            {nullptr, nullptr, nullptr},
                            {nullptr, nullptr, nullptr}};

        // 记下所有可点击的静态控件，按逻辑坐标归位。
        // 注意：网格原点是随客户区居中的（窗口会被最大化），不能再写死 (16,16)；
        // 这里先从真实控件里求出左上角，再按单元格尺寸换算行列。
        std::vector<std::pair<POINT, HWND>> statics;
        EnumChildWindows(game.window()->handle(), [](HWND hwnd, LPARAM param) -> BOOL {
            auto* list = reinterpret_cast<std::vector<std::pair<POINT, HWND>>*>(param);
            wchar_t cls[64] = {0};
            GetClassNameW(hwnd, cls, 63);
            if (std::wstring(cls) != L"Static") return TRUE;
            RECT r;
            GetWindowRect(hwnd, &r);
            POINT pt = {r.left, r.top};
            ScreenToClient(GetParent(hwnd), &pt);
            list->push_back({pt, hwnd});
            return TRUE;
        }, reinterpret_cast<LPARAM>(&statics));

        int originX = 0;
        int originY = 0;
        if (!statics.empty()) {
            originX = statics[0].first.x;
            originY = statics[0].first.y;
            for (const auto& item : statics) {
                if (item.first.x < originX) originX = item.first.x;
                if (item.first.y < originY) originY = item.first.y;
            }
        }

        for (const auto& item : statics) {
            const int col = (item.first.x - originX + 24) / 48;   // 单元格 48×36
            const int row = (item.first.y - originY + 18) / 36;
            if (row < 0 || row >= 3 || col < 0 || col >= 3) continue;
            HWND* slot = cells[row] + col;
            if (!*slot) *slot = item.second;
        }

        int found = 0;
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) if (cells[i][j]) ++found;
        }
        check(found == 9, "找到 9 个单元格控件，实际 " + std::to_string(found));

        if (cells[2][0]) {
            SendMessageW(cells[2][0], WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
            SendMessageW(cells[2][0], WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
            check(game.currentRow() == 2, "鼠标点击第 3 行 -> 当前行 2");
            check(game.lastRow() == -1, "第一次点击没有上一次行");
        }
        if (cells[0][2]) {
            SendMessageW(cells[0][2], WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 5));
            SendMessageW(cells[0][2], WM_LBUTTONUP, 0, MAKELPARAM(5, 5));
            check(game.currentRow() == 0 && game.lastRow() == 2,
                  "点击额外列所在的第 1 行也能选中（整行高亮）");
        }
    }

    // 2.3 直接验证 refresh_display 用到的那套绘制逻辑：
    //     原程序是"先按 j >= active_cols 取灰底，再判 current_row / last_row"，
    //     所以额外列在选中行里照样是绿/黄，而不是灰。
    {
        RecordingWindow win;
        win.create(L"网格测试", 900, 700, false);

        MatrixGrid grid;
        grid.create(&win, 16, 16, 2 /*rows*/, 3 /*cols*/,
                    48, 36, 14, true /*showBorder*/, true /*clickable*/,
                    nullptr, 2 /*grayColumns = active_cols*/);

        // 控件坐标是"逻辑像素"，实际窗口按 DPI 缩放；这里用窗口矩形反推逻辑坐标，
        // 这样断言在 100% / 125% / 150% 缩放下都成立。
        auto logicalLeftTop = [&win](HWND control, int& lx, int& ly) {
            RECT r;
            GetWindowRect(control, &r);
            POINT p = {r.left, r.top};
            ScreenToClient(win.handle(), &p);
            lx = static_cast<int>(p.x);
            ly = static_cast<int>(p.y);
        };

        // 把每个单元格按"逻辑坐标"归位，再读出它当前的底色
        auto collect = [&win, &logicalLeftTop](
                           const RecordingWindow::Control* cell[2][3]) {
            for (int i = 0; i < 2; ++i) {
                for (int j = 0; j < 3; ++j) cell[i][j] = nullptr;
            }
            for (const RecordingWindow::Control& c : win.controls()) {
                int lx = 0, ly = 0;
                logicalLeftTop(c.hwnd, lx, ly);
                const int col = (lx - 16) / 48;
                const int row = (ly - 16) / 36;
                if (row >= 0 && row < 2 && col >= 0 && col < 3) cell[row][col] = &c;
            }
        };

        const COLORREF white  = RGB(255, 255, 255);
        const COLORREF gray   = RGB(0xF0, 0xF0, 0xF0);
        const COLORREF green  = ui::matrixcolor::kCurrent;   // lightgreen
        const COLORREF yellow = ui::matrixcolor::kLast;      // lightyellow

        Matrix m = intMatrix({{1, 2, 3}, {4, 5, 6}});
        const RecordingWindow::Control* cell[2][3];

        grid.update(m, 0 /*currentRow*/, 1 /*lastRow*/, true /*highlight*/);
        collect(cell);

        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 3; ++j) {
                const std::string where =
                    "(" + std::to_string(i) + "," + std::to_string(j) + ")";
                if (!cell[i][j]) { check(false, "找不到单元格 " + where); continue; }

                check(win.text(cell[i][j]->hwnd) == widen(m[i][j].toString()),
                      "单元格文字 " + where + ": " +
                          narrow(win.text(cell[i][j]->hwnd)));

                COLORREF expected = (j >= 2) ? gray : white;
                if (i == 0) expected = green;
                else if (i == 1) expected = yellow;
                check(win.background(cell[i][j]->hwnd) == expected,
                      "单元格底色 " + where + " 期望 0x" +
                          std::to_string(static_cast<unsigned long>(expected)) +
                          " 实际 0x" + std::to_string(
                              static_cast<unsigned long>(win.background(cell[i][j]->hwnd))));
            }
        }

        // 关键断言：额外列（j = 2）在选中行里不是灰色
        check(cell[0][2] && win.background(cell[0][2]->hwnd) == green,
              "额外列在\"当前行\"里是 lightgreen 而不是浅灰");
        check(cell[1][2] && win.background(cell[1][2]->hwnd) == yellow,
              "额外列在\"上一次行\"里是 lightyellow 而不是浅灰");

        // 没有任何选中行时，额外列才是浅灰、方阵部分是白色
        grid.update(m, -1, -1, true);
        collect(cell);
        check(cell[0][2] && win.background(cell[0][2]->hwnd) == gray,
              "没有选中行时额外列是浅灰");
        check(cell[0][0] && win.background(cell[0][0]->hwnd) == white,
              "没有选中行时方阵部分是白色");

        // 额外列的内容与方阵部分一样会被更新（"其余列会跟随变化"）
        check(cell[0][2] && win.text(cell[0][2]->hwnd) == L"3",
              "额外列的文字也被刷新");

        // 不显示边框、不灰列、不可点击时也不应崩溃（对应 settings.show_border = false）
        MatrixGrid plain;
        plain.create(&win, 16, 200, 2, 2, 48, 36, 14, false, false, nullptr, -1);
        plain.update(m, -1, -1, false);
        check(plain.created(), "无边框网格创建成功");
        check(plain.rows() == 2 && plain.cols() == 2, "无边框网格尺寸正确");
    }
    std::printf("  选行状态机与单元格配色检查完成\n");
}

// =============================================================================
//  3. 十个按键真的改了矩阵
// =============================================================================
void testRowOperations() {
    // w：当前行与上一行交换
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));
        game.selectRow(2);
        game.onKeyPress(L'w', false);
        check(game.matrixText() == "1 1 1\n3 3 3\n2 2 2", "w 交换到上一行: " + game.matrixText());
        check(game.currentRow() == 1, "w 后当前行跟着上移");
        check(game.historySize() == 1, "w 记录了一次历史");
    }
    // w 在首行的边界：什么都不做
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));
        game.selectRow(0);
        game.onKeyPress(L'w', false);
        check(game.matrixText() == "1 1 1\n2 2 2\n3 3 3", "w 在首行无效果");
        check(game.historySize() == 0, "w 在首行不记录历史");
    }
    // s：当前行与下一行交换
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));
        game.selectRow(0);
        game.onKeyPress(L's', false);
        check(game.matrixText() == "2 2 2\n1 1 1\n3 3 3", "s 交换到下一行: " + game.matrixText());
        check(game.currentRow() == 1, "s 后当前行跟着下移");
    }
    // s 在末行的边界
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));
        game.selectRow(2);
        game.onKeyPress(L's', false);
        check(game.matrixText() == "1 1 1\n2 2 2\n3 3 3", "s 在末行无效果");
    }
    // r：与上一次选中的行交换（并交换绿黄身份）
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));
        game.selectRow(0);
        game.selectRow(2);
        game.onKeyPress(L'r', false);
        check(game.matrixText() == "3 3 3\n2 2 2\n1 1 1", "r 与上一次行交换: " + game.matrixText());
        check(game.currentRow() == 0 && game.lastRow() == 2, "r 后绿黄身份互换");
    }
    // r 没有上一次行时无效果
    {
        DemoGame game(3, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 1, 1}, {2, 2, 2}, {3, 3, 3}}));
        game.selectRow(1);
        game.onKeyPress(L'r', false);
        check(game.matrixText() == "1 1 1\n2 2 2\n3 3 3", "没有上一次行时 r 无效果");
        check(game.historySize() == 0, "没有上一次行时 r 不记录历史");
    }
    // q：当前行减去上一次行
    {
        DemoGame game(2, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 2, 3}, {10, 20, 30}}));
        game.selectRow(0);
        game.selectRow(1);
        game.onKeyPress(L'q', false);
        check(game.matrixText() == "1 2 3\n9 18 27", "q 减去上一次行: " + game.matrixText());
    }
    // e：当前行加上上一次行
    {
        DemoGame game(2, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, 2, 3}, {10, 20, 30}}));
        game.selectRow(0);
        game.selectRow(1);
        game.onKeyPress(L'e', false);
        check(game.matrixText() == "1 2 3\n11 22 33", "e 加上上一次行: " + game.matrixText());
    }
    // a：当前行除以 2
    {
        DemoGame game(2, 2, GameSettings());
        game.loadMatrix(intMatrix({{2, 4}, {6, 8}}));
        game.selectRow(0);
        game.onKeyPress(L'a', false);
        check(game.matrixText() == "1 2\n6 8", "a 行除以 2: " + game.matrixText());
    }
    // d：当前行乘以 2
    {
        DemoGame game(2, 2, GameSettings());
        game.loadMatrix(intMatrix({{1, 2}, {3, 4}}));
        game.selectRow(0);
        game.onKeyPress(L'd', false);
        check(game.matrixText() == "2 4\n3 4", "d 行乘以 2: " + game.matrixText());
    }
    // f：当前行取负
    {
        DemoGame game(2, 3, GameSettings());
        game.loadMatrix(intMatrix({{1, -2, 3}, {4, 5, 6}}));
        game.selectRow(0);
        game.onKeyPress(L'f', false);
        check(game.matrixText() == "-1 2 -3\n4 5 6", "f 行取负: " + game.matrixText());
    }
    // z / x：撤销与重做
    {
        DemoGame game(2, 2, GameSettings());
        game.loadMatrix(intMatrix({{1, 1}, {2, 2}}));
        game.selectRow(0);
        game.onKeyPress(L'd', false);
        const std::string afterD = game.matrixText();
        check(afterD == "2 2\n2 2", "d 之后: " + afterD);
        game.onKeyPress(L'z', false);
        check(game.matrixText() == "1 1\n2 2", "z 撤销回原矩阵: " + game.matrixText());
        game.onKeyPress(L'x', false);
        check(game.matrixText() == afterD, "x 重做回到 d 之后: " + game.matrixText());
    }
    // 没有选中行时，所有行操作都不产生历史
    {
        DemoGame game(2, 2, GameSettings());
        game.loadMatrix(intMatrix({{1, 1}, {2, 2}}));
        for (wchar_t k : {L'w', L's', L'r', L'q', L'e', L'a', L'd', L'f'}) {
            game.onKeyPress(k, false);
        }
        check(game.historySize() == 0, "未选中行时八个行操作都不记录历史");
        check(game.matrixText() == "1 1\n2 2", "未选中行时矩阵不变");
    }
    std::printf("  十个按键的行变换检查完成\n");
}

// =============================================================================
//  4. a / d 连击的"先撤销、再升阶"规则
// =============================================================================
void testEscalatingFactor() {
    DemoGame game(3, 2, GameSettings());
    game.loadMatrix(intMatrix({{12, 12}, {1, 1}, {1, 1}}));
    game.selectRow(0);

    // 第一次 a：除以 2
    game.onKeyPress(L'a', false);
    check(game.matrixText() == "6 6\n1 1\n1 1", "a 第一次除以 2: " + game.matrixText());
    // 第二次 a：先乘回 2，再除以 3
    game.onKeyPress(L'a', false);
    check(game.matrixText() == "4 4\n1 1\n1 1", "a 连击第二次除以 3: " + game.matrixText());
    // 第三次 a：先乘回 3，再除以 4
    game.onKeyPress(L'a', false);
    check(game.matrixText() == "3 3\n1 1\n1 1", "a 连击第三次除以 4: " + game.matrixText());

    // 换一行之后重新从 2 开始
    game.selectRow(1);
    game.onKeyPress(L'a', false);
    check(game.matrixText() == "3 3\n1/2 1/2\n1 1", "换行后 a 重新从 2 开始: " + game.matrixText());

    // d 的对称行为：连击是"先除以旧因子、再乘新因子"，
    // 所以矩阵依次是 ×2 -> (÷2×3)=×3 -> (÷3×4)=×4，而不是 ×2/×6/×24。
    DemoGame up(2, 2, GameSettings());
    up.loadMatrix(intMatrix({{1, 1}, {1, 1}}));
    up.selectRow(0);
    up.onKeyPress(L'd', false);
    check(up.matrixText() == "2 2\n1 1", "d 第一次乘以 2: " + up.matrixText());
    up.onKeyPress(L'd', false);
    check(up.matrixText() == "3 3\n1 1", "d 连击第二次先除 2 再乘 3: " + up.matrixText());
    up.onKeyPress(L'd', false);
    check(up.matrixText() == "4 4\n1 1", "d 连击第三次先除 3 再乘 4: " + up.matrixText());

    // 连击"撤销上一次"这一步要能被 z 一次性撤掉（save_state 只在第一次记）
    {
        DemoGame once(2, 2, GameSettings());
        once.loadMatrix(intMatrix({{6, 6}, {1, 1}}));
        once.selectRow(0);
        once.onKeyPress(L'a', false);        // 6/2 = 3
        once.onKeyPress(L'a', false);        // 3*2/3 = 2
        check(once.historySize() == 2, "两次 a 各自记了一次历史");
        once.onKeyPress(L'z', false);
        check(once.matrixText() == "3 3\n1 1", "撤销一次回到连击中间态");
        once.onKeyPress(L'z', false);
        check(once.matrixText() == "6 6\n1 1", "再撤销回到原始矩阵");
    }

    // 别的键会打断连击（原程序里未识别的键也会 reset_a_d_record）
    DemoGame broken(2, 2, GameSettings());
    broken.loadMatrix(intMatrix({{8, 8}, {1, 1}}));
    broken.selectRow(0);
    broken.onKeyPress(L'a', false);          // 8/2 = 4
    broken.onKeyPress(L'p', false);          // 未识别的键 -> 清空连击记录
    broken.onKeyPress(L'a', false);          // 重新从 2 开始：4/2 = 2
    check(broken.matrixText() == "2 2\n1 1", "连击被打断后重新从 2 开始: " + broken.matrixText());

    // 选行也会打断连击
    DemoGame sel(2, 2, GameSettings());
    sel.loadMatrix(intMatrix({{16, 16}, {1, 1}}));
    sel.selectRow(0);
    sel.onKeyPress(L'a', false);             // 16/2 = 8
    sel.selectRow(1);
    sel.selectRow(0);                        // 回到第 1 行 -> reset
    sel.onKeyPress(L'a', false);             // 8/2 = 4（若没 reset 会先 *2 再 /3）
    check(sel.matrixText() == "4 4\n1 1", "换行再换回来也重新从 2 开始: " + sel.matrixText());

    // f 会清空连击记录
    DemoGame neg(2, 2, GameSettings());
    neg.loadMatrix(intMatrix({{8, 8}, {1, 1}}));
    neg.selectRow(0);
    neg.onKeyPress(L'a', false);             // 4
    neg.onKeyPress(L'f', false);             // -4
    neg.onKeyPress(L'a', false);             // -4/2 = -2
    check(neg.matrixText() == "-2 -2\n1 1", "f 之后 a 重新从 2 开始: " + neg.matrixText());

    std::printf("  a/d 连击升阶规则检查完成\n");
}

// =============================================================================
//  5. 撤销 / 重做
// =============================================================================
void testUndoRedo() {
    DemoGame game(3, 3, GameSettings());
    game.loadMatrix(intMatrix({{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}));
    const std::string original = game.matrixText();

    game.selectRow(0);
    game.onKeyPress(L'd', false);
    const std::string step1 = game.matrixText();
    game.selectRow(1);
    game.onKeyPress(L'f', false);
    const std::string step2 = game.matrixText();

    check(game.historySize() == 2, "两次操作 -> 历史 2 条");
    check(game.redoSize() == 0, "操作会清空重做栈");

    game.onKeyPress(L'z', false);
    check(game.matrixText() == step1, "撤销一次回到 step1: " + game.matrixText());
    check(game.historySize() == 1 && game.redoSize() == 1, "撤销后栈长度正确");

    game.onKeyPress(L'z', false);
    check(game.matrixText() == original, "再撤销回到初始矩阵");
    check(game.historySize() == 0 && game.redoSize() == 2, "撤销到底后历史为空");

    game.onKeyPress(L'x', false);
    check(game.matrixText() == step1, "重做一次回到 step1");
    game.onKeyPress(L'x', false);
    check(game.matrixText() == step2, "再重做回到 step2");
    check(game.historySize() == 2 && game.redoSize() == 0, "重做到顶后重做栈为空");

    // 撤销到底后再按 z 不应崩溃，也不应改变矩阵
    game.onKeyPress(L'z', false);
    game.onKeyPress(L'z', false);
    game.onKeyPress(L'z', false);
    check(game.matrixText() == original, "多按几次 z 不会越界，矩阵停在初始状态");

    // 新操作会清空重做栈
    game.onKeyPress(L'x', false);
    check(game.redoSize() == 1, "重做栈有 1 条");
    game.selectRow(2);
    game.onKeyPress(L'f', false);
    check(game.redoSize() == 0, "新操作清空重做栈");

    // 保存 / 载入会清空两个栈
    game.loadMatrix(intMatrix({{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}));
    check(game.historySize() == 0 && game.redoSize() == 0, "loadMatrix 清空历史与重做栈");

    // 历史深度上限 100（原程序 history.pop(0)）
    DemoGame deep(2, 2, GameSettings());
    deep.loadMatrix(intMatrix({{1, 1}, {1, 1}}));
    deep.selectRow(0);
    for (int i = 0; i < 130; ++i) deep.onKeyPress(L'f', false);
    check(deep.historySize() == 100, "历史深度上限 100，实际 " +
                                     std::to_string(deep.historySize()));

    std::printf("  撤销 / 重做检查完成\n");
}

// =============================================================================
//  6. 存档 JSON：与 CPython 的 json.dump(..., ensure_ascii=False, indent=2) 比较
// =============================================================================
void testArchiveJson() {
    // 6.1 本程序写出的文件与 CPython 参照文件逐字节比较
    DemoGame game(3, 5, GameSettings());
    const std::wstring path = game.savePath();
    DeleteFileW(path.c_str());

    // 第 1 条：alpha（2×2 单位阵）
    {
        DemoGame a(2, 2, GameSettings());
        a.loadMatrix(intMatrix({{1, 0}, {0, 1}}));
        a.saveMatrixToFile(L"alpha");
    }
    // 第 2 条：demo_non_square（3×5，含分数与符号 —— 就是参照脚本里的那条）
    {
        Matrix m(3, 5);
        const char* cells[3][5] = {
            {"1", "2", "3", "4", "5"},
            {"-1/2", "0", "7", "-8", "9"},
            {"2*a + 1", "-b/3", "0", "1", "-1"},
        };
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 5; ++j) {
                Expr v;
                std::string err;
                check(Expr::tryParse(cells[i][j], v, &err),
                      std::string("参照数据可解析: ") + cells[i][j] + " " + err);
                m[i][j] = v;
            }
        }
        game.loadMatrix(m);
        game.saveMatrixToFile(L"demo_non_square");
    }
    // 第 3 条：中文名（验证 ensure_ascii=False）
    {
        DemoGame c(1, 1, GameSettings());
        Matrix m(1, 1);
        m[0][0] = Expr::symbol("a") + Expr(1LL);
        c.loadMatrix(m);
        c.saveMatrixToFile(L"符号测试");
    }

    std::string written;
    check(readBinary(path, written), "读取本程序写出的 saved_matrices.json");

    const int rc = runPythonReference();
    check(rc == 0, "CPython 参照脚本执行成功（返回 " + std::to_string(rc) + "）");

    std::string reference;
    const bool refOk = readBinary(L"tests\\demo_reference.json", reference);
    check(refOk, "读取 CPython 参照文件");
    if (refOk) {
        // 归一化换行后逐字节比较（原因见 normalizeNewlines 的注释）
        const std::string mine = normalizeNewlines(written);
        const std::string theirs = normalizeNewlines(reference);
        if (mine == theirs) {
            check(true, "saved_matrices.json 与 CPython json.dump 逐字节相同");
            std::printf("  byte-compare OK (%u bytes; CPython 文本模式写的是 CRLF，"
                        "本程序写 LF，归一化后一致)\n",
                        static_cast<unsigned>(mine.size()));
            check(written.find("\r\n") == std::string::npos,
                  "本程序写出的是 LF（Win32 WriteFile 不做文本模式翻译）");
            check(reference.find("\r\n") != std::string::npos,
                  "CPython 的参照文件确实带 CRLF（证明归一化是必要的）");
        } else {
            check(false, "saved_matrices.json 与 CPython 输出不一致（本程序 " +
                             std::to_string(mine.size()) + " 字节，参照 " +
                             std::to_string(theirs.size()) + " 字节，已归一化换行）");
            const std::size_t n = mine.size() < theirs.size()
                                      ? mine.size() : theirs.size();
            std::size_t diff = n;
            for (std::size_t i = 0; i < n; ++i) {
                if (mine[i] != theirs[i]) { diff = i; break; }
            }
            std::printf("  第一处差异在偏移 %u\n", static_cast<unsigned>(diff));
            const std::size_t from = diff > 40 ? diff - 40 : 0;
            std::printf("  C++ : %s\n", mine.substr(from, 120).c_str());
            std::printf("  PY  : %s\n", theirs.substr(from, 120).c_str());
        }
    }

    // 6.2 读回数据：3 条记录、字段与顺序都与写入时一致
    DemoGame reader(3, 5, GameSettings());
    check(reader.loadArchive(), "重新读回存档文件");
    check(reader.archiveRows().size() == 3, "存档里有 3 条记录，实际 " +
                                            std::to_string(reader.archiveRows().size()));
    if (reader.archiveRows().size() == 3) {
        const json::Value& first = reader.archiveRows()[0];
        check(first.get("name").asString() == "alpha", "第 1 条名字");
        check(first.get("rows").asInt() == 2 && first.get("cols").asInt() == 2,
              "第 1 条尺寸");

        const json::Value& second = reader.archiveRows()[1];
        check(second.get("name").asString() == "demo_non_square", "第 2 条名字");
        check(second.get("rows").asInt() == 3 && second.get("cols").asInt() == 5,
              "第 2 条是非方阵 3×5");
        check(second.get("matrix").isArray() && second.get("matrix").size() == 3,
              "第 2 条矩阵 3 行");
        check(second.get("matrix").at(2).at(0).asString() == "2*a + 1",
              "符号表达式按 fmt 的原样存字符串: " +
                  second.get("matrix").at(2).at(0).asString());

        check(reader.archiveRows()[2].get("name").asString() == "符号测试",
              "第 3 条中文名字（ensure_ascii=False）");
    }

    // 6.3 同名覆盖：条目数不变，内容被替换
    {
        DemoGame again(3, 5, GameSettings());
        again.loadMatrix(intMatrix({{9, 9, 9, 9, 9}, {9, 9, 9, 9, 9}, {9, 9, 9, 9, 9}}));
        again.saveMatrixToFile(L"demo_non_square");   // 静默模式 confirm() 返回 true
        DemoGame after(3, 5, GameSettings());
        check(after.loadArchive(), "覆盖后仍能读回");
        check(after.archiveRows().size() == 3, "覆盖不会新增条目");
        if (after.archiveRows().size() == 3) {
            check(after.archiveRows()[1].get("matrix").at(0).at(0).asString() == "9",
                  "覆盖后第 2 条的内容被替换");
            check(after.archiveRows()[1].get("rows").asInt() == 3 &&
                      after.archiveRows()[1].get("cols").asInt() == 5,
                  "覆盖后尺寸字段同步更新");
        }
    }

    // 6.4 "保存矩阵"这条用户路径（askString 在静默模式下会失败，
    //      因此用 prompt hook 模拟用户输入）
    {
        DemoGame ui(2, 2, GameSettings());
        ui.loadMatrix(intMatrix({{5, 6}, {7, 8}}));
        bool hookCalled = false;
        ui.setPromptHook([&hookCalled](const std::wstring& title,
                                       const std::wstring& prompt,
                                       std::wstring& value,
                                       const std::wstring& initial) {
            hookCalled = true;
            (void)initial;
            if (title == L"保存矩阵" && prompt == L"请输入矩阵名称:") {
                value = L"ui_path";
                return true;
            }
            return false;                        // 其它询问按"取消"处理
        });
        ui.saveMatrix();
        check(hookCalled, "保存矩阵会先弹出名称输入框（标题/提示文案已核对）");

        DemoGame verify(2, 2, GameSettings());
        check(verify.loadArchive(), "读回 ui_path");
        bool found = false;
        for (const json::Value& item : verify.archiveRows()) {
            if (item.get("name").asString() == "ui_path") {
                found = true;
                check(item.get("matrix").at(0).at(0).asString() == "5" &&
                          item.get("matrix").at(1).at(1).asString() == "8",
                      "ui_path 的内容正确");
            }
        }
        check(found, "存档里能找到 ui_path");

        // 空名字：原程序弹 showwarning("警告", "名称不能为空") 且不写文件
        DemoGame empty(2, 2, GameSettings());
        bool warned = false;
        empty.setPromptHook([&warned](const std::wstring& title,
                                      const std::wstring& prompt,
                                      std::wstring& value, const std::wstring& initial) {
            warned = (title == L"保存矩阵" && prompt == L"请输入矩阵名称:");
            (void)initial;
            value = L"   ";                  // 全是空格 -> strip 后为空
            return true;
        });
        DemoGame beforeEmpty(2, 2, GameSettings());
        check(beforeEmpty.loadArchive(), "读回写入空名字之前的存档");
        const std::size_t before = beforeEmpty.archiveRows().size();

        empty.saveMatrix();
        check(warned, "空名字路径确实走了\"保存矩阵\"的询问");

        DemoGame afterEmpty(2, 2, GameSettings());
        check(afterEmpty.loadArchive(), "读回写入空名字之后的存档");
        check(afterEmpty.archiveRows().size() == before, "空名字不会写入新条目");
    }

    // 6.5 用户取消名称输入：什么都不写
    {
        DemoGame cancel(2, 2, GameSettings());
        cancel.setPromptHook([](const std::wstring&, const std::wstring&,
                                std::wstring&, const std::wstring&) { return false; });
        DemoGame before(2, 2, GameSettings());
        before.loadArchive();
        const std::size_t count = before.archiveRows().size();
        cancel.saveMatrix();
        DemoGame after(2, 2, GameSettings());
        after.loadArchive();
        check(after.archiveRows().size() == count, "取消输入不会改动存档");
    }

    std::printf("  存档 JSON 与 CPython 字节比较完成\n");
}

// =============================================================================
//  7. 存档界面（ArchiveWindow）
// =============================================================================
void testArchiveWindow() {
    DemoGame game(2, 3, GameSettings());
    const std::wstring path = game.savePath();
    DeleteFileW(path.c_str());

    // 7.1 文件不存在时点"存档界面"：原程序只弹一句"暂无保存的矩阵"，不开窗
    game.openArchive();

    // 7.2 写入两条记录后打开存档界面
    {
        DemoGame a(2, 3, GameSettings());
        a.loadMatrix(intMatrix({{1, 2, 3}, {4, 5, 6}}));
        a.saveMatrixToFile(L"first");
    }
    {
        DemoGame b(3, 2, GameSettings());
        b.loadMatrix(intMatrix({{1, 2}, {3, 4}, {5, 6}}));
        b.saveMatrixToFile(L"second");
    }

    game.openArchive();
    // 列表文案：原程序是 f"{name}  ({rows}×{cols})"（两个空格）
    {
        DemoGame reader(2, 3, GameSettings());
        reader.loadArchive();
        check(reader.archiveRows().size() == 2, "存档里有 2 条记录");
    }
    check(game.historySize() == 0, "打开存档界面不影响游戏状态");

    // 7.3 加载尺寸不匹配的矩阵 -> 原程序 showerror("错误", "矩阵尺寸不匹配！...")
    //     这里直接走 loadMatrix 的错误分支（静默模式下只记录，不弹窗）
    {
        DemoGame mismatched(2, 3, GameSettings());
        check(!mismatched.loadMatrix(intMatrix({{1, 2}, {3, 4}})),
              "loadMatrix 拒绝尺寸不匹配的矩阵");
        check(mismatched.rows() == 2 && mismatched.cols() == 3, "拒绝后尺寸不变");
    }

    // 7.4 通过存档界面的公开入口做重命名 / 删除
    {
        DemoGame admin(2, 3, GameSettings());
        check(admin.loadArchive(), "读回存档以做改名 / 删除");
        check(admin.archiveRows().size() == 2, "改名前的条目数");
        check(admin.renameArchiveRow(0, L"renamed"), "重命名第 1 条");
        check(admin.archiveRows()[0].get("name").asString() == "renamed",
              "内存中的名字已更新");

        DemoGame verify(2, 3, GameSettings());
        verify.loadArchive();
        check(verify.archiveRows()[0].get("name").asString() == "renamed",
              "文件里的名字也已更新");
        check(verify.archiveRows()[0].get("rows").asInt() == 2 &&
                  verify.archiveRows()[0].get("cols").asInt() == 3,
              "重命名不改动尺寸字段");
        check(verify.archiveRows()[0].get("matrix").at(1).at(2).asString() == "6",
              "重命名不改动矩阵内容");

        check(verify.removeArchiveRow(0), "删除第 1 条");
        DemoGame afterDelete(2, 3, GameSettings());
        afterDelete.loadArchive();
        check(afterDelete.archiveRows().size() == 1, "删除后只剩 1 条");
        check(afterDelete.archiveRows()[0].get("name").asString() == "second",
              "剩下的是第二条");

        check(!verify.removeArchiveRow(99), "越界删除返回 false");
        check(!verify.renameArchiveRow(99, L"x"), "越界改名返回 false");
    }

    // 7.5 存档界面窗口本身能否创建出来，并检查它的真实控件
    {
        DemoGame host(2, 3, GameSettings());
        DeleteFileW(host.savePath().c_str());
        {
            DemoGame seed(2, 3, GameSettings());
            seed.loadMatrix(intMatrix({{1, 2, 3}, {4, 5, 6}}));
            seed.saveMatrixToFile(L"clickme");
        }

        host.openArchive();
        host.openArchive();                 // 再开一次不应崩溃（会先关掉旧的）
        check(host.rows() == 2 && host.cols() == 3, "开两次存档界面不会破坏游戏状态");

        // 存档窗口是顶层窗口（parent 为 nullptr），所以先从所有顶层窗口里找到它
        static HWND sArchiveWindow = nullptr;
        EnumWindows([](HWND hwnd, LPARAM) -> BOOL {
            wchar_t title[128] = {0};
            GetWindowTextW(hwnd, title, 127);
            if (std::wstring(title) == L"存档管理") { sArchiveWindow = hwnd; return FALSE; }
            return TRUE;
        }, 0);
        check(sArchiveWindow != nullptr, "找到标题为\"存档管理\"的顶层窗口");

        // 枚举存档窗口里的真实控件：ListBox 与三个按钮
        HWND listBox = nullptr;
        HWND renameBtn = nullptr;
        HWND deleteBtn = nullptr;
        HWND closeBtn = nullptr;
        Probes probes = {&listBox, &renameBtn, &deleteBtn, &closeBtn};
        if (sArchiveWindow) collectArchiveControls(sArchiveWindow, &probes);

        check(listBox != nullptr, "存档管理窗口里有列表控件");
        check(renameBtn && deleteBtn && closeBtn,
              "存档管理窗口里有重命名/删除/关闭按钮");

        if (listBox) {
            // 列表文案必须是 f"{name}  ({rows}×{cols})"（两个空格）
            wchar_t item[128] = {0};
            SendMessageW(listBox, LB_GETTEXT, 0, reinterpret_cast<LPARAM>(item));
            check(std::wstring(item) == L"clickme  (2×3)",
                  "列表文案为 \"名字  (行×列)\": " + narrow(std::wstring(item)));
            check(SendMessageW(listBox, LB_GETCOUNT, 0, 0) == 1, "列表里只有 1 条");
        }
    }

    // 7.6 损坏的存档文件 -> loadArchive 返回 false（原程序弹"无法读取存档文件"）
    {
        DemoGame broken(2, 3, GameSettings());
        check(writeWholeFile(broken.savePath(), "{ this is not json"),
              "写入损坏的存档文件");
        check(!broken.loadArchive(), "损坏的存档解析失败");
        broken.openArchive();               // 不应崩溃
        DeleteFileW(broken.savePath().c_str());
    }

    std::printf("  存档界面检查完成\n");
}

// =============================================================================
//  8. 自定义矩阵编辑器
// =============================================================================
void testCustomMatrixEditor() {
    DemoGame game(2, 3, GameSettings());
    game.loadMatrix(intMatrix({{1, -2, 3}, {4, 5, 6}}));

    game.customizeMatrix();
    DemoMatrixEditor* editor = game.editor();
    check(editor != nullptr, "customizeMatrix 打开了编辑窗口");
    if (!editor) return;
    check(editor->hasEntries(), "编辑窗口创建了输入框");
    check(editor->entryAt(0, 0) != nullptr && editor->entryAt(1, 2) != nullptr,
          "编辑窗口的输入框按 rows×cols 排布");

    // 预填内容必须是 fmt(val)
    if (editor->entryAt(0, 1)) {
        check(editor->text(editor->entryAt(0, 1)) == L"-2", "输入框预填 fmt(val) = -2");
    }
    if (editor->entryAt(1, 2)) {
        check(editor->text(editor->entryAt(1, 2)) == L"6", "输入框预填 fmt(val) = 6");
    }

    // 8.1 用户输入含字母的表达式（原程序的关键能力）
    struct Case { int row; int col; const wchar_t* text; const char* expect; };
    const Case cases[] = {
        {0, 0, L"a",        "a"},         // 纯符号
        {0, 1, L"2*a+1",    "2*a + 1"},   // 符号表达式（sympy 的打印形式）
        {0, 2, L"-3/4",     "-3/4"},      // 分数
        {1, 0, L"0",        "0"},
        {1, 1, L"-b/3",     "-b/3"},
        {1, 2, L"3*a - 2*b","3*a - 2*b"},
    };
    for (const Case& c : cases) {
        HWND edit = editor->entryAt(c.row, c.col);
        if (!edit) { check(false, "找不到输入框"); continue; }
        editor->setText(edit, c.text);
    }
    editor->submitForTest();

    check(game.matrixText() ==
              std::string("a 2*a + 1 -3/4\n0 -b/3 3*a - 2*b"),
          "自定义矩阵接受符号表达式: " + game.matrixText());
    check(game.currentRow() == -1 && game.lastRow() == -1, "自定义后清空选中");
    check(game.historySize() == 0 && game.redoSize() == 0, "自定义后清空历史");

    // 8.2 非法输入：矩阵保持不变，编辑窗口不关闭
    //     注意 "2**3" 在本项目的表达式解析器里是合法的（乘方，等于 8），
    //     因此非法用例必须选真正解析不了的形式。
    {
        Expr probe;
        std::string probeError;
        check(Expr::tryParse("2**3", probe, &probeError),
              "2**3 是合法表达式（乘方）: " + probe.toString());
        check(probe == 8, "2**3 == 8");
        check(!Expr::tryParse("2*", probe, &probeError), "2* 解析失败: " + probeError);
    }

    DemoGame bad(2, 2, GameSettings());
    bad.loadMatrix(intMatrix({{1, 2}, {3, 4}}));
    bad.customizeMatrix();
    DemoMatrixEditor* badEditor = bad.editor();
    check(badEditor != nullptr, "非法输入用例的编辑窗口已打开");
    if (badEditor) {
        HWND edit = badEditor->entryAt(0, 0);

        badEditor->setText(edit, L"2*");     // 表达式不完整
        badEditor->submitForTest();
        check(bad.matrixText() == "1 2\n3 4", "非法输入不会改动矩阵: " + bad.matrixText());
        check(bad.editor() != nullptr, "非法输入后编辑窗口仍然存在");

        // 空输入同样被拒绝（原程序 parse_expr 抛 ValueError("表达式不能为空")）
        badEditor->setText(edit, L"   ");
        badEditor->submitForTest();
        check(bad.matrixText() == "1 2\n3 4", "空输入不会改动矩阵");

        // 换成一个合法值再提交，这次应该成功并关闭窗口
        badEditor->setText(edit, L"2**3");
        badEditor->submitForTest();
        check(bad.matrixText() == "8 2\n3 4", "合法输入（2**3）被接受: " + bad.matrixText());
    } else {
        check(false, "编辑窗口未能打开");
    }

    // 8.3 1×1 与 10×10 的非方阵编辑窗口都能创建
    {
        DemoGame wide(1, 10, GameSettings());
        wide.customizeMatrix();
        check(wide.editor() != nullptr, "1×10 也能打开编辑窗口");
    }
    {
        DemoGame tall(10, 1, GameSettings());
        tall.customizeMatrix();
        check(tall.editor() != nullptr, "10×1 也能打开编辑窗口");
    }

    std::printf("  自定义矩阵编辑器检查完成\n");
}

// =============================================================================
//  9. 窗口本身（标题、按钮、控件创建）
// =============================================================================
void testWindowAndUi() {
    DemoGame game(3, 4, GameSettings());
    ui::Window* w = game.window();
    check(w != nullptr && w->handle() != nullptr, "窗口句柄有效");

    wchar_t title[256] = {0};
    GetWindowTextW(w->handle(), title, 255);
    const std::wstring titleText(title);
    check(contains(titleText, L"演示模式"), "窗口标题含\"演示模式\": " +
                                            narrow(titleText));
    check(contains(titleText, L"3×4"), "窗口标题含 3×4");

    // 5 个按钮：自定义矩阵 / 保存矩阵 / 存档界面 / ? / 返回主界面
    // （ui::Window::children() 里也包括矩阵单元格，所以这里只要求"至少"）
    check(w->children().size() >= 12 + 5, "子控件数量（12 个单元格 + 5 个按钮）");

    game.openHelp();                    // 帮助窗口（静默模式下仍会真的创建窗口）
    check(help::text(help::Mode::Demo) != nullptr, "演示模式的帮助文本存在");

    // 全屏 / 最大化设置不应崩溃
    {
        GameSettings fs;
        fs.fullscreen = true;
        DemoGame full(2, 2, fs);
        check(full.window() != nullptr, "全屏设置下窗口创建成功");
    }
    {
        GameSettings nb;
        nb.showBorder = false;
        DemoGame plain(2, 2, nb);
        check(plain.window() != nullptr, "无边框设置下窗口创建成功");
    }

    // 直接销毁一个还开着编辑窗口的游戏对象，确保析构顺序安全
    {
        DemoGame doomed(3, 3, GameSettings());
        doomed.customizeMatrix();
        check(doomed.editor() != nullptr, "析构前编辑窗口存在");
    }

    // startDemoMode 在静默模式下等价于"用户取消"（askInteger 返回 false）
    check(startDemoMode(GameSettings()) == nullptr, "静默模式下 startDemoMode 返回 nullptr");

    std::printf("  窗口与控件检查完成\n");
}

}  // namespace

int main() {
    ui::setSilentMode(true);            // 关闭所有消息框

    std::printf("== 初始矩阵 ==\n");                 testInitialMatrix();
    std::printf("== 选行与配色 ==\n");               testSelectionAndColors();
    std::printf("== 十个按键 ==\n");                 testRowOperations();
    std::printf("== a/d 连击 ==\n");                 testEscalatingFactor();
    std::printf("== 撤销/重做 ==\n");                testUndoRedo();
    std::printf("== 存档 JSON（对比 CPython）==\n"); testArchiveJson();
    std::printf("== 存档界面 ==\n");                 testArchiveWindow();
    std::printf("== 自定义矩阵 ==\n");               testCustomMatrixEditor();
    std::printf("== 窗口与控件 ==\n");               testWindowAndUi();

    std::printf("\n通过 %d 项，失败 %d 项\n", g_pass, g_fail);
    if (g_fail) {
        std::printf("\n失败明细：\n%s", g_log.c_str());
    }
    return g_fail == 0 ? 0 : 1;
}
