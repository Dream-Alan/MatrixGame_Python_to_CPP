// =============================================================================
//  main.cpp —— 程序入口
// -----------------------------------------------------------------------------
//  对应原 main.py 末尾的
//      if __name__ == "__main__":
//          root = tk.Tk()
//          app = GameLauncher(root)
//          root.mainloop()
//
//  正式版本编译为 GUI 子系统（-mwindows -municode），入口是 wWinMain。
//  另外提供 -DLAG_CONSOLE_ENTRY 编译开关，把入口换成普通 main()，
//  这样同一个程序也能以控制台程序方式构建，便于自动化测试与调试。
// =============================================================================
// 目标系统至少是 Windows 7，这样才声明 SetProcessDPIAware 等 Vista+ 接口
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "launcher.h"
#include "textutil.h"
#include "win32ui.h"

namespace {

int runApplication() {
    // 让窗口按物理像素布局，避免在高 DPI 屏幕上被系统拉伸而模糊
    SetProcessDPIAware();

    lag::GameLauncher launcher;
    if (!launcher.start()) {
        MessageBoxW(nullptr, L"窗口创建失败。", L"错误", MB_OK | MB_ICONERROR);
        return 1;
    }

    // 冒烟测试开关：--smoke[=毫秒数] 只泵一段时间的消息就退出，
    // 用来在无人值守的环境里验证「窗口与全部控件能正常创建并绘制」。
    // 正常运行时不会进入这条分支。
    if (wcsstr(GetCommandLineW(), L"--smoke")) {
        DWORD duration = 2000;
        const wchar_t* at = wcsstr(GetCommandLineW(), L"--smoke=");
        if (at) {
            const int parsed = _wtoi(at + 8);
            if (parsed > 0) duration = static_cast<DWORD>(parsed);
        }
        const DWORD started = GetTickCount();
        MSG msg;
        while (GetTickCount() - started < duration) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                HWND root = msg.hwnd ? GetAncestor(msg.hwnd, GA_ROOT) : nullptr;
                if (!root || !IsDialogMessageW(root, &msg)) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
            Sleep(10);
        }
        return 0;
    }

    return lag::ui::runMessageLoop();
}

}  // namespace

#if defined(LAG_CONSOLE_ENTRY)

int main() { return runApplication(); }

#else

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) { return runApplication(); }

#endif
