// =============================================================================
//  test_math.cpp —— 数学内核与 Python 参照实现的对照测试
// -----------------------------------------------------------------------------
//  读取 cpp/tests/math_vectors.txt（由 _tools/gen_math_vectors.py 生成，
//  参照实现是逆向还原并逐条指令校验过的 common.py），逐条重放并比对结果。
//  任何一条不一致都会打印出来并以非零码退出。
//
//  用法：
//      g++ -std=c++17 -Iinclude tests/test_math.cpp src/fraction.cpp src/matrix.cpp
//          -o build/test_math.exe
//      build/test_math.exe tests/math_vectors.txt
// =============================================================================
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "fraction.h"
#include "matrix.h"

using lag::Fraction;
using lag::Matrix;

namespace {

int g_pass = 0;
int g_fail = 0;

void check(bool condition, const std::string& what) {
    if (condition) {
        ++g_pass;
    } else {
        ++g_fail;
        if (g_fail <= 40) std::cout << "  FAIL: " << what << "\n";
    }
}

std::vector<std::string> split(const std::string& line, char sep) {
    std::vector<std::string> parts;
    std::string token;
    std::istringstream is(line);
    while (std::getline(is, token, sep)) parts.push_back(token);
    return parts;
}

// "6/7" 或 "-3" -> Fraction
Fraction parseFrac(const std::string& text) {
    return Fraction::parse(text);
}

// 把一串 "a/b c/d ..." 读成 n×n 矩阵
Matrix parseMatrix(int n, std::istringstream& is) {
    Matrix m(n);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            std::string token;
            is >> token;
            m[i][j] = parseFrac(token);
        }
    }
    return m;
}

std::string matToString(const Matrix& m) {
    std::string out;
    for (int i = 0; i < m.size(); ++i) {
        for (int j = 0; j < m.size(); ++j) {
            if (!out.empty()) out += ' ';
            out += m[i][j].toString();
        }
    }
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1] : "tests/math_vectors.txt";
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

        std::istringstream is(line);
        std::string kind;
        is >> kind;

        if (kind == "FRACTION") {
            // FRACTION <a> <op> <b> <expect>
            std::string a, op, b, expect;
            is >> a >> op >> b >> expect;
            const Fraction fa = parseFrac(a);
            const Fraction fb = parseFrac(b);
            Fraction result;
            if (op == "+") result = fa + fb;
            else if (op == "-") result = fa - fb;
            else if (op == "*") result = fa * fb;
            else if (op == "/") result = fa / fb;
            check(result == parseFrac(expect),
                  "line " + std::to_string(lineNo) + ": " + a + " " + op + " " + b +
                  " = " + result.toString() + ", 期望 " + expect);

        } else if (kind == "COMPARE") {
            // COMPARE <a> <op> <b> <0|1>
            std::string a, op, b;
            int expect = 0;
            is >> a >> op >> b >> expect;
            const Fraction fa = parseFrac(a);
            const Fraction fb = parseFrac(b);
            bool got = false;
            if (op == "<")       got = fa < fb;
            else if (op == "<=") got = fa <= fb;
            else if (op == "==") got = fa == fb;
            else if (op == "!=") got = fa != fb;
            check(got == (expect != 0),
                  "line " + std::to_string(lineNo) + ": " + a + " " + op + " " + b);

        } else if (kind == "MATRIX") {
            // MATRIX <n> <init n*n> <result n*n> <inv> <ident> <opcount> <ops>
            // 每个 op 形如 "swap_rows,1,2"，多个 op 用 '|' 分隔
            int n = 0, opCount = 0;
            is >> n;
            Matrix m = parseMatrix(n, is);
            Matrix expected = parseMatrix(n, is);
            int inv = 0, ident = 0;
            is >> inv >> ident >> opCount;
            std::string opsRaw;
            std::getline(is, opsRaw);
            // 去掉行首空白
            std::size_t first = opsRaw.find_first_not_of(" \t");
            opsRaw = (first == std::string::npos) ? std::string() : opsRaw.substr(first);

            // 原矩阵的副本，供 isInvertible 使用
            const Matrix original = m;

            if (!opsRaw.empty()) {
                for (const std::string& opText : split(opsRaw, '|')) {
                    std::vector<std::string> f = split(opText, ',');
                    if (f.empty()) continue;
                    const std::string& name = f[0];
                    if (name == "swap_rows") {
                        lag::swapRows(m, std::stoi(f[1]), std::stoi(f[2]));
                    } else if (name == "row_add") {
                        lag::rowAdd(m, std::stoi(f[1]), std::stoi(f[2]), parseFrac(f[3]));
                    } else if (name == "row_sub") {
                        lag::rowSub(m, std::stoi(f[1]), std::stoi(f[2]), parseFrac(f[3]));
                    } else if (name == "row_scale") {
                        lag::rowScale(m, std::stoi(f[1]), parseFrac(f[2]));
                    } else if (name == "row_divide") {
                        lag::rowDivide(m, std::stoi(f[1]), parseFrac(f[2]));
                    } else if (name == "row_negate") {
                        lag::rowNegate(m, std::stoi(f[1]));
                    }
                }
            }

            check(matToString(m) == matToString(expected),
                  "line " + std::to_string(lineNo) + " 行变换结果不符:\n"
                  "    得到 " + matToString(m) + "\n    期望 " + matToString(expected));
            check(lag::isInvertible(original) == (inv != 0),
                  "line " + std::to_string(lineNo) + " isInvertible 不符");
            check(lag::isIdentity(m) == (ident != 0),
                  "line " + std::to_string(lineNo) + " isIdentity 不符");

        } else if (kind == "EQUAL") {
            int n = 0, expect = 0;
            is >> n;
            Matrix a = parseMatrix(n, is);
            Matrix b = parseMatrix(n, is);
            is >> expect;
            check(lag::matricesEqual(a, b) == (expect != 0),
                  "line " + std::to_string(lineNo) + " matricesEqual 不符");
        }
    }

    std::cout << "\n通过 " << g_pass << " 项，失败 " << g_fail << " 项\n";
    return g_fail == 0 ? 0 : 1;
}
