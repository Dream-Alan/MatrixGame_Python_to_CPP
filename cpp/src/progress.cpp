// =============================================================================
//  progress.cpp —— 存档读写实现
// -----------------------------------------------------------------------------
//  文件读写一律走 Win32 宽字符接口，不能用 std::ifstream / std::ofstream：
//  Windows 上 std::ofstream(const char*) 会按「当前 ANSI 代码页」解释文件名，
//  而程序所在目录很可能包含中文（例如 …\C++课程设计\），UTF-8 字节被当成 GBK
//  解码后路径就错了，结果读写全部失败。
// =============================================================================
#include "progress.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "json.h"
#include "textutil.h"

namespace lag {

std::wstring executableDirectory() {
    wchar_t buffer[MAX_PATH * 2] = {0};
    DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH * 2);
    std::wstring path(buffer, buffer + len);
    std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return L".";
    if (slash == 0) return path.substr(0, 1);
    return path.substr(0, slash);
}

namespace {

// 尝试以追加方式打开文件，用来判断目录是否可写（对应原程序的 open(path, 'a')）
bool probeWritable(const std::wstring& file) {
    HANDLE h = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}

std::wstring appDataDirectory() {
    wchar_t buffer[MAX_PATH * 2] = {0};
    DWORD len = GetEnvironmentVariableW(L"APPDATA", buffer, MAX_PATH * 2);
    if (len == 0) return std::wstring();
    std::wstring base(buffer, buffer + len);
    std::wstring dir = base + L"\\LinearAlgebraGame";
    CreateDirectoryW(dir.c_str(), nullptr);       // 已存在时返回 FALSE，忽略即可
    return dir;
}

int clampInt(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

}  // namespace

// -----------------------------------------------------------------------------
//  文件读写
// -----------------------------------------------------------------------------
bool readWholeFile(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart < 0) { CloseHandle(h); return false; }
    out.assign(static_cast<std::size_t>(size.QuadPart), '\0');

    std::size_t total = 0;
    while (total < out.size()) {
        DWORD want = static_cast<DWORD>(out.size() - total);
        if (want > (1u << 20)) want = 1u << 20;
        DWORD got = 0;
        if (!ReadFile(h, &out[total], want, &got, nullptr) || got == 0) break;
        total += got;
    }
    out.resize(total);
    CloseHandle(h);
    return true;
}

bool writeWholeFile(const std::wstring& path, const std::string& text) {
    // 必须先删掉旧文件：如果新内容比旧内容短，直接 CREATE_ALWAYS 是安全的，
    // 但 CreateFileW 的 CREATE_ALWAYS 已经会截断，这里保持二进制写即可。
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    bool ok = true;
    std::size_t total = 0;
    while (total < text.size()) {
        DWORD want = static_cast<DWORD>(text.size() - total);
        if (want > (1u << 20)) want = 1u << 20;
        DWORD wrote = 0;
        if (!WriteFile(h, text.data() + total, want, &wrote, nullptr) || wrote == 0) {
            ok = false;
            break;
        }
        total += wrote;
    }
    CloseHandle(h);
    return ok;
}

// -----------------------------------------------------------------------------
//  构造：确定存档路径
// -----------------------------------------------------------------------------
ProgressStore::ProgressStore() : path_(resolveSavePath()) {}

std::wstring ProgressStore::resolveSavePath() {
    const std::wstring dir = executableDirectory();
    const std::wstring primary = dir + L"\\game_progress.json";
    if (probeWritable(primary)) return primary;   // 与原程序一样，会顺手创建空文件

    const std::wstring appDir = appDataDirectory();
    if (!appDir.empty()) return appDir + L"\\game_progress.json";
    return primary;
}

// -----------------------------------------------------------------------------
//  读
//  原 v1.7 load_progress()：
//      data = json.load(f)
//      mode1 = data.get("mode1", 1); 再夹到 [MODE1_MIN, MODE1_MAX]
//      mode2 = data.get("mode2", 1); 再夹到 [MODE2_MIN, MODE2_MAX]
//      settings = data.get("settings", {"fullscreen": False, "show_border": True})
//  解析出错时整体退回默认值。
// -----------------------------------------------------------------------------
GameProgress ProgressStore::load() const {
    GameProgress progress;                            // 默认 {1, 1, 默认设置}

    std::string text;
    if (!readWholeFile(path_, text)) return progress;
    if (text.empty()) return progress;

    json::Value root;
    if (!json::parse(text, root, nullptr) || !root.isObject()) return progress;

    if (root.has("mode1") && root.get("mode1").isNumber()) {
        progress.mode1 = clampInt(static_cast<int>(root.get("mode1").asInt()),
                                  GameProgress::kMode1Min, GameProgress::kMode1Max);
    }
    if (root.has("mode2") && root.get("mode2").isNumber()) {
        progress.mode2 = clampInt(static_cast<int>(root.get("mode2").asInt()),
                                  GameProgress::kMode2Min, GameProgress::kMode2Max);
    }
    if (root.has("settings") && root.get("settings").isObject()) {
        const json::Value& s = root.get("settings");
        if (s.has("fullscreen"))  progress.settings.fullscreen = s.get("fullscreen").asBool(false);
        if (s.has("show_border")) progress.settings.showBorder = s.get("show_border").asBool(true);
    }
    return progress;
}

// -----------------------------------------------------------------------------
//  写
// -----------------------------------------------------------------------------
bool ProgressStore::save(const GameProgress& progress) const {
    return writeWholeFile(path_, toJson(progress));
}

// 与 Python json.dump(obj, f) 的默认输出一致：
//   {"mode1": 3, "mode2": 5, "settings": {"fullscreen": false, "show_border": true}}
std::string ProgressStore::toJson(const GameProgress& progress) {
    json::Value root = json::Value::object();
    root.set("mode1", json::Value(static_cast<long long>(progress.mode1)));
    root.set("mode2", json::Value(static_cast<long long>(progress.mode2)));

    json::Value settings = json::Value::object();
    settings.set("fullscreen", json::Value(progress.settings.fullscreen));
    settings.set("show_border", json::Value(progress.settings.showBorder));
    root.set("settings", settings);

    return root.dump();
}

bool ProgressStore::fromJson(const std::string& text, GameProgress& out) {
    json::Value root;
    if (!json::parse(text, root, nullptr) || !root.isObject()) return false;

    bool any = false;
    if (root.has("mode1") && root.get("mode1").isNumber()) {
        out.mode1 = clampInt(static_cast<int>(root.get("mode1").asInt()),
                             GameProgress::kMode1Min, GameProgress::kMode1Max);
        any = true;
    }
    if (root.has("mode2") && root.get("mode2").isNumber()) {
        out.mode2 = clampInt(static_cast<int>(root.get("mode2").asInt()),
                             GameProgress::kMode2Min, GameProgress::kMode2Max);
        any = true;
    }
    if (root.has("settings") && root.get("settings").isObject()) {
        const json::Value& s = root.get("settings");
        if (s.has("fullscreen"))  out.settings.fullscreen = s.get("fullscreen").asBool(false);
        if (s.has("show_border")) out.settings.showBorder = s.get("show_border").asBool(true);
        any = true;
    }
    return any;
}

}  // namespace lag
