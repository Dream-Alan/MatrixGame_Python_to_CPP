// =============================================================================
//  capture_ui.cpp —— 把每个界面自绘成 BMP 图片（仅用于开发期目视检查）
// -----------------------------------------------------------------------------
//  在无法交互式操作桌面的环境里，用 PrintWindow 把窗口连同子控件渲染到
//  内存位图再写成 24 位 BMP，用来确认布局、配色、字体是否与设计一致。
//
//  用法：
//      capture_ui.exe <输出目录>
//  会生成 launcher / mode1 / mode2 / mode3 / mode4 五张图片。
// =============================================================================
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "game_mode1.h"
#include "game_mode2.h"
#include "game_mode3.h"
#include "game_mode4.h"
#include "launcher.h"
#include "progress.h"
#include "textutil.h"
#include "win32ui.h"

namespace {

// 泵一段时间的消息，让控件完成布局与首次绘制
void pumpMessages(DWORD milliseconds) {
    const DWORD started = GetTickCount();
    MSG msg;
    while (GetTickCount() - started < milliseconds) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            HWND root = msg.hwnd ? GetAncestor(msg.hwnd, GA_ROOT) : nullptr;
            if (!root || !IsDialogMessageW(root, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        Sleep(10);
    }
}

bool captureWindowToBmp(HWND hwnd, const std::wstring& path) {
    RECT rc;
    if (!hwnd || !GetWindowRect(hwnd, &rc)) return false;
    const int width  = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return false;

    HDC screenDc = GetDC(nullptr);
    HDC memDc    = CreateCompatibleDC(screenDc);
    HBITMAP bitmap = CreateCompatibleBitmap(screenDc, width, height);
    HGDIOBJ oldBitmap = SelectObject(memDc, bitmap);

    RECT full = {0, 0, width, height};
    FillRect(memDc, &full, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    // PW_RENDERFULLCONTENT = 0x00000002
    PrintWindow(hwnd, memDc, 0x00000002);

    BITMAPINFOHEADER header;
    ZeroMemory(&header, sizeof(header));
    header.biSize        = sizeof(header);
    header.biWidth       = width;
    header.biHeight      = -height;          // 负高度 = 自上而下
    header.biPlanes      = 1;
    header.biBitCount    = 24;
    header.biCompression = BI_RGB;

    const int stride = ((width * 3 + 3) / 4) * 4;
    std::vector<unsigned char> pixels(static_cast<std::size_t>(stride) * height, 0);
    GetDIBits(memDc, bitmap, 0, static_cast<UINT>(height), pixels.data(),
              reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS);

    SelectObject(memDc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);

    BITMAPFILEHEADER fileHeader;
    ZeroMemory(&fileHeader, sizeof(fileHeader));
    fileHeader.bfType    = 0x4D42;
    fileHeader.bfOffBits = sizeof(fileHeader) + sizeof(header);
    fileHeader.bfSize    = fileHeader.bfOffBits + static_cast<DWORD>(pixels.size());

    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    WriteFile(file, &fileHeader, sizeof(fileHeader), &written, nullptr);
    WriteFile(file, &header, sizeof(header), &written, nullptr);
    WriteFile(file, pixels.data(), static_cast<DWORD>(pixels.size()), &written, nullptr);
    CloseHandle(file);
    return true;
}

void report(const std::wstring& name, bool ok) {
    std::printf("  %-14s %s\n", lag::narrow(name).c_str(), ok ? "OK" : "FAILED");
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    lag::ui::setSilentMode(true);        // 不要弹出任何消息框

    // 注意：Windows 下 char** argv 是按「当前 ANSI 代码页」解码的，
    // 中文路径会被破坏；因此这里用 wmain 直接拿 UTF-16 参数。
    std::wstring base = (argc > 1) ? argv[1] : L".";
    if (!base.empty() && base.back() != L'\\' && base.back() != L'/') base += L'\\';
    std::printf("界面自绘输出目录: %s\n", lag::narrow(base).c_str());

    // 可选第二个参数：强制 DPI 缩放系数（例如 1.25 模拟 125% 的显示器）。
    // 本机 dpiScale_ 通常正好是 1.0，"物理值当逻辑值用"的排版问题在 100% 下
    // 看不出来，用它可以复现 / 验证 125% / 150% 屏幕上的排版。
    double forcedDpi = 0.0;
    if (argc > 2) forcedDpi = wcstod(argv[2], nullptr);
    if (forcedDpi > 0.0) std::printf("强制 DPI 缩放: %.2f\n", forcedDpi);
    auto applyDpi = [forcedDpi](HWND hwnd, lag::ui::Window* window) {
        if (forcedDpi > 0.0 && window && hwnd) window->setTestDpiScale(forcedDpi);
    };

    lag::GameSettings settings;          // 默认：非全屏、显示边框

    // ---- 启动器（默认 900x640，截图时不最大化，便于看到完整内容）----
    {
        lag::GameLauncher launcher;
        launcher.start();
        pumpMessages(400);
        applyDpi(launcher.handle(), &launcher);
        pumpMessages(300);
        report(L"launcher.bmp",
               captureWindowToBmp(launcher.handle(), base + L"launcher.bmp"));
        launcher.destroyNow();
    }

    // ---- 化简模式（6 阶）----
    {
        lag::SimplifyGame game(6, settings, true);
        game.window()->show();
        pumpMessages(400);
        applyDpi(game.window()->handle(), game.window());
        game.onKeyPress(L'2', true);      // 选中第 2 行（绿色）
        game.onKeyPress(L'5', true);      // 再选第 5 行（第 2 行转黄）
        pumpMessages(200);
        report(L"mode1.bmp",
               captureWindowToBmp(game.window()->handle(), base + L"mode1.bmp"));
        game.window()->destroyNow();
    }

    // ---- 复原模式（5 阶）----
    {
        lag::RestoreGame game(5, settings, true);
        game.window()->show();
        pumpMessages(400);
        applyDpi(game.window()->handle(), game.window());
        game.onKeyPress(L'3', true);
        pumpMessages(200);
        report(L"mode2.bmp",
               captureWindowToBmp(game.window()->handle(), base + L"mode2.bmp"));
        game.window()->destroyNow();
    }

    // ---- 求逆模式（4 阶）：做几步，顺便检查分数与符号显示 ----
    {
        lag::InverseGame game(4, settings);
        game.window()->show();
        pumpMessages(400);
        applyDpi(game.window()->handle(), game.window());
        game.onKeyPress(L'2', true);
        game.onKeyPress(L'a', false);     // 左右同时 ÷2
        game.onKeyPress(L'3', true);
        game.onKeyPress(L'e', false);     // 第 3 行 += 第 2 行
        pumpMessages(200);
        report(L"mode3.bmp",
               captureWindowToBmp(game.window()->handle(), base + L"mode3.bmp"));
        game.window()->destroyNow();
    }

    // ---- 演示模式（4×6：列数大于行数，检查灰色额外列）----
    {
        lag::DemoGame game(4, 6, settings);
        game.window()->show();
        pumpMessages(400);
        applyDpi(game.window()->handle(), game.window());
        game.onKeyPress(L'2', true);
        pumpMessages(200);
        report(L"mode4.bmp",
               captureWindowToBmp(game.window()->handle(), base + L"mode4.bmp"));
        game.window()->destroyNow();
    }

    std::printf("完成\n");
    return 0;
}
