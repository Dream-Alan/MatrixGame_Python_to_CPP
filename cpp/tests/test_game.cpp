// =============================================================================
//  test_game.cpp —— 游戏逻辑的无界面自动化测试（v1.7 版 API）
// -----------------------------------------------------------------------------
//  被测对象就是正式程序里的那些类（GameBase / 三个模式 / 存档），
//  只是把窗口隐藏起来、关闭所有消息框（ui::setSilentMode），
//  然后像玩家按键一样调用 onKeyPress，检查矩阵状态是否符合预期。
//
//  v1.4 -> v1.7 的接口变化（本文件相应重写的地方）：
//    * RowOpGame -> GameBase；构造参数是
//          GameBase(std::unique_ptr<ui::Window>, n, const GameSettings&, help::Mode)
//    * 子类只需实现 refreshDisplayImpl() / checkWin()，帮助文本改由 help_texts 统一管理
//    * 阶数上限由 15 降为 10（self.n = min(n, 10)），新增 Ctrl+0 选中第 10 行
//    * 矩阵元素 Fraction -> Expr（精确有理函数），数值测试通过 Expr 完成
//    * 求逆模式的操作步骤改为结构化记录（operations_ + 动态编号），
//      文案里不再出现 "(行 N)" 后缀
//    * 存档多了 settings 字段，JSON 往返改走手写的 json 模块
//
//  覆盖：
//    * 存档 JSON 的序列化 / 解析（与 Python json.dump 的输出格式一致）+ 真实文件往返
//    * 数学内核：isInvertible / matrixRank / isIdentity / matricesEqual /
//      六种行变换 / Fraction 规范化与解析失败
//    * 行变换与选中行的状态机（含 Ctrl+0 选中第 10 行）
//    * a / d 连击的"先撤销再升阶"规则（含连击中断的情形）
//    * z / x 撤销与重做、历史 100 条上限
//    * 通关检测与 winHook 回调
//    * 化简模式（重出题、1 阶可玩到通关）、复原模式、求逆模式（左右同步 + 步骤文案）
//    * 真实窗口创建与控件数量（验证布局代码不崩溃）
//    * n 的上限夹取、showBorder=false 的设置传播
// =============================================================================
#include <windows.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "expr.h"
#include "fraction.h"
#include "game_mode1.h"
#include "game_mode2.h"
#include "gamebase.h"
#include "matrix.h"
#include "progress.h"
#include "textutil.h"
#include "win32ui.h"

// 求逆模式的操作步骤是私有实现细节，头文件没有提供访问器（v1.4 的 operations()
// 访问器在 v1.7 里被删掉了）。测试只做**只读**检查（operations_ /
// formatOperations），因此在包含头文件之前把 private 放宽成 public。
// 这里不修改任何被包含的文件；#define 只在本翻译单元内生效。
#define private public
#include "game_mode3.h"
#include "launcher.h"
#undef private

using namespace lag;

namespace {

int g_pass = 0;
int g_fail = 0;
std::string g_log;

void check(bool condition, const std::string& what) {
    if (condition) {
        ++g_pass;
    } else {
        ++g_fail;
        g_log += "  FAIL: " + what + "\n";
        if (g_fail <= 60) std::printf("  FAIL: %s\n", what.c_str());
    }
}

// 模拟玩家用鼠标点击某一行（等价于 Ctrl+数字，因为 selectRow 的 fromMouse
// 参数在本程序里只影响是否复位连击，而两者都会复位）
template <typename Game>
void clickRow(Game& game, int row) {
    game.onKeyPress(static_cast<wchar_t>(L'1' + row), true);
}

// 用一串整数构造矩阵
Matrix intMatrix(const std::vector<std::vector<long long>>& values) {
    return Matrix::fromInts(values);
}

std::string matStr(const Matrix& m) { return m.toString(); }

// =============================================================================
//  测试用的 GameBase 子类：可以任意指定初始矩阵，便于精确断言
// =============================================================================
class TestGame : public GameBase {
public:
    TestGame(int n, const Matrix& initial)
        : GameBase(makeHiddenWindow(), n, GameSettings(), help::Mode::Main) {
        boards_.resize(1);
        boards_[0] = initial;
        refreshDisplayImpl();
    }

    void setMatrix(const Matrix& m) { boards_[0] = m; refreshDisplayImpl(); }
    const Matrix& matrix() const { return boards_[0]; }
    // 求逆模式的测试要用固定初值：boards_ 是 protected，只能在派生类里改
    void setBoard(std::size_t index, const Matrix& m) { boards_[index] = m; }
    void clearSelectionAndHistory() {
        currentRow_ = kNoRow;
        lastRow_    = kNoRow;
        history_.clear();
        redoStack_.clear();
    }
    int  winCount = 0;
    bool lastCheckWasWin = false;

protected:
    void refreshDisplayImpl() override {}
    bool checkWin() override {
        lastCheckWasWin = isIdentity(boards_[0]);
        if (lastCheckWasWin) ++winCount;
        return lastCheckWasWin;
    }

private:
    static std::unique_ptr<ui::Window> makeHiddenWindow() {
        std::unique_ptr<ui::Window> w(new ui::Window());
        w->create(L"测试窗口", 300, 200, false);   // 只创建，不 show()
        return w;
    }
};

// 求逆模式里"左矩阵"是 boards_[0]，直接给它一个确定的初值。（boards_ 是
// protected，只能在派生类里改，因此这里用一个"只加访问器、不覆写任何虚函数"
// 的空壳子类。）
class InverseGameAccess : public InverseGame {
public:
    InverseGameAccess(int n, const GameSettings& settings) : InverseGame(n, settings) {}

    void setFixedStart(const Matrix& left) {
        boards_[0] = left;
        boards_[1] = Matrix::identity(n_);
        currentRow_ = kNoRow;
        lastRow_    = kNoRow;
        history_.clear();
        redoStack_.clear();
        operations_.clear();
    }
};

std::unique_ptr<InverseGame> makeInverseGame(int n, const Matrix& left) {
    std::unique_ptr<InverseGameAccess> game(new InverseGameAccess(n, GameSettings()));
    game->setFixedStart(left);
    return std::unique_ptr<InverseGame>(game.release());
}

std::string stepsOf(InverseGame& game) {
    std::wstring text;
    game.formatOperations(text);
    return narrow(text);
}

// =============================================================================
//  1. 存档 JSON 与设置
// =============================================================================
void testProgressJson() {
    // 必须与 Python json.dump(progress, f) 的单行排版逐字节一致
    GameProgress p;
    p.mode1 = 3;
    p.mode2 = 5;
    const std::string json = ProgressStore::toJson(p);
    check(json == "{\"mode1\": 3, \"mode2\": 5, "
                   "\"settings\": {\"fullscreen\": false, \"show_border\": true}}",
          "toJson 与 Python json.dump 排版一致: " + json);

    GameProgress q;
    check(ProgressStore::fromJson(json, q), "fromJson 应当成功");
    check(q.mode1 == 3 && q.mode2 == 5, "fromJson 数值");
    check(q.settings.fullscreen == false && q.settings.showBorder == true,
          "fromJson 读回 settings");

    // 布尔值如实写回
    p.mode1 = 18;
    p.mode2 = 1;
    p.settings.fullscreen = true;
    p.settings.showBorder = false;
    const std::string json2 = ProgressStore::toJson(p);
    check(json2 == "{\"mode1\": 18, \"mode2\": 1, "
                   "\"settings\": {\"fullscreen\": true, \"show_border\": false}}",
          "toJson 布尔值: " + json2);

    GameProgress r;
    check(ProgressStore::fromJson(json2, r), "fromJson 布尔值应当成功");
    check(r.settings.fullscreen == true && r.settings.showBorder == false,
          "fromJson 读回布尔设置");

    // 只给出 settings 也能解析
    GameProgress onlySettings;
    check(ProgressStore::fromJson("{\"settings\": {\"show_border\": false}}", onlySettings),
          "只含 settings 的对象可解析");
    check(onlySettings.settings.showBorder == false, "只含 settings 时的取值");

    // 缺失的键保持默认值（默认进度是 {1, 1}，区间 1..18）
    GameProgress partial;
    check(ProgressStore::fromJson("{\"mode1\": 9}", partial), "缺失 mode2 仍算解析成功");
    check(partial.mode1 == 9 && partial.mode2 == 1, "缺失键保持默认");
    GameProgress def;
    check(def.mode1 == 1 && def.mode2 == 1, "默认进度 {1, 1}");
    check(GameProgress::kMode1Max == 18 && GameProgress::kMode2Max == 18, "关卡上限为 18");

    // 越界值夹到 1..18
    GameProgress hi;
    check(ProgressStore::fromJson("{\"mode1\": 99, \"mode2\": 42}", hi), "越界值可解析");
    check(hi.mode1 == 18 && hi.mode2 == 18, "越界值夹到 18");
    GameProgress lo;
    check(ProgressStore::fromJson("{\"mode1\": 0, \"mode2\": -7}", lo), "下界越界可解析");
    check(lo.mode1 == 1 && lo.mode2 == 1, "越界值夹到 1");
    GameProgress edge;
    ProgressStore::fromJson("{\"mode1\": 1, \"mode2\": 18}", edge);
    check(edge.mode1 == 1 && edge.mode2 == 18, "边界值原样保留");

    // 垃圾输入不改变传入值，并返回 false
    GameProgress junk;
    junk.mode1 = 7;
    junk.mode2 = 8;
    check(!ProgressStore::fromJson("这不是 JSON", junk), "垃圾输入应解析失败");
    check(!ProgressStore::fromJson("[1, 2, 3]", junk), "非对象应解析失败");
    check(!ProgressStore::fromJson("{\"mode1\": \"abc\"}", junk), "类型不符应解析失败");
    check(junk.mode1 == 7 && junk.mode2 == 8, "解析失败不修改传入值");

    // 真实文件往返：写出去再读回来
    ProgressStore store;
    GameProgress saved;
    saved.mode1 = 12;
    saved.mode2 = 17;
    saved.settings.fullscreen = false;
    saved.settings.showBorder = false;
    if (store.save(saved)) {
        const GameProgress loaded = store.load();
        check(loaded.mode1 == 12 && loaded.mode2 == 17, "存档文件读写往返");
        check(loaded.settings.showBorder == false, "存档文件往返 settings");
        std::string raw;
        if (readWholeFile(store.path(), raw)) {
            check(raw == ProgressStore::toJson(saved), "写出的文件内容与 toJson 一致");
        } else {
            check(false, "无法读回刚写出的存档文件");
        }
    } else {
        check(false, "存档文件写入失败");
    }

    // 目录里没有存档时 load() 必须退回默认值
    const std::wstring missing = executableDirectory() + L"\\__no_such_progress_file__.json";
    std::string ignored;
    check(!readWholeFile(missing, ignored), "不存在的存档文件读取失败（load 会退回默认值）");

    std::printf("  存档路径: %s\n", narrow(store.path()).c_str());
}

// =============================================================================
//  2. 数学内核：可逆性 / 秩 / 单位阵 / 六种行变换 / Fraction
// =============================================================================
void testMathEdges() {
    // ---- 可逆性（方阵用秩判断，非方阵一律不可逆）-------------------------
    check(isInvertible(intMatrix({{1, 2}, {3, 4}})), "2x2 可逆");
    check(!isInvertible(intMatrix({{1, 2}, {2, 4}})), "2x2 奇异");
    check(!isInvertible(intMatrix({{0, 0}, {0, 0}})), "零矩阵不可逆");
    check(isInvertible(intMatrix({{1}})), "1x1 单位阵可逆");
    check(!isInvertible(intMatrix({{0}})), "1x1 零矩阵不可逆");
    check(!isInvertible(intMatrix({{1, 2, 3}, {4, 5, 6}})), "2x3 非方阵不可逆");
    check(!isInvertible(Matrix(2, 3)), "非方阵全零矩阵不可逆");

    // ---- 秩 ---------------------------------------------------------------
    check(matrixRank(intMatrix({{1, 2}, {3, 4}})) == 2, "2x2 满秩");
    check(matrixRank(intMatrix({{1, 2}, {2, 4}})) == 1, "2x2 线性相关秩 1");
    check(matrixRank(intMatrix({{0, 0}, {0, 0}})) == 0, "零矩阵秩 0");
    check(matrixRank(intMatrix({{1, 2, 3}, {4, 5, 6}})) == 2, "2x3 矩阵秩 2");
    check(matrixRank(intMatrix({{1, 2}, {2, 4}, {3, 6}})) == 1, "3x2 矩阵秩 1");
    check(matrixRank(intMatrix({{1, 0, 0}, {0, 1, 0}, {0, 0, 1}})) == 3, "3 阶单位阵秩 3");
    check(matrixRank(Matrix(4, 4)) == 0, "4 阶零矩阵秩 0");
    check(matrixRank(Matrix()) == 0, "空矩阵秩 0");

    // 符号矩阵：秩由符号项决定，而不是被误当成零
    Expr a, one, two;
    check(Expr::tryParse("a", a) && a.isNumber() == false, "解析符号 a");
    check(Expr::tryParse("1", one) && Expr::tryParse("2", two), "解析常数");
    check(matrixRank(Matrix(std::vector<Matrix::Row>{{a, one}, {one, a}})) == 2,
          "符号矩阵 [[a,1],[1,a]] 满秩");
    check(matrixRank(Matrix(std::vector<Matrix::Row>{{a, one}, {a, one}})) == 1,
          "符号矩阵 [[a,1],[a,1]] 秩 1");
    check(isInvertible(Matrix(std::vector<Matrix::Row>{{a, one}, {one, a}})),
          "符号矩阵 [[a,1],[1,a]] 可逆");

    // ---- 单位阵与相等 -----------------------------------------------------
    check(isIdentity(Matrix::identity(2)), "2 阶单位阵");
    check(!isIdentity(intMatrix({{1, 0}, {0, 2}})), "非单位阵");
    check(matricesEqual(Matrix::identity(3), Matrix::identity(3)), "矩阵相等");
    check(!matricesEqual(Matrix::identity(3), intMatrix({{1, 0, 0}, {0, 1, 0}, {0, 0, 0}})),
          "矩阵不等");
    check(!matricesEqual(Matrix(2, 3), Matrix(3, 2)), "尺寸不同的矩阵不相等");

    // ---- 六种初等行变换（精确值）-----------------------------------------
    {
        Matrix m = intMatrix({{1, 2}, {3, 4}});
        rowAdd(m, 1, 0, Expr(2));                    // R2 += 2*R1
        check(matStr(m) == "1 2\n5 8", "rowAdd: " + matStr(m));
        rowSub(m, 1, 0, Expr(2));                    // 还原
        check(matStr(m) == "1 2\n3 4", "rowSub 还原: " + matStr(m));
        rowAdd(m, 0, 1);                             // 因子默认 1
        check(matStr(m) == "4 6\n3 4", "rowAdd 默认因子 1: " + matStr(m));
        rowSub(m, 1, 0, Expr(Fraction(1, 2)));       // 分数因子
        check(matStr(m) == "4 6\n1 1", "rowSub 分数因子: " + matStr(m));
    }
    {
        Matrix m = intMatrix({{2, 4}, {1, 3}});
        rowScale(m, 0, Expr(Fraction(1, 2)));
        check(matStr(m) == "1 2\n1 3", "rowScale 1/2: " + matStr(m));
        rowDivide(m, 0, Expr(3));
        check(matStr(m) == "1/3 2/3\n1 3", "rowDivide 3: " + matStr(m));
        rowScale(m, 0, Expr(3));                     // 还原
        check(matStr(m) == "1 2\n1 3", "rowScale 还原: " + matStr(m));
    }
    {
        Matrix m = intMatrix({{1, -2}, {3, 4}});
        rowNegate(m, 0);
        check(matStr(m) == "-1 2\n3 4", "rowNegate: " + matStr(m));
        rowNegate(m, 0);
        check(matStr(m) == "1 -2\n3 4", "rowNegate 还原: " + matStr(m));
        swapRows(m, 0, 1);
        check(matStr(m) == "3 4\n1 -2", "swapRows: " + matStr(m));
        swapRows(m, 1, 1);                           // 同一行交换是恒等
        check(matStr(m) == "3 4\n1 -2", "swapRows 同行不变: " + matStr(m));
    }

    // ---- generateInvertibleMatrix 必须始终可逆 ----------------------------
    seedRandom(20240607);
    bool allInvertible = true;
    for (int n = 1; n <= 6; ++n) {
        for (int k = 0; k < 20; ++k) {
            const Matrix g = generateInvertibleMatrix(n);
            if (g.size() != n || g.cols() != n || !isInvertible(g)) allInvertible = false;
        }
    }
    check(allInvertible, "generateInvertibleMatrix 始终返回可逆矩阵");

    // generateRandomMatrix 允许 m×n 且不要求可逆
    const Matrix rnd = generateRandomMatrix(2, 3);
    check(rnd.rows() == 2 && rnd.cols() == 3, "generateRandomMatrix 支持 m×n");

    // ---- Expr 的数值部分（符号部分由 test_expr.cpp 深入覆盖）-------------
    check(Expr(2).isNumber() && Expr(2).isInteger(), "整数 Expr 是数值");
    check(Expr(Fraction(1, 2)).asFraction().toString() == "1/2", "Expr 分数取值");
    check(Expr(0).isZero() && !Expr(1).isZero(), "Expr 零判定");
    check(Expr(2) + Expr(3) == 5, "Expr 加法");
    // 注意：不能用 Expr(Fraction(1,1)) == Expr(0) 这种写法来表达"应当是非零"，
    // 这里直接用 isZero() 更清楚
    check(!Expr(Fraction(1, 1)).isZero(), "Expr 1/1 不是零");
    check(Expr(0).isZero(), "Expr 0 是零");

    // ---- Fraction 规范化与解析失败 ----------------------------------------
    check(Fraction(2, 4).toString() == "1/2", "Fraction 约分");
    check(Fraction(-2, -4).toString() == "1/2", "Fraction 负号规范化");
    check(Fraction(2, -4).toString() == "-1/2", "Fraction 分母负号");
    check(Fraction(0, 5).toString() == "0", "Fraction 零");
    check(Fraction(4, 2).toString() == "2", "Fraction 整数");
    Fraction parsed;
    check(Fraction::tryParse(" -6/8 ", parsed) && parsed.toString() == "-3/4", "解析 '-6/8'");
    check(!Fraction::tryParse("3/0", parsed), "分母为 0 应解析失败");
    check(!Fraction::tryParse("abc", parsed), "非数字应解析失败");
    check(!Fraction::tryParse("1/2/3", parsed), "多斜杠应解析失败");

    // Expr::tryParse 的失败路径（错误说明由调用方展示）
    Expr bad;
    check(!Expr::tryParse("2**a", bad), "非法表达式应解析失败");
}

// =============================================================================
//  3. 选中行 / 行操作的状态机
// =============================================================================
void testSelectionAndRowOps() {
    const Matrix start = intMatrix({{1, 2, 3}, {4, 5, 6}, {7, 8, 10}});
    TestGame game(3, start);

    check(game.currentRow() == kNoRow, "初始没有选中行");
    check(game.lastRow() == kNoRow, "初始没有上一次行");
    game.onKeyPress(L'a', false);                    // 未选中行 -> 什么都不做
    check(matStr(game.matrix()) == matStr(start), "未选中行时 a 无效");
    check(game.historySize() == 0, "未选中行时不产生历史");

    // Ctrl+3 选中第 3 行（索引 2）
    game.onKeyPress(L'3', true);
    check(game.currentRow() == 2, "Ctrl+3 选中索引 2");
    check(game.lastRow() == kNoRow, "首次选中不产生 lastRow");

    // Ctrl+1 选中第 1 行，原当前行变黄
    game.onKeyPress(L'1', true);
    check(game.currentRow() == 0 && game.lastRow() == 2, "切换选中行后 lastRow 更新");

    // 点击同一行不做变化
    game.onKeyPress(L'1', true);
    check(game.currentRow() == 0 && game.lastRow() == 2, "重复选中同一行不变");

    // 超出行数的 Ctrl+9 不生效
    game.onKeyPress(L'9', true);
    check(game.currentRow() == 0, "越界的 Ctrl+数字无效");
    game.onKeyPress(L'4', true);
    check(game.currentRow() == 0, "阶数为 3 时 Ctrl+4 无效");
    check(game.historySize() == 0, "选中行不产生历史记录");

    // 未选中行时其它按键的提前返回：f / d / w / s / z / x 都不应产生历史
    TestGame noSel(3, start);
    noSel.onKeyPress(L'f', false);
    noSel.onKeyPress(L'd', false);
    noSel.onKeyPress(L'w', false);
    noSel.onKeyPress(L's', false);
    noSel.onKeyPress(L'z', false);
    noSel.onKeyPress(L'x', false);
    check(matStr(noSel.matrix()) == matStr(start), "未选中行时 f/d/w/s/z/x 无副作用");
    check(noSel.historySize() == 0 && noSel.redoSize() == 0, "未选中行时不产生历史");

    // ---- 六种按键的精确结果（当前 0，上一次 2）----------------------------
    // q：R1 - R3
    game.onKeyPress(L'q', false);
    check(matStr(game.matrix()) == "-6 -6 -7\n4 5 6\n7 8 10", "q 行相减: " + matStr(game.matrix()));
    // e：R1 + R3（还原）
    game.onKeyPress(L'e', false);
    check(matStr(game.matrix()) == "1 2 3\n4 5 6\n7 8 10", "e 行相加还原: " + matStr(game.matrix()));

    // f：取负（当前行 1 -> 加 -1 倍）
    clickRow(game, 1);
    check(game.currentRow() == 1 && game.lastRow() == 0, "点击第 2 行后 lastRow 为 0");
    game.onKeyPress(L'f', false);
    check(matStr(game.matrix()) == "1 2 3\n-4 -5 -6\n7 8 10", "f 取负: " + matStr(game.matrix()));

    // w：与上一行交换，当前行上移
    game.onKeyPress(L'w', false);
    check(game.currentRow() == 0, "w 后当前行上移");
    check(matStr(game.matrix()) == "-4 -5 -6\n1 2 3\n7 8 10", "w 交换行: " + matStr(game.matrix()));

    // s：与下一行交换，当前行下移
    game.onKeyPress(L's', false);
    check(game.currentRow() == 1, "s 后当前行下移");
    check(matStr(game.matrix()) == "1 2 3\n-4 -5 -6\n7 8 10", "s 交换行: " + matStr(game.matrix()));

    // 到顶后再 w 无效（提前 return，不产生历史）
    clickRow(game, 0);
    const std::string before = matStr(game.matrix());
    const std::size_t histBefore = game.historySize();
    game.onKeyPress(L'w', false);
    check(matStr(game.matrix()) == before && game.currentRow() == 0, "顶行 w 无效");
    check(game.historySize() == histBefore, "顶行 w 不产生历史");

    // 到底后再 s 无效
    clickRow(game, 2);
    game.onKeyPress(L's', false);
    check(game.currentRow() == 2 && matStr(game.matrix()) == before, "底行 s 无效");

    // 只有当前行没有上一次行时 q / e / r 都无效
    TestGame lone(3, start);
    clickRow(lone, 1);
    lone.onKeyPress(L'q', false);
    lone.onKeyPress(L'e', false);
    lone.onKeyPress(L'r', false);
    check(matStr(lone.matrix()) == matStr(start), "没有 lastRow 时 q/e/r 无效");
    check(lone.historySize() == 0, "没有 lastRow 时不产生历史");

    // r：当前行与上一次行交换，两个标记也互换
    TestGame g2(3, start);
    g2.onKeyPress(L'1', true);    // 当前 0
    g2.onKeyPress(L'3', true);    // 当前 2，last 0
    g2.onKeyPress(L'r', false);
    check(g2.currentRow() == 0 && g2.lastRow() == 2, "r 交换两个标记");
    check(matStr(g2.matrix()) == "7 8 10\n4 5 6\n1 2 3", "r 交换两行: " + matStr(g2.matrix()));
}

// v1.7 新增：阶数为 10 时 Ctrl+0 选中第 10 行
void testCtrlZeroSelectsTenthRow() {
    TestGame game(10, Matrix::identity(10));
    check(game.order() == 10, "10 阶游戏");
    check(game.currentRow() == kNoRow, "初始没有选中行");
    game.onKeyPress(L'0', true);
    check(game.currentRow() == 9, "Ctrl+0 选中第 10 行（索引 9）");
    check(game.lastRow() == kNoRow, "首次选中不产生 lastRow");

    game.onKeyPress(L'1', true);
    check(game.currentRow() == 0 && game.lastRow() == 9, "Ctrl+1 后 lastRow 为第 10 行");
    game.onKeyPress(L'0', true);
    check(game.currentRow() == 9 && game.lastRow() == 0, "再次 Ctrl+0 切回第 10 行");

    // 阶数不足 10 时 Ctrl+0 无效
    TestGame small(3, intMatrix({{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}));
    small.onKeyPress(L'0', true);
    check(small.currentRow() == kNoRow, "3 阶时 Ctrl+0 无效");

    // 阶数为 10 时 Ctrl+9 仍然选第 9 行
    TestGame nine(10, Matrix::identity(10));
    nine.onKeyPress(L'9', true);
    check(nine.currentRow() == 8, "Ctrl+9 选中第 9 行");
}

// =============================================================================
//  4. a / d 连击的"先撤销再升阶"
// =============================================================================
void testEscalatingFactor() {
    const Matrix start = intMatrix({{6, 12}, {1, 1}});
    TestGame game(2, start);
    clickRow(game, 0);

    // 第一次 a：R1 /= 2
    game.onKeyPress(L'a', false);
    check(matStr(game.matrix()) == "3 6\n1 1", "a 第一次除以 2: " + matStr(game.matrix()));

    // 第二次 a：先乘回 2，再除以 3
    game.onKeyPress(L'a', false);
    check(matStr(game.matrix()) == "2 4\n1 1", "a 连击：撤销后除以 3: " + matStr(game.matrix()));

    // 第三次 a：先乘回 3，再除以 4
    game.onKeyPress(L'a', false);
    check(matStr(game.matrix()) == "3/2 3\n1 1", "a 连击：撤销后除以 4: " + matStr(game.matrix()));

    // 换 d：不是同一键，因此从 2 开始乘
    game.onKeyPress(L'd', false);
    check(matStr(game.matrix()) == "3 6\n1 1", "d 打断 a 连击后乘以 2: " + matStr(game.matrix()));

    // 再按 d：先除回 2，再乘以 3
    game.onKeyPress(L'd', false);
    check(matStr(game.matrix()) == "9/2 9\n1 1", "d 连击：撤销后乘以 3: " + matStr(game.matrix()));

    // 换一行后连击重置
    TestGame g2(2, intMatrix({{8, 4}, {2, 6}}));
    clickRow(g2, 0);
    g2.onKeyPress(L'a', false);              // /2 -> 4 2
    clickRow(g2, 1);                         // 换行（复位连击记录）
    clickRow(g2, 0);                         // 再切回来
    g2.onKeyPress(L'a', false);              // 应当是 /2 而不是 /3
    // 第一行 8 4 -> /2 = 4 2；换行不改变矩阵；再次 /2 = 2 1
    check(matStr(g2.matrix()) == "2 1\n2 6", "换行后 a 连击重置: " + matStr(g2.matrix()));

    // 用未映射的键打断连击
    TestGame g3(2, intMatrix({{12, 6}, {1, 1}}));
    clickRow(g3, 0);
    g3.onKeyPress(L'a', false);              // /2 -> 6 3
    g3.onKeyPress(L'p', false);              // 未映射键 -> resetAdRecord
    g3.onKeyPress(L'a', false);              // 应当 /2 -> 3 3/2
    check(matStr(g3.matrix()) == "3 3/2\n1 1", "未映射键打断 a 连击: " + matStr(g3.matrix()));

    // 换行后 d 连击同样重置
    TestGame g5(2, intMatrix({{3, 3}, {2, 4}}));
    clickRow(g5, 0);
    g5.onKeyPress(L'd', false);              // *2 -> 6 6
    clickRow(g5, 1);
    clickRow(g5, 0);
    g5.onKeyPress(L'd', false);              // 应当是 *2 而不是 *3
    check(matStr(g5.matrix()) == "12 12\n2 4", "换行后 d 连击重置: " + matStr(g5.matrix()));

    // 注意：w 在顶行会「提前 return」，因此不会复位连击记录 —— 这是原程序的
    // 既有行为（move_up 的第一行就是 return），C++ 版原样保留。
    TestGame g4(2, intMatrix({{12, 6}, {1, 1}}));
    clickRow(g4, 0);
    g4.onKeyPress(L'a', false);              // /2 -> 6 3
    g4.onKeyPress(L'w', false);              // 顶行，提前 return，不复位连击
    g4.onKeyPress(L'a', false);              // 先乘回 2 再除以 3 -> 4 2
    check(matStr(g4.matrix()) == "4 2\n1 1", "顶行 w 不复位连击: " + matStr(g4.matrix()));
}

// =============================================================================
//  5. 撤销 / 重做
// =============================================================================
void testUndoRedo() {
    TestGame game(2, intMatrix({{1, 2}, {3, 4}}));
    clickRow(game, 0);

    game.onKeyPress(L'a', false);                         // R1 /2  -> 1/2 1
    check(matStr(game.matrix()) == "1/2 1\n3 4", "a 之后矩阵: " + matStr(game.matrix()));
    check(game.historySize() == 1, "a 之后历史 +1");
    check(game.redoSize() == 0, "新操作清空重做栈");

    game.onKeyPress(L'a', false);                         // 连击：乘回 2 再 /3 -> 1/3 2/3
    check(matStr(game.matrix()) == "1/3 2/3\n3 4", "a 连击后矩阵: " + matStr(game.matrix()));
    check(game.historySize() == 2, "第二次操作历史 +1");

    game.onKeyPress(L'z', false);                         // 撤销
    check(matStr(game.matrix()) == "1/2 1\n3 4", "撤销回到上一步: " + matStr(game.matrix()));
    check(game.redoSize() == 1, "撤销后重做栈 +1");
    check(game.historySize() == 1, "撤销后历史 -1");

    game.onKeyPress(L'x', false);                         // 重做
    check(matStr(game.matrix()) == "1/3 2/3\n3 4", "重做恢复: " + matStr(game.matrix()));
    check(game.redoSize() == 0, "重做后重做栈清空");
    check(game.historySize() == 2, "重做后历史恢复");

    // 撤销之后再做新操作，重做栈被清空
    game.onKeyPress(L'z', false);                         // -> 1/2 1
    check(game.redoSize() == 1, "撤销后重做栈可用");
    clickRow(game, 1);
    game.onKeyPress(L'f', false);                         // 新操作
    check(game.redoSize() == 0, "新操作清空重做栈");
    game.onKeyPress(L'x', false);                         // 重做无内容
    check(matStr(game.matrix()) == "1/2 1\n-3 -4", "重做栈为空时 x 无副作用: " +
          matStr(game.matrix()));

    // 多次撤销到底后继续 z 不崩溃
    while (game.historySize() > 0) game.onKeyPress(L'z', false);
    const std::string atBottom = matStr(game.matrix());
    game.onKeyPress(L'z', false);
    check(matStr(game.matrix()) == atBottom, "历史为空时 z 无副作用");
    check(atBottom == "1 2\n3 4", "反复撤销可回到初始矩阵: " + atBottom);

    // 空栈时 z / x 都不应崩溃或改变状态
    TestGame fresh(2, intMatrix({{1, 2}, {3, 4}}));
    fresh.onKeyPress(L'z', false);
    fresh.onKeyPress(L'x', false);
    check(matStr(fresh.matrix()) == "1 2\n3 4", "空历史时 z/x 无副作用");
    check(fresh.historySize() == 0 && fresh.redoSize() == 0, "空历史时栈仍为空");

    // r / q / e 也会进入历史
    TestGame pair(3, intMatrix({{1, 2, 3}, {4, 5, 6}, {7, 8, 10}}));
    clickRow(pair, 0);
    clickRow(pair, 2);
    pair.onKeyPress(L'r', false);
    check(pair.historySize() == 1, "r 产生历史");
    pair.onKeyPress(L'z', false);
    check(matStr(pair.matrix()) == "1 2 3\n4 5 6\n7 8 10", "r 撤销恢复原矩阵");

    // 历史超过 100 条时丢弃最旧的（原程序 history.pop(0)）
    TestGame many(2, intMatrix({{3, 5}, {7, 11}}));
    clickRow(many, 0);
    for (int i = 0; i < 130; ++i) many.onKeyPress(L'f', false);   // 反复取负
    check(many.historySize() == 100, "历史长度上限 100，实际 " +
          std::to_string(many.historySize()));
    // 丢弃最旧记录之后矩阵仍然完好（取负 130 次 = 偶次，回到原值）
    check(matStr(many.matrix()) == "3 5\n7 11", "130 次取负后矩阵回到原值: " +
          matStr(many.matrix()));
    for (int i = 0; i < 100; ++i) many.onKeyPress(L'z', false);
    check(many.historySize() == 0, "连续撤销 100 次后历史清空");
}

// =============================================================================
//  6. 通关检测与 winHook
// =============================================================================
void testWinDetection() {
    TestGame game(2, intMatrix({{1, 0}, {0, 1}}));
    int hooks = 0;
    game.setWinHook([&hooks]() { ++hooks; });

    check(hooks == 0, "初始不应触发 winHook");

    clickRow(game, 0);
    game.onKeyPress(L'f', false);        // R1 取负 -> 不再是单位阵
    check(matStr(game.matrix()) == "-1 0\n0 1", "取负后非单位阵");
    check(game.lastCheckWasWin == false, "非单位阵时 checkWin 返回 false");
    check(hooks == 0, "非单位阵不应触发 winHook");

    game.onKeyPress(L'f', false);        // 再取负 -> 变回单位阵
    check(matStr(game.matrix()) == "1 0\n0 1", "再取负恢复单位阵");
    check(game.lastCheckWasWin == true, "单位阵时 checkWin 返回 true");
    check(hooks == 1, "化为单位阵后应触发一次 winHook，实际 " + std::to_string(hooks));

    // 非单位阵操作不触发；只有再次回到单位阵才触发第二次
    game.onKeyPress(L'f', false);
    game.onKeyPress(L'f', false);
    check(hooks == 2, "第二次回到单位阵再触发一次，实际 " + std::to_string(hooks));
    check(game.winCount == 2, "checkWin 命中次数与钩子一致");

    // 撤销回到单位阵不会触发钩子（undo 不调用 finishOperation）
    game.onKeyPress(L'f', false);        // -1 0 / 0 1
    game.onKeyPress(L'z', false);        // 撤销 -> 单位阵
    check(isIdentity(game.matrix()), "撤销后是单位阵");
    check(hooks == 2, "撤销不触发 winHook，实际 " + std::to_string(hooks));

    // 没有设置钩子时到达通关状态也不能崩溃
    TestGame noHook(2, intMatrix({{1, 0}, {0, 1}}));
    clickRow(noHook, 0);
    noHook.onKeyPress(L'f', false);
    noHook.onKeyPress(L'f', false);
    check(noHook.winCount == 1, "未设置钩子时仍能检测通关");
}

// =============================================================================
//  7. 化简模式
// =============================================================================
void testSimplifyMode() {
    seedRandom(4242);
    SimplifyGame game(2, GameSettings(), false);
    check(game.order() == 2, "化简模式阶数");
    check(isInvertible(game.board(0)), "化简模式初始矩阵可逆");
    check(game.boardCount() == 1, "化简模式只有一张矩阵");

    int winCalls = 0;
    game.setWinHook([&winCalls]() { ++winCalls; });

    // ↺ 重新出题：每次都必须是可逆矩阵，且历史与选中状态被清空
    clickRow(game, 0);
    game.onKeyPress(L'a', false);
    check(game.historySize() == 1, "出题后按 a 产生历史");
    bool allInvertible = true;
    for (int i = 0; i < 20; ++i) {
        game.resetLevel();
        if (!isInvertible(game.board(0))) allInvertible = false;
        if (game.currentRow() != kNoRow || game.lastRow() != kNoRow) allInvertible = false;
    }
    check(allInvertible, "反复重出题始终得到可逆矩阵且清空选中状态");
    check(game.historySize() == 0, "重出题后历史清空");
    check(game.redoSize() == 0, "重出题后重做栈清空");
    check(game.currentRow() == kNoRow, "重出题后取消选中");

    // 1 阶模式可以直接玩到通关：元素是 -3..3 的非零整数。
    // a 的因子序列是 2,3,4,…（第 k 次按下等价于除以 k+1），因此若干次内
    // 一定能得到 ±1，再按 f 即可成为单位阵并触发 winHook。
    int oneWins = 0;
    int oneTrials = 0;
    for (int trial = 0; trial < 40; ++trial) {
        seedRandom(1000 + static_cast<unsigned int>(trial));
        SimplifyGame one(1, GameSettings(), false);
        ++oneTrials;
        check(one.order() == 1, "1 阶化简模式");
        check(isInvertible(one.board(0)), "1 阶初始矩阵可逆（非零）");
        if (oneWins > 0) continue;                    // 只要验证过即可，后面继续构造防崩溃

        int wins = 0;
        one.setWinHook([&wins]() { ++wins; });
        clickRow(one, 0);

        if (one.board(0)[0][0].toString() == "1") {
            // 初始就是单位阵，但 checkWin 只在操作后调用：
            // 取负再取负即可在恢复单位阵的同时触发通关
            one.onKeyPress(L'f', false);
            one.onKeyPress(L'f', false);
        } else {
            if (one.board(0)[0][0].toString().find('-') == 0) {
                one.onKeyPress(L'f', false);          // 先变成正数，便于用除法逼近 1
            }
            for (int k = 0; k < 4 && wins == 0; ++k) {
                one.onKeyPress(L'a', false);
            }
            if (wins == 0 && one.board(0)[0][0].toString() == "-1") {
                one.onKeyPress(L'f', false);
            }
        }
        oneWins += wins;
        if (wins > 0) {
            check(isIdentity(one.board(0)), "1 阶通关时确实是单位阵");
        }
    }
    check(oneWins > 0, "1 阶矩阵可玩到通关并触发 winHook，实际触发 " +
                       std::to_string(oneWins) + " 次 / " + std::to_string(oneTrials) + " 次尝试");
}

// v1.7 新增：n 的上限由 15 降为 10
void testOrderCap() {
    SimplifyGame big(25, GameSettings(), false);
    check(big.order() == 10, "SimplifyGame(25) 的阶数被夹到 10，实际 " +
                             std::to_string(big.order()));
    check(big.board(0).size() == 10 && big.board(0).cols() == 10, "被夹取后矩阵是 10x10");
    check(isInvertible(big.board(0)), "10 阶初始矩阵仍然可逆");

    SimplifyGame exact(10, GameSettings(), false);
    check(exact.order() == 10, "阶数 10 保持不变");

    RestoreGame restoreBig(25, GameSettings(), false);
    check(restoreBig.order() == 10, "RestoreGame(25) 的阶数被夹到 10");
}

// =============================================================================
//  8. 复原模式
// =============================================================================
void testRestoreMode() {
    seedRandom(99);
    RestoreGame game(2, GameSettings(), false);
    check(game.order() == 2, "复原模式阶数");
    // 当前矩阵（唯一参与行变换的那张）初始为单位阵
    check(isIdentity(game.board(0)), "复原模式当前矩阵初始为单位阵");
    check(game.boardCount() == 1, "复原模式只有当前矩阵参与行变换");

    int wins = 0;
    game.setWinHook([&wins]() { ++wins; });
    // 目标矩阵未知（在类内部），此处只验证不崩溃与基本不变量
    game.onKeyPress(L'1', true);
    game.onKeyPress(L'a', false);
    check(!isIdentity(game.board(0)), "复原模式执行 a 后当前矩阵改变");
    check(game.historySize() == 1, "复原模式的 a 产生历史");
    check(wins == 0, "刚开局不应立刻通关");

    game.onKeyPress(L'z', false);
    check(isIdentity(game.board(0)), "撤销后恢复为单位阵");
    check(game.historySize() == 0 && game.redoSize() == 1, "撤销后栈的变化正确");

    game.onKeyPress(L'x', false);
    check(!isIdentity(game.board(0)), "重做后又回到非单位阵");

    // 用 q / e / f / w / s 做一串操作后再全部撤销，必须回到单位阵
    seedRandom(5);
    RestoreGame g2(3, GameSettings(), false);
    check(isIdentity(g2.board(0)), "3 阶复原模式初始为单位阵");
    clickRow(g2, 0);
    clickRow(g2, 2);
    g2.onKeyPress(L'e', false);
    g2.onKeyPress(L'q', false);
    g2.onKeyPress(L'f', false);
    g2.onKeyPress(L'w', false);
    g2.onKeyPress(L's', false);
    for (int i = 0; i < 10; ++i) g2.onKeyPress(L'z', false);
    check(isIdentity(g2.board(0)), "多次撤销后回到单位阵: " + matStr(g2.board(0)));
}

// =============================================================================
//  9. 求逆模式：左右矩阵同步 + 结构化步骤记录
// =============================================================================
void testInverseMode() {
    seedRandom(7);
    InverseGame game(2, GameSettings());
    check(game.order() == 2, "求逆模式阶数");
    check(game.boardCount() == 2, "求逆模式有左右两张矩阵");
    // v1.7：左侧初始是随机可逆矩阵，右侧是单位阵
    check(isInvertible(game.board(0)), "求逆模式左矩阵初始可逆");
    check(isIdentity(game.board(1)), "求逆模式右矩阵初始为单位阵");
    check(stepsOf(game) == "无操作", "初始没有操作记录，实际: " + stepsOf(game));

    // 求逆模式有两块矩阵（左、右），行变换必须同步
    clickRow(game, 0);
    game.onKeyPress(L'a', false);          // 左右同时除以 2
    check(matStr(game.board(0)) == "-3/2 -1\n2 -1", "左矩阵同步变化: " + matStr(game.board(0)));
    check(matStr(game.board(1)) == "1/2 0\n0 1", "右矩阵同步变化: " + matStr(game.board(1)));
    check(stepsOf(game) == "第 1 步：行 1 除以 2", "除以 2 的步骤文案: " + stepsOf(game));

    // 撤销
    game.onKeyPress(L'z', false);
    check(isIdentity(game.board(1)), "撤销后右矩阵恢复为单位阵");
    check(matStr(game.board(0)) == "-3 -2\n2 -1", "撤销后左矩阵恢复原值: " +
          matStr(game.board(0)));

    // ── 步骤文案：v1.7 的格式串（GameBase::logStep 用的行号是 1 起始）──────
    //    第 1 步：行 1 除以 2
    //    第 2 步：行 2 加上行 1
    //    交换行 X 与 Y
    // 注意：下面这一段是**故意**按 Python v1.7 的一起始行号写的。如果这里红掉，
    // 说明 C++ 版把 0 起始的行号直接传给了 logStep（见文件末尾的失败明细）。
    {
        std::unique_ptr<InverseGame> g = makeInverseGame(2, intMatrix({{1, 0}, {0, 1}}));
        check(stepsOf(*g) == "无操作", "自定义初值后无操作记录");

        clickRow(*g, 0);
        g->onKeyPress(L'a', false);                 // 第 1 步：行 1 除以 2
        check(matStr(g->board(0)) == "1/2 0\n0 1", "左矩阵 R1/=2: " + matStr(g->board(0)));
        check(matStr(g->board(1)) == "1/2 0\n0 1", "右矩阵 R1/=2: " + matStr(g->board(1)));
        check(stepsOf(*g) == "第 1 步：行 1 除以 2", "第 1 步文案: " + stepsOf(*g));
        check(g->operations_.size() == 1, "记录了一步操作");
        // 与行号无关的检查：步骤条数与编号前缀
        check(stepsOf(*g).find("第 1 步：") == 0, "步骤以「第 1 步：」开头: " + stepsOf(*g));

        clickRow(*g, 1);                            // 当前行 1 -> 2（0 起始）
        g->onKeyPress(L'e', false);                 // 第 2 步：行 2 加上行 1
        check(matStr(g->board(0)) == "1/2 0\n1/2 1", "左矩阵 R2+=R1: " + matStr(g->board(0)));
        check(matStr(g->board(1)) == "1/2 0\n1/2 1", "右矩阵 R2+=R1: " + matStr(g->board(1)));
        check(stepsOf(*g) == "第 1 步：行 1 除以 2\n第 2 步：行 2 加上行 1",
              "两步文案: " + stepsOf(*g));
        check(g->operations_.size() == 2, "操作记录累计");
        check(stepsOf(*g).find("第 2 步：") != std::string::npos &&
              stepsOf(*g).find("加上行") != std::string::npos,
              "第二步以「第 2 步：」开头且含「加上行」: " + stepsOf(*g));

        // 撤销 / 重做后编号必须依然连续（v1.7 结构化记录的意义所在）
        g->onKeyPress(L'z', false);
        check(matStr(g->board(0)) == "1/2 0\n0 1", "撤销后左矩阵回到第 1 步: " +
              matStr(g->board(0)));
        check(g->operations_.size() == 1,
              "撤销后操作记录回到 1 条（Python 版把 operations 一并存入历史），实际 " +
              std::to_string(g->operations_.size()) + " 条: " + stepsOf(*g));
        check(stepsOf(*g) == "第 1 步：行 1 除以 2", "撤销后编号从 1 重新排: " + stepsOf(*g));
        // 撤销后不应再出现「第 2 步」
        check(stepsOf(*g).find("第 2 步") == std::string::npos,
              "撤销后不应残留第 2 步: " + stepsOf(*g));

        g->onKeyPress(L'x', false);
        check(matStr(g->board(0)) == "1/2 0\n1/2 1", "重做后左矩阵回到第 2 步");
        check(stepsOf(*g) == "第 1 步：行 1 除以 2\n第 2 步：行 2 加上行 1",
              "重做后编号连续: " + stepsOf(*g));
    }

    // 交换行的文案（move_up：交换行 X 与 Y）
    {
        std::unique_ptr<InverseGame> g = makeInverseGame(2, intMatrix({{1, 2}, {3, 4}}));
        clickRow(*g, 1);                            // 选中第 2 行
        g->onKeyPress(L'w', false);                 // 与第 1 行交换
        check(matStr(g->board(0)) == "3 4\n1 2", "w 交换左右两张矩阵: " + matStr(g->board(0)));
        check(matStr(g->board(1)) == "0 1\n1 0", "w 同步交换右矩阵: " + matStr(g->board(1)));
        check(stepsOf(*g).find("交换行 1 与 2") != std::string::npos,
              "交换步骤文案: " + stepsOf(*g));
        check(stepsOf(*g) == "第 1 步：交换行 1 与 2", "交换步骤完整文案: " + stepsOf(*g));

        // move_down：交换行 {currentRow} 与 {currentRow + 1}
        std::unique_ptr<InverseGame> g2 = makeInverseGame(3, Matrix::identity(3));
        clickRow(*g2, 0);
        g2->onKeyPress(L's', false);
        check(stepsOf(*g2) == "第 1 步：交换行 1 与 2", "s 的交换步骤文案: " + stepsOf(*g2));

        // 取负 / 乘以 / 减去 的文案
        std::unique_ptr<InverseGame> g3 = makeInverseGame(2, Matrix::identity(2));
        clickRow(*g3, 0);
        g3->onKeyPress(L'f', false);
        check(stepsOf(*g3) == "第 1 步：行 1 取负", "取负文案: " + stepsOf(*g3));
        clickRow(*g3, 0);
        g3->onKeyPress(L'd', false);
        check(stepsOf(*g3) == "第 1 步：行 1 取负\n第 2 步：行 1 乘以 2", "乘以文案: " +
              stepsOf(*g3));
        clickRow(*g3, 1);
        g3->onKeyPress(L'q', false);
        check(stepsOf(*g3).find("第 3 步：行 2 减去行 1") != std::string::npos,
              "减去文案: " + stepsOf(*g3));
    }

    // 左矩阵取负后不是单位阵，不应触发胜利
    {
        std::unique_ptr<InverseGame> g = makeInverseGame(2, Matrix::identity(2));
        int wins = 0;
        g->setWinHook([&wins]() { ++wins; });
        clickRow(*g, 0);
        g->onKeyPress(L'f', false);
        check(!isIdentity(g->board(0)), "左矩阵非单位阵");
        check(wins == 0, "左侧非单位阵时不应通关");
    }
}

// 符号自定义矩阵：符号项让矩阵"因为符号而可逆"
void testSymbolicCustomMatrix() {
    Expr a;
    check(Expr::tryParse("2*a+1", a), "解析 '2*a+1'");
    check(a.toString() == "2*a + 1", "符号表达式显示: " + a.toString());
    check(!a.isNumber(), "'2*a+1' 不是数值");

    Expr symA, one;
    check(Expr::tryParse("a", symA), "解析符号 a");
    check(Expr::tryParse("1", one), "解析常数 1");

    // [[a, 1], [1, a]]：行列式 a^2-1 ≠ 0，秩 2
    const Matrix invertible(std::vector<Matrix::Row>{{symA, one}, {one, symA}});
    check(matrixRank(invertible) == 2, "符号矩阵 [[a,1],[1,a]] 秩 2");
    check(isInvertible(invertible), "符号矩阵 [[a,1],[1,a]] 可逆（因为符号项）");

    // [[a, 1], [a, 1]]：两行相同，秩 1
    const Matrix singular(std::vector<Matrix::Row>{{symA, one}, {symA, one}});
    check(matrixRank(singular) == 1, "符号矩阵 [[a,1],[a,1]] 秩 1");
    check(!isInvertible(singular), "符号矩阵 [[a,1],[a,1]] 不可逆");

    // 数值矩阵里同样的结构：[[2,1],[1,2]] 可逆、[[2,1],[2,1]] 不可逆
    check(isInvertible(intMatrix({{2, 1}, {1, 2}})), "数值 [[2,1],[1,2]] 可逆");
    check(!isInvertible(intMatrix({{2, 1}, {2, 1}})), "数值 [[2,1],[2,1]] 不可逆");

    // 自定义矩阵也可以真的装进游戏里：makeInverseGame 后左右同步行变换
    std::unique_ptr<InverseGame> game = makeInverseGame(2, invertible);
    check(matricesEqual(game->board(0), invertible), "自定义左矩阵已装入游戏");
    clickRow(*game, 0);
    game->onKeyPress(L'f', false);
    check(matStr(game->board(0)) == "-a -1\n1 a", "符号矩阵取负后显示: " + matStr(game->board(0)));
    check(stepsOf(*game) == "第 1 步：行 1 取负", "符号矩阵也记录步骤: " + stepsOf(*game));
    game->onKeyPress(L'z', false);
    check(matricesEqual(game->board(0), invertible), "撤销后符号矩阵恢复");
}

// =============================================================================
//  10. 无界面地创建三个模式的真实窗口（验证控件创建不崩溃）
// =============================================================================
void testRealWindowCreation() {
    check(ui::silentMode(), "静默模式已开启");
    {
        SimplifyGame g(4, GameSettings(), false);
        check(g.window() != nullptr && g.window()->handle() != nullptr, "化简模式窗口创建");
        check(g.window()->children().size() >= 4 * 4 + 3, "化简模式产生了子控件（矩阵 16 + 按钮）");
        g.onKeyPress(L'1', true);
        g.onKeyPress(L'f', false);
        g.onKeyPress(L'z', false);
        check(g.window()->handle() != nullptr, "操作后窗口仍然有效");
    }
    {
        RestoreGame g(5, GameSettings(), false);
        check(g.window() != nullptr && g.window()->handle() != nullptr, "复原模式窗口创建");
        check(g.window()->children().size() >= 2 * 5 * 5, "复原模式控件数量足够（两块 5x5 矩阵）");
    }
    {
        InverseGame g(3, GameSettings());
        check(g.window() != nullptr && g.window()->handle() != nullptr, "求逆模式窗口创建");
        check(g.window()->children().size() >= 2 * 3 * 3 + 3, "求逆模式控件数量足够");
        check(isIdentity(g.board(1)), "真实求逆模式右矩阵初始为单位阵");
    }
    std::printf("  三个模式的窗口与控件均创建成功\n");
}

// =============================================================================
//  11. 新设置 showBorder = false 的传播
// =============================================================================
void testSettingsPropagation() {
    GameSettings noBorder;
    noBorder.showBorder = false;
    noBorder.fullscreen = false;

    {
        SimplifyGame g(3, noBorder, false);
        check(g.settings().showBorder == false, "化简模式读回 showBorder=false");
        check(g.window() != nullptr && g.window()->handle() != nullptr,
              "showBorder=false 时化简模式窗口仍能创建");
        check(g.window()->children().size() >= 3 * 3 + 3, "showBorder=false 时仍然布局出单元格");
    }
    {
        RestoreGame g(3, noBorder, false);
        check(g.settings().showBorder == false, "复原模式读回 showBorder=false");
        check(g.window() != nullptr && g.window()->handle() != nullptr,
              "showBorder=false 时复原模式窗口仍能创建");
        check(g.window()->children().size() >= 2 * 3 * 3,
              "showBorder=false 时复原模式仍然布局出单元格");
    }
    {
        InverseGame g(3, noBorder);
        check(g.settings().showBorder == false, "求逆模式读回 showBorder=false");
        check(g.window() != nullptr && g.window()->handle() != nullptr,
              "showBorder=false 时求逆模式窗口仍能创建");
        check(g.window()->children().size() >= 2 * 3 * 3 + 3,
              "showBorder=false 时求逆模式仍然布局出单元格");
    }

    // fullscreen 只影响窗口形态，构造阶段不应崩溃
    GameSettings full;
    full.fullscreen = true;
    SimplifyGame g(2, full, false);
    check(g.settings().fullscreen == true, "化简模式读回 fullscreen=true");
    check(g.window() != nullptr && g.window()->handle() != nullptr,
          "fullscreen=true 时窗口仍能创建");
}

// -----------------------------------------------------------------------------
//  回归测试：打开设置窗口不该弹任何提示，只有点「保存」才弹一次
// -----------------------------------------------------------------------------
//  用户报告的 bug：程序里一打开设置界面，还没做任何操作就弹出「设置已保存」。
//  原因：info(...) 被写在了 GameLauncher::openSettings() 的末尾，也就是"打开
//        窗口"这条路径上；原程序把它写在 save_settings() 回调内部。
//  这个测试走真实用户路径（点 ⚙️ 打开 → 点 保存），把行为钉死。
// -----------------------------------------------------------------------------

// 在 parent 的子控件里找控件文字正好等于 text 的那个
HWND findChildByText(HWND parent, const std::wstring& text) {
    struct Ctx { const std::wstring* text; HWND found; };
    Ctx ctx{&text, nullptr};
    ::EnumChildWindows(parent, [](HWND child, LPARAM lp) -> BOOL {
        Ctx* c = reinterpret_cast<Ctx*>(lp);
        wchar_t buf[256] = {0};
        ::GetWindowTextW(child, buf, 255);
        if (*c->text == buf) { c->found = child; return FALSE; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

// 在顶层窗口里找标题正好等于 text 且可见的那个
HWND findVisibleTopWindow(const std::wstring& text) {
    struct Ctx { const std::wstring* text; HWND found; };
    Ctx ctx{&text, nullptr};
    ::EnumWindows([](HWND top, LPARAM lp) -> BOOL {
        Ctx* c = reinterpret_cast<Ctx*>(lp);
        if (!::IsWindowVisible(top)) return TRUE;
        wchar_t buf[256] = {0};
        ::GetWindowTextW(top, buf, 255);
        if (*c->text == buf) { c->found = top; return FALSE; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

void testSettingsDialogNoSpuriousPopup() {
    struct Msg { std::wstring kind, text, caption; };
    std::vector<Msg> msgs;
    ui::setMessageHook([&msgs](const wchar_t* kind, const std::wstring& text,
                               const std::wstring& caption) {
        msgs.push_back(Msg{kind, text, caption});
    });

    // 点「保存」会真的把 game_progress.json 写进 exe 目录 —— 那是玩家真正的存档，
    // 测试跑完必须原样还原。
    const std::wstring savePath = lag::executableDirectory() + L"\\game_progress.json";
    std::string backup;
    const bool hadSaveFile = lag::readWholeFile(savePath, backup);

    GameLauncher launcher;
    check(launcher.start(), "启动器窗口创建成功");

    HWND gear = findChildByText(launcher.handle(), L"\u2699\uFE0F");
    check(gear != nullptr, "找到右上角设置按钮");
    if (gear) ::SendMessageW(gear, BM_CLICK, 0, 0);

    check(msgs.empty(),
          "打开设置窗口本身不弹任何消息框（回归：曾误弹「设置已保存」）");

    HWND dlg = findVisibleTopWindow(L"设置");
    check(dlg != nullptr, "设置窗口已打开（标题「设置」）");

    if (dlg) {
        HWND save = findChildByText(dlg, L"保存");
        check(save != nullptr, "设置窗口里找到「保存」按钮");
        if (save) ::SendMessageW(save, BM_CLICK, 0, 0);

        check(msgs.size() == 1, "点「保存」后恰好弹一次消息框");
        if (msgs.size() == 1) {
            check(msgs[0].kind == L"info", "该消息框是 info 类型");
            check(msgs[0].caption == L"设置已保存", "标题是「设置已保存」");
            check(msgs[0].text == L"设置已生效，下次打开游戏窗口将应用新设置。",
                  "正文与 save_settings() 里的一致");
        }
    }

    ui::setMessageHook(nullptr);
    if (hadSaveFile) lag::writeWholeFile(savePath, backup);
}

// =============================================================================
//  16. DPI 缩放下的排版
//
//  回归对象：125% / 150% 缩放的屏幕上，最大化之后的界面整体跑到右下角。
//
//  病根：syncClientSize() 曾经把 GetClientRect() 返回的**物理像素**直接存进
//  clientW_/clientH_，而 width()/height() 的每一个调用方（各模式的居中排版）
//  都把它当**逻辑像素**用，算完再交给 scale() 乘一遍 dpiScale_ —— 于是偏移量
//  被乘了两次。100% 缩放下 dpiScale_ == 1，两种写法结果完全相同，
//  所以在本机（dpiScale_ == 1.0）根本跑不出问题，必须用 setTestDpiScale()
//  人为把 dpiScale_ 顶到 1.25 才测得到。
// =============================================================================
namespace {

int iabs(int v) { return v < 0 ? -v : v; }

// 收集窗口里所有 Static 控件的客户区包围盒（化简模式里 Static 恰好就是矩阵单元格）
void staticBoundingBox(ui::Window* win, RECT& box, int& count) {
    box = RECT{0, 0, 0, 0};
    count = 0;
    POINT origin = {0, 0};
    ::ClientToScreen(win->handle(), &origin);

    for (HWND child : win->children()) {
        wchar_t cls[64] = {0};
        ::GetClassNameW(child, cls, 64);
        if (std::wstring(cls) != L"Static") continue;

        RECT r;
        ::GetWindowRect(child, &r);
        r.left -= origin.x;  r.right  -= origin.x;
        r.top  -= origin.y;  r.bottom -= origin.y;

        if (count == 0) {
            box = r;
        } else {
            if (r.left   < box.left)   box.left   = r.left;
            if (r.top    < box.top)    box.top    = r.top;
            if (r.right  > box.right)  box.right  = r.right;
            if (r.bottom > box.bottom) box.bottom = r.bottom;
        }
        ++count;
    }
}

// 按文字找按钮，返回它的客户区矩形
bool buttonRectByText(ui::Window* win, const std::wstring& text, RECT& out) {
    POINT origin = {0, 0};
    ::ClientToScreen(win->handle(), &origin);
    for (HWND child : win->children()) {
        wchar_t cls[64] = {0};
        ::GetClassNameW(child, cls, 64);
        if (std::wstring(cls) != L"Button") continue;
        wchar_t buf[128] = {0};
        ::GetWindowTextW(child, buf, 128);
        if (std::wstring(buf) != text) continue;
        RECT r;
        ::GetWindowRect(child, &r);
        r.left -= origin.x;  r.right  -= origin.x;
        r.top  -= origin.y;  r.bottom -= origin.y;
        out = r;
        return true;
    }
    return false;
}

int scaledBy(double dpi, int logical) {
    return static_cast<int>(logical * dpi + 0.5);
}

// 逐个取回窗口里全部 Static 控件的客户区矩形
void allStaticRects(ui::Window* win, std::vector<RECT>& out) {
    out.clear();
    POINT origin = {0, 0};
    ::ClientToScreen(win->handle(), &origin);

    for (HWND child : win->children()) {
        wchar_t cls[64] = {0};
        ::GetClassNameW(child, cls, 64);
        if (std::wstring(cls) != L"Static") continue;

        RECT r;
        ::GetWindowRect(child, &r);
        r.left -= origin.x;  r.right  -= origin.x;
        r.top  -= origin.y;  r.bottom -= origin.y;
        out.push_back(r);
    }
}

// 把矩形并入包围盒，并累加个数
void mergeRect(RECT& box, const RECT& r, int& count) {
    if (count == 0) {
        box = r;
    } else {
        if (r.left   < box.left)   box.left   = r.left;
        if (r.top    < box.top)    box.top    = r.top;
        if (r.right  > box.right)  box.right  = r.right;
        if (r.bottom > box.bottom) box.bottom = r.bottom;
    }
    ++count;
}

// 复原 / 求逆模式是"左右两栏紧挨着居中"，断言这一点。
// 早期版本按 w/4 与 3w/4 摆两栏，窗口一最大化就被推到屏幕左右两侧。
void checkTwoColumnCentered(ui::Window* win, int n, const std::string& tag) {
    RECT client;
    ::GetClientRect(win->handle(), &client);
    const int physW = client.right - client.left;
    const int mid = physW / 2;

    std::vector<RECT> cells;
    allStaticRects(win, cells);
    check(static_cast<int>(cells.size()) == 2 * n * n,
          tag + "：左右两栏共 " + std::to_string(2 * n * n) + " 个单元格");

    RECT left{0, 0, 0, 0}, right{0, 0, 0, 0};
    int lc = 0, rc = 0;
    for (const RECT& r : cells) {
        if ((r.left + r.right) / 2 < mid) mergeRect(left, r, lc);
        else                              mergeRect(right, r, rc);
    }
    check(lc == n * n && rc == n * n,
          tag + "：两栏各 " + std::to_string(n * n) + " 个单元格（实得 " +
          std::to_string(lc) + " / " + std::to_string(rc) + "）");
    if (lc == 0 || rc == 0) return;

    // 两栏间隙 = padx(20) + padx(20) = 40 逻辑像素
    const int gap = right.left - left.right;
    check(gap >= 30 && gap <= 50,
          tag + "：两栏间隙 ≈ 40（padx=20+20），实际 " + std::to_string(gap));

    // 整块内容（从左栏最左到右栏最右）必须水平居中
    const int center = (left.left + right.right) / 2;
    check(iabs(center - mid) <= 4,
          tag + "：两栏整体水平居中（中心 " + std::to_string(center) +
          " / 客户区中心 " + std::to_string(mid) + "）");
}

}  // namespace

void testDpiLayoutCentering() {
    const int n = 6;
    GameSettings settings;                     // 非全屏：走 state('zoomed') 那条路
    SimplifyGame g(n, settings, false);
    ui::Window* win = g.window();
    check(win != nullptr && win->handle() != nullptr, "化简模式窗口可用于 DPI 排版测试");
    if (!win || !win->handle()) return;

    const double scales[] = {1.0, 1.25, 1.5, 2.0};

    // 以 100% 那档的实测尺寸为基准。像素是整数，单元格之间还留了 2 像素缝隙，
    // 逐格取整会累积出几像素误差，所以只做相对比较，不去硬算绝对像素。
    RECT base;
    int baseCount = 0;
    win->setTestDpiScale(1.0);
    staticBoundingBox(win, base, baseCount);
    const int baseW = base.right - base.left;
    const int baseH = base.bottom - base.top;

    for (double dpi : scales) {
        // 强制 DPI 并触发一次重排（等价于把程序搬到 125% / 150% / 200% 的屏幕上）
        win->setTestDpiScale(dpi);

        const std::string tag = "D" + std::to_string(static_cast<int>(dpi * 100)) + "%";

        RECT box;
        int count = 0;
        staticBoundingBox(win, box, count);
        check(count == n * n, tag + ": 矩阵小区格数 = " + std::to_string(n * n));

        RECT client;
        ::GetClientRect(win->handle(), &client);
        const int physW = client.right - client.left;
        const int physH = client.bottom - client.top;

        // 网格随 DPI 一起放大（±6 像素容差，覆盖逐格取整的累积误差）
        const int expGridW = scaledBy(dpi, baseW);
        const int expGridH = scaledBy(dpi, baseH);
        check(iabs((box.right - box.left) - expGridW) <= 6,
              tag + ": 网格宽度随 DPI 放大到 " + std::to_string(expGridW) +
              "（实际 " + std::to_string(box.right - box.left) + "）");
        check(iabs((box.bottom - box.top) - expGridH) <= 6,
              tag + ": 网格高度随 DPI 放大到 " + std::to_string(expGridH) +
              "（实际 " + std::to_string(box.bottom - box.top) + "）");

        // 关键断言：水平方向左右留白必须几乎相等。
        // 病根就是把物理值当逻辑值用，于是左边留白被放大 dpi 倍、右边被挤掉，
        // 网格整体偏到右下角 —— 这一条在 125% 下会差出好几百像素。
        // 容差 = 末尾那 2 逻辑像素的单元格缝隙 + 2 像素取整。
        const int leftGap  = box.left;
        const int rightGap = physW - box.right;
        check(iabs(leftGap - rightGap) <= scaledBy(dpi, 2) + 2,
              tag + ": 网格水平居中（左 " + std::to_string(leftGap) +
              " / 右 " + std::to_string(rightGap) + "）");

        // 垂直方向：化简模式的公式是 56 + (H - 56 - 66 - gridH)/2
        const int logicalW = win->width();
        const int logicalH = win->height();
        int expY = 56 + (logicalH - 56 - 66 - n * 45) / 2;
        if (expY < 56) expY = 56;
        check(iabs(box.top - scaledBy(dpi, expY)) <= 3,
              tag + ": 网格纵向位置符合居中公式（期望 " +
              std::to_string(scaledBy(dpi, expY)) + "，实际 " + std::to_string(box.top) + "）");

        // 网格必须完整落在客户区里（排版被放大过头就会出界）
        check(box.right <= physW && box.bottom <= physH,
              tag + ": 网格未超出客户区（" + std::to_string(physW) + "x" +
              std::to_string(physH) + "）");

        // "?" 与 "返回主界面" 要贴着右上 / 右下角，而且必须跟着窗口尺寸走
        // （它们只在构造时摆过一次，这是一开始漏掉的第二个问题）
        RECT help;
        check(buttonRectByText(win, L"?", help), tag + ": 找到右上角「?」按钮");
        check(iabs(help.right - scaledBy(dpi, logicalW - 30)) <= 3,
              tag + ": 「?」贴着客户区右边缘（期望 " +
              std::to_string(scaledBy(dpi, logicalW - 30)) + "，实际 " +
              std::to_string(help.right) + "）");

        RECT back;
        check(buttonRectByText(win, L"返回主界面", back), tag + ": 找到右下角「返回主界面」按钮");
        // 原程序：place(relx=0.95, rely=0.95, anchor='se')
        // → 按钮右下角落在客户区的 (0.95w, 0.95h)
        check(iabs(back.right - scaledBy(dpi, logicalW * 95 / 100)) <= 3,
              tag + ": 「返回主界面」右边缘在 95% 宽度处（期望 " +
              std::to_string(scaledBy(dpi, logicalW * 95 / 100)) + "，实际 " +
              std::to_string(back.right) + "）");
        check(iabs(back.bottom - scaledBy(dpi, logicalH * 95 / 100)) <= 3,
              tag + ": 「返回主界面」下边缘在 95% 高度处（期望 " +
              std::to_string(scaledBy(dpi, logicalH * 95 / 100)) + "，实际 " +
              std::to_string(back.bottom) + "）");
    }

    win->setTestDpiScale(1.0);
    std::printf("  100%% / 125%% / 150%% / 200%% 四档缩放排版均居中\n");
}

// =============================================================================
//  回归对象（三）：窗口尺寸变化时必须通知注册过的重排回调
//
//  GameBase 不是 ui::Window 的派生类，四个游戏模式都只能靠
//  setResizeHandler() 收到尺寸变化。早期 WM_SIZE 分支里只调了虚函数
//  onResize()，没有转发给 onResize_ 回调，于是用户拖动边框改变窗口大小时
//  游戏界面不会重排（最大化那次之所以正常，是因为 applyWindowMode()
//  在之后手工补了一次 relayout()）。
// =============================================================================
void testResizeHandlerFires() {
    ui::Window win;
    check(win.create(L"resize probe", 320, 240, true), "创建用于测试重排回调的窗口");
    if (!win.handle()) return;

    int calls = 0;
    int lastW = -1, lastH = -1;
    win.setResizeHandler([&](int w, int h) { ++calls; lastW = w; lastH = h; });

    check(calls == 0, "注册重排回调本身不会立刻触发");
    check(win.width() == 320 && win.height() == 240,
          "创建后逻辑客户区 = 320x240");

    ::SetWindowPos(win.handle(), nullptr, 0, 0, 640, 400,
                   SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    check(calls >= 1, "改变窗口尺寸触发了重排回调");
    check(lastW == win.width() && lastH == win.height(),
          "回调收到的尺寸与 width()/height() 一致（" + std::to_string(lastW) + "x" +
          std::to_string(lastH) + "）");
    check(lastW > 320 && lastH > 240,
          "回调收到的尺寸确实变大了（" + std::to_string(lastW) + "x" +
          std::to_string(lastH) + "）");

    win.setResizeHandler(nullptr);   // 避免窗口析构时回调访问已销毁的局部变量
    std::printf("  WM_SIZE 已正确转发给 setResizeHandler 回调\n");
}

// =============================================================================
//  回归对象（四）：复原 / 求逆模式的两栏必须紧挨着居中
// =============================================================================
void testTwoColumnLayout() {
    GameSettings settings;
    const int n = 4;

    {
        RestoreGame g(n, settings, false);
        ui::Window* win = g.window();
        check(win != nullptr && win->handle() != nullptr, "复原模式窗口可用于双栏排版测试");
        if (win && win->handle()) checkTwoColumnCentered(win, n, "复原模式");
    }
    {
        InverseGame g(n, settings);
        ui::Window* win = g.window();
        check(win != nullptr && win->handle() != nullptr, "求逆模式窗口可用于双栏排版测试");
        if (win && win->handle()) checkTwoColumnCentered(win, n, "求逆模式");
    }
    std::printf("  复原 / 求逆模式两栏间隙 40 且整体居中\n");
}

}  // namespace

int main() {
    ui::setSilentMode(true);          // 关闭所有消息框（必须最先调用）

    std::printf("== 存档与设置 JSON ==\n");       testProgressJson();
    std::printf("== 数学内核边界 ==\n");         testMathEdges();
    std::printf("== 选中行与行操作 ==\n");       testSelectionAndRowOps();
    std::printf("== Ctrl+0 选中第 10 行 ==\n");  testCtrlZeroSelectsTenthRow();
    std::printf("== a/d 连击规则 ==\n");         testEscalatingFactor();
    std::printf("== 撤销/重做 ==\n");            testUndoRedo();
    std::printf("== 通关检测与 winHook ==\n");   testWinDetection();
    std::printf("== 化简模式 ==\n");             testSimplifyMode();
    std::printf("== 阶数上限 ==\n");             testOrderCap();
    std::printf("== 复原模式 ==\n");             testRestoreMode();
    std::printf("== 求逆模式与步骤记录 ==\n");   testInverseMode();
    std::printf("== 符号自定义矩阵 ==\n");       testSymbolicCustomMatrix();
    std::printf("== 真实窗口创建 ==\n");         testRealWindowCreation();
    std::printf("== 设置传播 ==\n");             testSettingsPropagation();
    std::printf("== 设置窗口回归 ==\n");         testSettingsDialogNoSpuriousPopup();
    std::printf("== DPI 缩放排版 ==\n");         testDpiLayoutCentering();
    std::printf("== 窗口缩放回调 ==\n");         testResizeHandlerFires();
    std::printf("== 双栏居中排版 ==\n");         testTwoColumnLayout();

    std::printf("\n通过 %d 项，失败 %d 项\n", g_pass, g_fail);
    if (g_fail) {
        std::printf("\n失败明细：\n%s", g_log.c_str());
    }
    return g_fail == 0 ? 0 : 1;
}
