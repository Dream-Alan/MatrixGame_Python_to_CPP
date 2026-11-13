// =============================================================================
//  game_mode2.h —— 复原模式（对应原 v1.7 restore_mode.py 的 RestoreGame）
// -----------------------------------------------------------------------------
//  玩法：左侧是随机生成的可逆「目标矩阵」，右侧初始为单位矩阵，
//        用初等行变换把右侧变成左侧的目标矩阵。
//  左右各有一个 ↺：左边重新随机目标矩阵，右边把当前矩阵恢复为单位阵。
// =============================================================================
#ifndef LAG_GAME_MODE2_H
#define LAG_GAME_MODE2_H

#include "gamebase.h"

namespace lag {

class RestoreGame : public GameBase {
public:
    RestoreGame(int n, const GameSettings& settings, bool practice = false);

protected:
    void refreshDisplayImpl() override;
    bool checkWin() override;

private:
    void newGame();           // 对应 new_game()
    void resetTarget();       // 对应 reset_target()
    void resetCurrent();      // 对应 reset_current()
    void layoutWidgets();
    // 客户区尺寸变化（最大化 / 全屏 / 用户缩放）后重建网格位置
    void relayout() override;

    Matrix target_;               // 原 self.target_matrix
    Matrix lastTarget_;           // 原 self.last_target_matrix（避免连续两次同一道题）
    bool   hasLastTarget_ = false;

    MatrixGrid targetGrid_;
    MatrixGrid currentGrid_;
    HWND targetResetButton_  = nullptr;
    HWND currentResetButton_ = nullptr;
    bool gridReady_ = false;
};

}  // namespace lag

#endif  // LAG_GAME_MODE2_H