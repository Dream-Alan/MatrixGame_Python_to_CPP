// =============================================================================
//  test_help.cpp —— 帮助文本无损导出工具
// -----------------------------------------------------------------------------
//  它不做任何断言，也不是"跑一遍就过"的测试：它的任务是把 help::text() 返回的
//  五份正文原样写成 UTF-8 文件（cpp/build/help_dump.txt），供 PowerShell 与
//  Python 参照文本 help_reference.py 做逐字节比对。
//
//  之所以要逐字节比：这些说明里混着全角 “” 与半角 "、项目符号 •、箭头 →、↺、
//  ⚙️(U+2699 U+FE0F)、×、≥ 等字符，肉眼在编辑器里几乎分辨不出区别，
//  而它们又必须和 Python 原文一模一样。
//
//  【重要】本程序不创建任何窗口（不调用 ui::Window），因此可以在无界面环境里
//  安全运行。链接时仍需带上 win32ui.cpp，因为 help_texts.cpp 的 show() 用到它。
//
//  用法：
//      g++ -std=c++17 -Iinclude -o build/test_help.exe tests/test_help.cpp
//          src/help_texts.cpp src/textutil.cpp src/win32ui.cpp -static -lgdi32 -luser32
//      build/test_help.exe [输出路径]
// =============================================================================
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "help_texts.h"

using lag::help::Mode;

namespace {

// 导出顺序必须与 help_reference.py 里的字典顺序一致，比较脚本按位置配对
struct Fixture {
    const char* key;        // 与 Python 字典的键对应，写进标记行便于定位
    Mode        mode;
};

const Fixture kFixtures[] = {
    {"main",     Mode::Main},
    {"simplify", Mode::Simplify},
    {"restore",  Mode::Restore},
    {"inverse",  Mode::Inverse},
    {"demo",     Mode::Demo},
};

const char kSeparator[] = "=====LAG-HELP-SEPARATOR=====";

// 宽字符（UTF-16）-> UTF-8，自己实现，不依赖 textutil 之外的任何东西。
// 注意 Windows 的 wchar_t 就是 UTF-16 码元，因此 4 字节字符（如 ⚙️ 里的
// U+FE0F 不会，但 U+1F600 这类）需要处理代理对。
std::string toUtf8(const wchar_t* text) {
    std::string out;
    for (const wchar_t* p = text; p && *p; ++p) {
        unsigned int cp = static_cast<unsigned int>(*p);
        if (cp >= 0xD800 && cp <= 0xDBFF && p[1] >= 0xDC00 && p[1] <= 0xDFFF) {
            cp = 0x10000u + ((cp - 0xD800u) << 10) + (static_cast<unsigned int>(p[1]) - 0xDC00u);
            ++p;
        }
        if (cp < 0x80u) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800u) {
            out += static_cast<char>(0xC0u | (cp >> 6));
            out += static_cast<char>(0x80u | (cp & 0x3Fu));
        } else if (cp < 0x10000u) {
            out += static_cast<char>(0xE0u | (cp >> 12));
            out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out += static_cast<char>(0x80u | (cp & 0x3Fu));
        } else {
            out += static_cast<char>(0xF0u | (cp >> 18));
            out += static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
            out += static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            out += static_cast<char>(0x80u | (cp & 0x3Fu));
        }
    }
    return out;
}

std::string narrow(const std::wstring& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        out += static_cast<char>(text[i] & 0xFF);
    }
    return out;
}

std::wstring widen(const char* text) {
    std::wstring out;
    for (const char* p = text; p && *p; ++p) out += static_cast<wchar_t>(*p);
    return out;
}

// 用 Win32 宽字符 API 写文件：ofstream 在中文路径下会失败，整个项目都改用
// CreateFileW（见文档里"存档文件用 Win32 宽字符 API 读写"那条）。
bool writeAll(const std::wstring& path, const std::string& bytes, std::string& error) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = "CreateFileW failed, GetLastError=" + std::to_string(GetLastError());
        return false;
    }
    std::size_t written = 0;
    while (written < bytes.size()) {
        const DWORD chunk = static_cast<DWORD>(
            bytes.size() - written > 1u << 20 ? 1u << 20 : bytes.size() - written);
        DWORD done = 0;
        if (!WriteFile(file, bytes.data() + written, chunk, &done, nullptr)) {
            error = "WriteFile failed, GetLastError=" + std::to_string(GetLastError());
            CloseHandle(file);
            return false;
        }
        written += done;
    }
    CloseHandle(file);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    // 控制台也切到 UTF-8，方便直接看中文输出；同时把结果写进文件
    SetConsoleOutputCP(CP_UTF8);

    std::wstring outPath = L"cpp\\build\\help_dump.txt";
    if (argc > 1) outPath = widen(argv[1]);

    std::string dump;
    for (std::size_t i = 0; i < sizeof(kFixtures) / sizeof(kFixtures[0]); ++i) {
        const wchar_t* body = lag::help::text(kFixtures[i].mode);
        if (!body || !*body) {
            std::printf("FAIL: help::text(%s) is empty\n", kFixtures[i].key);
            return 2;
        }
        dump += "=== ";
        dump += kFixtures[i].key;
        dump += " ===\n";
        dump += toUtf8(body);
        dump += "\n";
        dump += kSeparator;
        dump += "\n";
    }

    std::string error;
    if (!writeAll(outPath, dump, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 3;
    }

    std::printf("wrote %s (%u bytes, 5 texts)\n",
                narrow(outPath).c_str(),
                static_cast<unsigned int>(dump.size()));
    return 0;
}
