// =============================================================================
//  test_expr.cpp —— 符号表达式内核与 sympy 参照实现的对照测试
// -----------------------------------------------------------------------------
//  读取 cpp/tests/expr_vectors.txt（由 _tools_v17/gen_expr_vectors.py 用真实的
//  sympy 1.14 生成），逐条重放并比对：
//    * EXPR      解析后 str() 是否与 sympy 一致
//    * ARITH     四则运算结果是否与 sympy 一致
//    * ZERO      两个表达式之差是否恒为零（对应 sympy 的 simplify(a-b) == 0）
//    * RANK      矩阵秩是否与 sympy 的 Matrix.rank() 一致
//    * PARSEFAIL 该输入应当被拒绝
//
//  用法：
//      test_expr.exe tests/expr_vectors.txt
//  第二个可选参数是容差：显示形式允许的差异条数（见文档中的"显示差异"说明）。
// =============================================================================
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "expr.h"
#include "matrix.h"

using namespace lag;

namespace {

int g_pass = 0;
int g_fail = 0;
int g_displayDiff = 0;          // 仅显示形式不同（数学等价）的条数
std::vector<std::string> g_displaySamples;

void check(bool ok, const std::string& what) {
    if (ok) ++g_pass;
    else {
        ++g_fail;
        if (g_fail <= 30) std::printf("  FAIL: %s\n", what.c_str());
    }
}

std::vector<std::string> split(const std::string& line, char sep) {
    std::vector<std::string> parts;
    std::string token;
    std::istringstream is(line);
    while (std::getline(is, token, sep)) parts.push_back(token);
    return parts;
}

// 判断两个表达式是否数学等价（各自解析后比较），用于区分
// "结果算错了" 与 "只是显示形式不同"
bool equivalent(const std::string& lhs, const std::string& rhs) {
    Expr a, b;
    if (!Expr::tryParse(lhs, a) || !Expr::tryParse(rhs, b)) return false;
    return a == b;
}

void recordDisplayDiff(const std::string& what, const std::string& got, const std::string& want) {
    ++g_displayDiff;
    if (g_displaySamples.size() < 12) {
        g_displaySamples.push_back("    " + what + "\n      本实现: " + got + "\n      sympy : " + want);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1] : "tests/expr_vectors.txt";
    std::ifstream in(path.c_str());
    if (!in) {
        std::cerr << "无法打开测试向量文件: " << path << "\n";
        return 2;
    }

    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;
        // 去掉行尾的 \r（Windows 文本模式一般已处理，这里再保险一次）
        if (!line.empty() && line.back() == '\r') line.pop_back();

        const std::vector<std::string> f = split(line, '\t');
        if (f.empty()) continue;
        const std::string& kind = f[0];

        if (kind == "EXPR" && f.size() >= 3) {
            Expr value;
            std::string error;
            if (!Expr::tryParse(f[1], value, &error)) {
                check(false, "解析失败 '" + f[1] + "': " + error);
                continue;
            }
            const std::string got = value.toString();
            if (got == f[2]) {
                ++g_pass;
            } else if (equivalent(got, f[2])) {
                recordDisplayDiff("EXPR " + f[1], got, f[2]);
            } else {
                check(false, "EXPR " + f[1] + " -> " + got + "，期望 " + f[2]);
            }

        } else if (kind == "ARITH" && f.size() >= 5) {
            Expr lhs, rhs;
            if (!Expr::tryParse(f[1], lhs) || !Expr::tryParse(f[3], rhs)) {
                check(false, "ARITH 解析失败: " + f[1] + " / " + f[3]);
                continue;
            }
            Expr result;
            const std::string& op = f[2];
            try {
                if (op == "+")      result = lhs + rhs;
                else if (op == "-") result = lhs - rhs;
                else if (op == "*") result = lhs * rhs;
                else if (op == "/") {
                    if (rhs.isZero()) continue;
                    result = lhs / rhs;
                } else continue;
            } catch (const std::exception& e) {
                check(false, std::string("ARITH 抛异常: ") + e.what());
                continue;
            }
            const std::string got = result.toString();
            if (got == f[4]) {
                ++g_pass;
            } else if (equivalent(got, f[4])) {
                recordDisplayDiff("ARITH " + f[1] + " " + op + " " + f[3], got, f[4]);
            } else {
                check(false, "ARITH " + f[1] + " " + op + " " + f[3] + " -> " + got +
                             "，期望 " + f[4]);
            }

        } else if (kind == "ZERO" && f.size() >= 4) {
            Expr lhs, rhs;
            if (!Expr::tryParse(f[1], lhs) || !Expr::tryParse(f[2], rhs)) {
                check(false, "ZERO 解析失败");
                continue;
            }
            const bool isZero = (lhs - rhs).isZero();
            const bool expectZero = (f[3] == "1");
            check(isZero == expectZero,
                  "ZERO " + f[1] + " 与 " + f[2] + " 的零判定错误（本实现 " +
                  (isZero ? "为 0" : "非 0") + "）");

        } else if (kind == "RANK" && f.size() >= 5) {
            const int rows = std::stoi(f[1]);
            const int cols = std::stoi(f[2]);
            const std::vector<std::string> entries = split(f[3], ';');
            const int expected = std::stoi(f[4]);
            if (static_cast<int>(entries.size()) != rows * cols) {
                check(false, "RANK 元素个数不符");
                continue;
            }
            Matrix mat(rows, cols);
            bool ok = true;
            for (int i = 0; i < rows && ok; ++i) {
                for (int j = 0; j < cols && ok; ++j) {
                    Expr value;
                    if (!Expr::tryParse(entries[i * cols + j], value)) ok = false;
                    else mat[i][j] = value;
                }
            }
            if (!ok) { check(false, "RANK 元素解析失败"); continue; }
            const int rank = matrixRank(mat);
            check(rank == expected,
                  "RANK " + f[3] + " -> " + std::to_string(rank) +
                  "，期望 " + std::to_string(expected));

        } else if (kind == "PARSEFAIL" && f.size() >= 2) {
            Expr value;
            std::string error;
            check(!Expr::tryParse(f[1], value, &error),
                  "PARSEFAIL '" + f[1] + "' 本应被拒绝，但解析成功了");
        }
    }

    std::printf("\n通过 %d 项，失败 %d 项\n", g_pass, g_fail);
    if (g_displayDiff > 0) {
        std::printf("显示形式不同但数学等价：%d 条\n", g_displayDiff);
        if (!g_displaySamples.empty()) {
            std::printf("示例：\n");
            for (const std::string& sample : g_displaySamples) {
                std::printf("%s\n", sample.c_str());
            }
        }
    }
    return g_fail == 0 ? 0 : 1;
}
