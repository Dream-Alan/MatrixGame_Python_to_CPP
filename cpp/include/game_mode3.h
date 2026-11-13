// =============================================================================
//  game_mode3.h —— 求逆模式（对应原 v1.7 inverse_mode.py 的 InverseGame）
// -----------------------------------------------------------------------------
//  玩法：左侧是可自定义的矩阵 A，右侧是单位阵 I。
//        对右侧施加的行变换会同步作用到左侧，当左侧被化为单位阵时，
//        右侧就变成了 A 的逆矩阵（这正是线性代数里求逆的标准方法）。
//
//  v1.4 -> v1.7 的变化：
//    * 左侧矩阵初始为**随机可逆矩阵**（不再是单位阵），并新增"随机矩阵"按钮
//    * 左侧矩阵支持**符号表达式**输入（如 2*a+1），靠 expr.h 的精确有理函数实现
//    * 操作步骤改为结构化记录，编号在显示时动态计算 —— 这样撤销/重做之后
//      步骤编号依然连续（v1.4 是直接把"第 N 步"写进字符串，撤销后会错位）
// =============================================================================
#ifndef LAG_GAME_MODE3_H
#define LAG_GAME_MODE3_H

#include <vector>

#include "gamebase.h"

namespace lag {

// 「自定义矩阵」编辑窗口（对应 customize_matrix 里的 Toplevel）
class MatrixEditor : public ui::Window {
public:
    using SaveHandler = std::function<void(const Matrix&)>;

    MatrixEditor(int n, const Matrix& initial, SaveHandler onSave);

private:
    void submit();

    int n_ = 0;
    SaveHandler onSave_;
    std::vector<std::vector<HWND>> entries_;
};

// 一条结构化操作记录（对应 v1.7 的 operations 列表里的 dict）
struct InverseStep {
    enum class Kind { Swap, Divide, Multiply, Negate, Add, Subtract };
    Kind kind = Kind::Swap;
    int  factor = 0;        // 乘除因子
    int  row    = 0;        // 1 起始行号
    int  other  = 0;        // 另一行（swap / add / subtract）
};

class InverseGame : public GameBase {
public:
    InverseGame(int n, const GameSettings& settings);
    ~InverseGame() override;

    // 对应 random_matrix(init)：生成随机可逆矩阵作为左侧，右侧重置为单位阵
    void randomMatrix(bool init = false);

    // 原 v1.7 的历史快照是 (left, right, deepcopy(operations)) 三元组，
    // 因此撤销/重做必须把"操作步骤列表"一起回退，否则撤销一步之后
    // 步骤列表里仍然留着后面那几步。这里额外维护一份与基类历史同步的栈。
    void saveState() override;
    void undo() override;
    void redo() override;

    // 供测试与文档引用：当前的步骤文本（对应 format_operations）
    std::wstring operationsText() const;

protected:
    void refreshDisplayImpl() override;
    bool checkWin() override;
    void logStep(const wchar_t* kind, int factor, int row, int other) override;

private:
    void customizeMatrix();
    void resetToCustom();          // 对应 reset_to_custom()
    void formatOperations(std::wstring& out) const;
    void layoutWidgets();
    // 客户区尺寸变化（最大化 / 全屏 / 用户缩放）后重建网格位置
    void relayout() override;
    void clearHistory();           // 清空矩阵历史与步骤历史（两栈必须同步）

    Matrix& left()  { return boards_[0]; }
    Matrix& right() { return boards_[1]; }

    Matrix defaultLeft_;                  // 原 self.default_left
    std::vector<InverseStep> operations_; // 原 self.operations

    // 与 history_ / redoStack_ 一一对应的操作步骤快照
    std::vector<std::vector<InverseStep>> operationsHistory_;
    std::vector<std::vector<InverseStep>> operationsRedo_;

    MatrixGrid leftGrid_;
    MatrixGrid rightGrid_;
    HWND customizeButton_ = nullptr;
    HWND randomButton_    = nullptr;
    HWND resetButton_     = nullptr;
    std::unique_ptr<MatrixEditor> editor_;
    bool gridReady_ = false;
};

// 对应 inverse_mode.start_custom_game(main_window, settings)：
// 先弹窗询问阶数（1~10）；用户取消则返回 nullptr（由调用方恢复主窗口）
std::unique_ptr<InverseGame> startCustomGame(const GameSettings& settings);

}  // namespace lag

#endif  // LAG_GAME_MODE3_H