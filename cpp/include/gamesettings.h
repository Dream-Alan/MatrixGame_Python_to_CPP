// =============================================================================
//  gamesettings.h —— 全局设置（对应原 v1.7 进度文件里的 "settings" 字段）
// -----------------------------------------------------------------------------
//  原程序把设置和进度存在同一个 game_progress.json 里：
//      {"mode1": 3, "mode2": 5, "settings": {"fullscreen": false, "show_border": true}}
//  fullscreen —— 打开游戏窗口时是否全屏
//  showBorder —— 数字单元格是否显示边框
// =============================================================================
#ifndef LAG_GAMESETTINGS_H
#define LAG_GAMESETTINGS_H

namespace lag {

struct GameSettings {
    bool fullscreen = false;
    bool showBorder = true;

    static GameSettings makeDefault() { return GameSettings(); }
};

}  // namespace lag

#endif  // LAG_GAMESETTINGS_H
