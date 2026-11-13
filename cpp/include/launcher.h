// =============================================================================
//  launcher.h —— 模式选择启动器（对应原 v1.7 main.py 的 GameLauncher）
// -----------------------------------------------------------------------------
//  负责：
//    * 显示模式选择窗口（v1.7 改为最大化显示，内容整体居中）
//    * 读取 / 保存关卡进度与设置（game_progress.json）
//    * 根据进度算出当前关卡的矩阵阶数，创建对应的游戏窗口
//    * 通关后推进进度并自动进入下一关
//    * 化简 / 复原模式各自的"练习"按钮（不计进度）
//    * 右上角 ⚙️ 设置按钮（全屏、单元格边框）
//    * 游戏窗口关闭时重新显示自己并最大化
// =============================================================================
#ifndef LAG_LAUNCHER_H
#define LAG_LAUNCHER_H

#include <memory>

#include "gamebase.h"
#include "game_mode4.h"
#include "gamesettings.h"
#include "progress.h"
#include "win32ui.h"

namespace lag {

class GameLauncher : public ui::Window {
public:
    GameLauncher();

    bool start();          // 创建并显示启动器窗口

protected:
    bool onMessage(UINT message, WPARAM wp, LPARAM lp) override;
    // 客户区尺寸变化后整体重建界面（原程序靠 place(relx=0.5, rely=0.5) 自动居中，
    // 这里的坐标是一次性算好的绝对值，所以只能按新尺寸重算一遍）
    void onResize(int width, int height) override;

private:
    // ---- 界面 -------------------------------------------------------------
    void buildUi();
    void refreshMode1Label();
    void refreshMode2Label();

    // ---- 进度 -------------------------------------------------------------
    void updateMode1Progress(int newTotal);
    void updateMode2Progress(int newTotal);
    void resetMode1Progress();
    void resetMode2Progress();
    void resetAllProgress();

    // ---- 设置 -------------------------------------------------------------
    void openSettings();

    // ---- 四种模式 ---------------------------------------------------------
    void startMode1(int currentPass = -1);
    void startMode2(int currentPass = -1);
    void startMode3();
    void startMode4();
    // 练习模式：只问阶数，不计进度（对应 practice_mode1 / practice_mode2）
    void practiceMode1();
    void practiceMode2();

    // ---- 游戏窗口生命周期 -------------------------------------------------
    // winMessage: 通关后要投递给自己的自定义消息；0 表示"练习模式"（通关只关窗）
    void adoptGame(std::unique_ptr<GameBase> game, unsigned int winMessage);
    void closeGameWindow();
    void returnToLauncher();

    ProgressStore store_;
    GameProgress  progress_;

    std::unique_ptr<GameBase> game_;
    std::unique_ptr<DemoGame> demoGame_;   // 演示模式不是 GameBase 派生类，单独持有
    int pendingPass_ = 0;             // 当前进行中的关卡号（用于通关后 +1）

    HWND titleLabel_       = nullptr;
    HWND resetMode1Btn_    = nullptr;
    HWND mode1Btn_         = nullptr;
    HWND practiceMode1Btn_ = nullptr;
    HWND resetMode2Btn_    = nullptr;
    HWND mode2Btn_         = nullptr;
    HWND practiceMode2Btn_ = nullptr;
    HWND mode3Btn_         = nullptr;
    HWND mode4Btn_         = nullptr;
    HWND resetAllBtn_      = nullptr;
    HWND infoLabel_        = nullptr;

    bool uiBuilt_  = false;      // 界面是否已经创建过（maximize() 会先触发一次 onResize）
    int  layoutW_  = 0;          // 当前界面是按哪个客户区尺寸排的
    int  layoutH_  = 0;
};

}  // namespace lag

#endif  // LAG_LAUNCHER_H
