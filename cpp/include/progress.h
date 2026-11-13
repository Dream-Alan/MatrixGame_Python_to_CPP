// =============================================================================
//  progress.h —— 关卡进度与设置存档（对应原 v1.7 main.py 的 GameLauncher 存档部分）
// -----------------------------------------------------------------------------
//  v1.7 的存档比 v1.4 多了 settings 字段，并且两个模式的关卡区间都变成了 1~18：
//
//      {"mode1": 3, "mode2": 5,
//       "settings": {"fullscreen": false, "show_border": true}}
//
//  JSON 的排版与 Python 的 json.dump(self.progress, f) 完全一致
//  （分隔符 ", " 与 ": "，单行，ensure_ascii 默认 True），
//  因此 C++ 版与原 Python 版可以共用同一个存档文件。
//
//  查找顺序（与原程序一致）：
//      1) 程序（exe）所在目录下的 game_progress.json
//      2) 若该目录不可写 —— %APPDATA%\LinearAlgebraGame\game_progress.json
// =============================================================================
#ifndef LAG_PROGRESS_H
#define LAG_PROGRESS_H

#include <string>

#include "gamesettings.h"

namespace lag {

// 进度数据（原 main.py 里的 self.progress 字典）
struct GameProgress {
    static const int kMode1Min = 1;
    static const int kMode1Max = 18;     // 化简模式共 18 关（2阶→10阶）
    static const int kMode2Min = 1;
    static const int kMode2Max = 18;     // 复原模式共 18 关（2阶→10阶）

    int mode1 = 1;
    int mode2 = 1;
    GameSettings settings;

    static GameProgress makeDefault() { return GameProgress(); }
};

class ProgressStore {
public:
    ProgressStore();

    // 读取存档；文件不存在或解析失败时返回默认值（对应原程序的 except: pass）
    GameProgress load() const;

    // 写回存档；失败时返回 false（调用方弹窗提示"无法保存进度，请检查文件夹权限"）
    bool save(const GameProgress& progress) const;

    const std::wstring& path() const { return path_; }

    // 序列化成与原 Python json.dump 完全一致的文本
    static std::string toJson(const GameProgress& progress);

    // 解析上面的格式；解析失败时保持传入值不变并返回 false
    static bool fromJson(const std::string& text, GameProgress& out);

private:
    static std::wstring resolveSavePath();
    std::wstring path_;
};

// ---- 文件读写（Win32 宽字符接口，保证中文路径可用）--------------------------
bool readWholeFile(const std::wstring& path, std::string& out);
bool writeWholeFile(const std::wstring& path, const std::string& text);
// 取可执行文件所在目录
std::wstring executableDirectory();

}  // namespace lag

#endif  // LAG_PROGRESS_H
