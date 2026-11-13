// =============================================================================
//  game_mode1.h —— 化简模式（对应原 v1.7 simplify_mode.py 的 SimplifyGame）
// -----------------------------------------------------------------------------
//  玩法：用初等行变换把随机生成的可逆矩阵化为单位矩阵。
//  界面上只有一个矩阵，左上角 ↺ 重新出题，右上角 ? 看说明，右下角返回。
//
//  本模式既用于正式关卡（带进度），也用于启动器上的"练习"按钮
//  （practice=true 时通关只关窗口，不推进进度）。
// =============================================================================
#ifndef LAG_GAME_MODE1_H
#define LAG_GAME_MODE1_H

#include "gamebase.h"

namespace lag {

class SimplifyGame : public GameBase {
public:
    SimplifyGame(int n, const GameSettings& settings, bool practice = false);

    // 对应 reset_level()：重新生成同阶随机矩阵
    void resetLevel();

protected:
    void refreshDisplayImpl() override;
    bool checkWin() override;

private:
    void newGame();          // 对应 new_game()
    void layoutWidgets();
    // 客户区尺寸变化（最大化 / 全屏 / 用户缩放）后重建网格位置
    void relayout() override;

    MatrixGrid grid_;
    HWND resetButton_ = nullptr;
    bool gridReady_ = false;
};

}  // namespace lag

#endif  // LAG_GAME_MODE1_H