// =============================================================================
//  test_json.cpp —— JSON 模块的「与 Python 逐字节一致」对照测试
// -----------------------------------------------------------------------------
//  测试思路：
//  1) 本程序把若干组数据分别按「紧凑 dump()」和「缩进 dumpIndented(n)」写出，
//     结果按固定格式落到 out/cpp_dump.txt；
//  2) 配套的 tools/compare_json.py 用标准库 json 构造完全相同的数据，用
//     json.dumps(obj) / json.dumps(obj, ensure_ascii=False, indent=n) 生成
//     out/py_dump.txt；
//  3) 两者逐字节比较。分节写成 "### <标签>[:<缩进>]" 头，方便出差异时定位。
//
//  之所以让 C++ 生成测试文件而不是把两边的期望值写死在代码里：
//  期望值一旦写死，就成了「我按自己的理解抄了一遍」，抄错了也测不出来。
//  让真 Python 现算，才是真正的对照。
//
//  编译（MinGW-w64 g++，一整行，不要折行）：
//      g++ -std=c++17 -Wall -Wextra -Icpp/include -o cpp/build/test_json.exe cpp/tests/test_json.cpp cpp/src/json.cpp -static
//  运行（工作目录必须是仓库根，输出会写到 cpp/build/out/）：
//      cpp\build\test_json.exe
// =============================================================================
#include "json.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using lag::json::Value;

namespace {

int g_checks = 0;
int g_failures = 0;

void report(bool ok, const std::string& what) {
    ++g_checks;
    if (ok) {
        std::cout << "  [ok]   " << what << "\n";
    } else {
        ++g_failures;
        std::cout << "  [FAIL] " << what << "\n";
    }
}

// 把文本转成「看得见换行」的形式，方便失败时直接打印到控制台
std::string visible(const std::string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += static_cast<char>(c); break;
        }
    }
    return out;
}

// 一个测试项：标签 + 缩进宽度 + 数据
struct Case {
    std::string label;
    int indent;
    Value value;
};

Value matrixOfRows(std::vector<std::vector<std::string>> rows) {
    Value outer = Value::array();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        Value inner = Value::array();
        for (std::size_t j = 0; j < rows[i].size(); ++j) {
            inner.push_back(Value(rows[i][j]));
        }
        outer.push_back(inner);
    }
    return outer;
}

// ---- 各项测试数据（必须与 tools/compare_json.py 逐字段对应）-----------------
std::vector<Case> buildCases() {
    std::vector<Case> cases;

    // ---- 1) 关卡进度：紧凑模式（对应原 main.py 的 json.dump(self.progress, f)）
    {
        Value v = Value::object();
        v.set("mode1", Value(3LL));
        v.set("mode2", Value(40LL));
        cases.push_back(Case{"progress_small", 2, v});
    }

    // ---- 2) 带 settings 的进度：紧凑模式
    {
        Value settings = Value::object();
        settings.set("fullscreen", Value(false));
        settings.set("show_border", Value(true));

        Value v = Value::object();
        v.set("mode1", Value(1LL));
        v.set("mode2", Value(1LL));
        v.set("settings", settings);
        cases.push_back(Case{"progress_settings", 2, v});
    }

    // ---- 3) saved_matrices.json 形状：两条记录、中文名、嵌套字符串矩阵、缩进 2
    {
        Value v = Value::array();
        for (int i = 0; i < 2; ++i) {
            Value entry = Value::object();
            entry.set("name", Value(i == 0 ? u8"测试矩阵" : u8"3×3 单位阵"));
            entry.set("rows", Value(static_cast<long long>(i == 0 ? 2 : 3)));
            entry.set("cols", Value(static_cast<long long>(i == 0 ? 2 : 3)));
            entry.set("created", Value(i == 0 ? "2024-01-01 12:00:00" : "2024-02-29 23:59:59"));
            entry.set("matrix",
                      i == 0 ? matrixOfRows({{"1", "2"}, {"3", "4"}})
                             : matrixOfRows({{"1", "0", "0"},
                                             {"0", "1", "0"},
                                             {"0", "0", "1"}}));
            v.push_back(entry);
        }
        cases.push_back(Case{"saved_matrices_2", 2, v});
    }

    // ---- 4) 空数组 / 空对象：两种模式都必须测
    cases.push_back(Case{"empty_array", 2, Value::array()});
    cases.push_back(Case{"empty_object", 2, Value::object()});

    // 嵌套的空容器：空数组写在对象里时，Python 同样不换行
    {
        Value v = Value::object();
        v.set("list", Value::array());
        v.set("dict", Value::object());
        v.set("after", Value(1LL));
        cases.push_back(Case{"nested_empty", 2, v});
    }

    // ---- 5) 需要转义的字符串：引号、反斜杠、换行、制表符、中文
    //      注意紧凑模式（ensure_ascii=True）下中文必须变成 \uXXXX，
    //      缩进模式（ensure_ascii=False）下中文才是原样 UTF-8。
    {
        Value arr = Value::array();
        arr.push_back(Value("quote:\" backslash:\\ tab:\t newline:\n end"));
        arr.push_back(Value(u8"中文与 ASCII 混排"));
        arr.push_back(Value(""));
        arr.push_back(Value("a\r\nb"));                      // CRLF
        arr.push_back(Value(std::string("ctrl:\x01\x1f\b\f")));
        arr.push_back(Value("leading/trailing  spaces "));
        arr.push_back(Value(u8"🌰 emoji 走代理对"));          // 非 BMP -> \ud83c\udf30
        cases.push_back(Case{"escapes", 2, arr});
    }
    // 键里也有转义和中文，检验成员的键名走的是同一套转义
    {
        Value v = Value::object();
        v.set("带\"引号\"的键", Value(1LL));
        v.set("tab\tkey", Value(u8"值"));
        v.set("", Value(0LL));
        cases.push_back(Case{"weird_keys", 2, v});
    }

    // ---- 补充：任务书里逐字给出的那个例子，必须一字不差地复现
    {
        Value entry = Value::object();
        entry.set("name", Value(u8"测试"));
        entry.set("rows", Value(1LL));
        entry.set("cols", Value(2LL));
        entry.set("matrix", matrixOfRows({{"1", "2"}}));
        Value v = Value::array();
        v.push_back(entry);
        cases.push_back(Case{"spec_example", 2, v});
    }

    // ---- 补充：数值边界（本项目的数值都是整数，这里把边界都过一遍）
    {
        Value v = Value::object();
        v.set("zero", Value(0LL));
        v.set("neg_one", Value(-1LL));
        v.set("neg_big", Value(-2147483648LL));
        v.set("int_max", Value(2147483647LL));
        v.set("long_max", Value(9223372036854775807LL));
        v.set("long_min", Value(-9223372036854775807LL - 1));
        v.set("as_double_3", Value(3.0));        // 整数值的 double -> 按整数输出
        v.set("as_double_0", Value(0.0));
        v.set("as_double_frac", Value(2.5));     // 非整数值 -> 最短往返表示
        cases.push_back(Case{"numbers_edge", 2, v});
    }

    // ---- 补充：深层嵌套 + 标量根（Python 的 json.dumps 也支持标量根）
    {
        Value inner = Value::array();
        inner.push_back(Value(1LL));
        inner.push_back(Value(2LL));
        Value outer = Value::array();
        outer.push_back(inner);
        outer.push_back(Value::array());
        outer.push_back(Value(u8"尾巴"));
        cases.push_back(Case{"deep_nest", 2, outer});
    }

    // ---- 补充：缩进宽度 0 / 1 / 4 / 8 都过一遍，确认缩进是「宽度」参数而不是写死两格
    {
        Value v = Value::object();
        Value items = Value::array();
        items.push_back(Value(1LL));
        Value box = Value::object();
        box.set("k", Value(u8"中"));
        items.push_back(box);
        v.set("items", items);
        cases.push_back(Case{"indent_0", 0, v});
        cases.push_back(Case{"indent_1", 1, v});
        cases.push_back(Case{"indent_4", 4, v});
        cases.push_back(Case{"indent_8", 8, v});
    }

    return cases;
}

// ---- 解析测试 ---------------------------------------------------------------
//  解析的验收标准有两条：
//    (a) 能解析并且各字段取值正确（含转义、代理对、浮点、空白、重复键）；
//    (b) 解析 Python 的输出再 dump 回去，结果必须与原文逐字节相同 ——
//        这条才是「两个版本能共用数据文件」的真正保险。
void checkParsing(
    const std::vector<std::pair<std::string, std::string>>& compact,
    const std::vector<std::pair<std::string, std::string>>& pretty) {

    std::cout << "\n== 解析测试 ==\n";

    // (1) 基本的取值正确性
    {
        Value v;
        std::string err;
        const std::string text =
            "  {\n \"mode1\" : 3 , \"mode2\" : 40 , \"settings\" : { "
            "\"fullscreen\" : false , \"show_border\" : true } , "
            "\"list\" : [ 1 , 2.5 , -3e2 , null , true , \"x\\u4e2d\\u6587\" ] }\n";
        const bool ok = lag::json::parse(text, v, &err);
        report(ok, "解析带空白的 JSON" + (ok ? std::string() : ("  错误：" + err)));
        if (ok) {
            report(v.get("mode1").asInt() == 3, "mode1 == 3");
            report(v.get("mode2").asInt() == 40, "mode2 == 40");
            report(v.get("settings").get("fullscreen").asBool(true) == false,
                   "settings.fullscreen == false");
            report(v.get("settings").get("show_border").asBool() == true,
                   "settings.show_border == true");
            report(v.get("list").size() == 6, "list 有 6 个元素");
            report(v.get("list").at(1).asDouble() == 2.5, "list[1] == 2.5");
            report(v.get("list").at(2).asDouble() == -300.0, "list[2] == -300");
            report(v.get("list").at(3).isNull(), "list[3] == null");
            report(v.get("list").at(4).asBool() == true, "list[4] == true");
            report(v.get("list").at(5).asString() == std::string(u8"x中文"),
                   "list[5] == \"x中文\"（\\uXXXX -> UTF-8）");
            report(v.get("nope").isNull(), "不存在的键返回 null");
            report(v.at(99).isNull(), "越界的下标返回 null");
        }
    }

    // (2) 代理对与各种转义
    {
        Value v;
        std::string err;
        // \uD83D\uDE00 是 U+1F600，UTF-8 为 F0 9F 98 80
        const std::string text =
            "[\"\\uD83D\\uDE00\", \"\\/\\\\\\\"\\b\\f\\n\\r\\t\", -0.5, 1E+2, 0]";
        const bool ok = lag::json::parse(text, v, &err);
        report(ok, "解析代理对与全部转义" + (ok ? std::string() : ("  错误：" + err)));
        if (ok) {
            report(v.at(0).asString() == std::string("\xF0\x9F\x98\x80"),
                   "代理对合并为 U+1F600 的 UTF-8");
            report(v.at(1).asString() == std::string("/\\\"\b\f\n\r\t"),
                   "字符串转义全部还原");
            report(v.at(2).asDouble() == -0.5, "-0.5");
            report(v.at(3).asDouble() == 100.0, "1E+2 == 100");
            report(v.at(4).asInt() == 0, "0");
        }
    }

    // (3) 重复键：值取最后一个、位置保留第一个
    {
        Value v;
        std::string err;
        const bool ok = lag::json::parse("{\"a\": 1, \"b\": 2, \"a\": 3}", v, &err);
        report(ok, "解析重复键" + (ok ? std::string() : ("  错误：" + err)));
        if (ok) {
            report(v.get("a").asInt() == 3, "重复键取值取最后一个 (a == 3)");
            report(v.size() == 2 && v.members()[0].first == "a" &&
                       v.members()[1].first == "b",
                   "重复键保留第一次插入的位置，遍历顺序是 a, b");
        }
    }

    // (4) 错误必须被检出，并且带上字节偏移
    {
        const char* bad[] = {
            "{\"a\": 1",          // 没有收尾
            "[1, 2",              // 数组没有收尾
            "{\"a\" 1}",          // 缺冒号
            "tru",                // 字面量写了一半
            "01",                 // 前导零
            "1.",                 // 小数点后没有数字
            "\"abc",              // 字符串没有收尾
            "[1, ]",              // 尾随逗号
            "{\"a\": 1} extra",   // 结尾多余内容
            "\"\\uD8\"",          // \u 转义不完整
        };
        for (std::size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
            Value v;
            std::string err;
            const bool ok = lag::json::parse(bad[i], v, &err);
            const bool hasOffset = err.find("字节偏移") != std::string::npos;
            report(!ok && hasOffset,
                   std::string("非法输入被拒绝：") + bad[i] + "  -> " + err);
        }
    }

    // (5) 往返：Python 的输出 -> parse -> dump，必须与原文逐字节相同
    for (std::size_t i = 0; i < compact.size(); ++i) {
        Value v;
        std::string err;
        const bool ok = lag::json::parse(compact[i].second, v, &err);
        if (!ok) {
            report(false, "往返解析失败：" + compact[i].first + "  错误：" + err);
            continue;
        }
        report(v.dump() == compact[i].second,
               "往返（紧凑）逐字节一致：" + compact[i].first);
        if (v.dump() != compact[i].second) {
            std::cout << "        期望：" << visible(compact[i].second) << "\n"
                      << "        实际：" << visible(v.dump()) << "\n";
        }
    }
    for (std::size_t i = 0; i < pretty.size(); ++i) {
        Value v;
        std::string err;
        const bool ok = lag::json::parse(pretty[i].second, v, &err);
        if (!ok) {
            report(false, "往返解析失败：" + pretty[i].first + "  错误：" + err);
            continue;
        }
        // 缩进宽度从标签里恢复（标签形如 "indent_4" 或 "escapes:2"）
        int indent = 2;
        const std::size_t colon = pretty[i].first.find(':');
        if (colon != std::string::npos) {
            indent = std::atoi(pretty[i].first.c_str() + colon + 1);
        }
        report(v.dumpIndented(indent) == pretty[i].second,
               "往返（缩进 " + std::to_string(indent) + "）逐字节一致：" + pretty[i].first);
        if (v.dumpIndented(indent) != pretty[i].second) {
            std::cout << "        期望：" << visible(pretty[i].second) << "\n"
                      << "        实际：" << visible(v.dumpIndented(indent)) << "\n";
        }
    }
}

}  // namespace

int main() {
    const std::string outDir = "cpp/build/out";
    std::remove((outDir + "/cpp_dump.txt").c_str());

    std::ofstream out(outDir + "/cpp_dump.txt", std::ios::binary);
    if (!out) {
        std::cerr << "无法写入 " << outDir << "/cpp_dump.txt（请在仓库根目录运行）\n";
        return 2;
    }

    const std::vector<Case> cases = buildCases();

    std::vector<std::pair<std::string, std::string>> compact;
    std::vector<std::pair<std::string, std::string>> pretty;

    std::cout << "== 输出对照用例 ==\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        const Case& c = cases[i];
        const std::string oneLine = c.value.dump();
        const std::string indented = c.value.dumpIndented(c.indent);
        const std::string prettyLabel =
            c.label + ":" + std::to_string(c.indent);

        out << "### " << c.label << "\n" << oneLine << "\n";
        out << "### " << prettyLabel << "\n" << indented << "\n";

        compact.push_back(std::make_pair(c.label, oneLine));
        pretty.push_back(std::make_pair(prettyLabel, indented));

        // 结尾不能有多余换行
        report(oneLine.empty() || oneLine[oneLine.size() - 1] != '\n',
               c.label + "：紧凑输出结尾无换行");
        // 整体也不能带结尾换行（Python 的 json.dumps 不写换行）
        report(indented.empty() || indented[indented.size() - 1] != '\n',
               c.label + "：缩进输出结尾无换行");
        // 逐行检查：不能有任何行尾空格（Python 的 json 不会产生）
        {
            bool trailingSpace = false;
            std::istringstream stream(indented);
            std::string line;
            while (std::getline(stream, line)) {
                if (!line.empty() && (line[line.size() - 1] == ' ' ||
                                      line[line.size() - 1] == '\t')) {
                    trailingSpace = true;
                }
            }
            report(!trailingSpace, c.label + "：缩进输出没有行尾空格");
        }
    }
    out.close();

    checkParsing(compact, pretty);

    // ---- 任务书里逐字给出的期望输出，直接硬编码比对 --------------------------
    // 与 Python 的对照是主力手段，但任务书原文给的这两段是「验收标准」，
    // 值得再单独钉一遍：万一 Python 对照脚本本身写错了，这里还能拦住。
    std::cout << "\n== 任务书原文示例 ==\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        if (cases[i].label == "spec_example") {
            const std::string expected =
                "[\n"
                "  {\n"
                "    \"name\": \"\xe6\xb5\x8b\xe8\xaf\x95\",\n"
                "    \"rows\": 1,\n"
                "    \"cols\": 2,\n"
                "    \"matrix\": [\n"
                "      [\n"
                "        \"1\",\n"
                "        \"2\"\n"
                "      ]\n"
                "    ]\n"
                "  }\n"
                "]";
            const std::string actual = cases[i].value.dumpIndented(2);
            report(actual == expected, "indent=2 时与任务书示例逐字节一致");
            if (actual != expected) {
                std::cout << "        期望：" << visible(expected) << "\n"
                          << "        实际：" << visible(actual) << "\n";
            }
            // 同一份数据的紧凑形式（注意中文在紧凑模式下是 \uXXXX）
            const std::string expectedCompact =
                "[{\"name\": \"\\u6d4b\\u8bd5\", \"rows\": 1, \"cols\": 2, "
                "\"matrix\": [[\"1\", \"2\"]]}]";
            report(cases[i].value.dump() == expectedCompact,
                   "dump() 时与任务书规则逐字节一致（中文转 \\uXXXX）");
            if (cases[i].value.dump() != expectedCompact) {
                std::cout << "        期望：" << visible(expectedCompact) << "\n"
                          << "        实际：" << visible(cases[i].value.dump()) << "\n";
            }
        }
    }

    std::cout << "\n共 " << g_checks << " 项检查，失败 " << g_failures << " 项。\n";
    std::cout << "C++ 输出已写入 " << outDir << "/cpp_dump.txt\n";
    return g_failures == 0 ? 0 : 1;
}
