// =============================================================================
//  test_json_fuzz.cpp —— 随机语料的「解析 + 重新序列化」往返测试
// -----------------------------------------------------------------------------
//  为什么还要一个 fuzz 测试：
//  test_json.cpp 里的用例都是人手挑的，人手挑就会漏掉自己没想到的组合
//  （例如「键里有控制字符、值又是空的嵌套数组」这种）。这里让 Python 用
//  固定种子随机生成几百条 JSON，C++ 逐条：
//      1) parse() 读进来；             —— 验证解析器能吃掉 Python 生成的一切
//      2) dump() 必须与原文逐字节相同；—— 验证紧凑序列化
//      3) dumpIndented(0/1/2/4) 必须与 Python 用相同参数生成的文本逐字节相同
//  一旦不一致，程序会打印出具体是哪一条、哪个缩进宽度、差在哪几个字节。
//
//  前置：先运行 python cpp/tests/gen_fuzz_json.py 生成语料文件。
//  编译（MinGW-w64 g++，一整行）：
//      g++ -std=c++17 -Wall -Wextra -Icpp/include -o cpp/build/test_json_fuzz.exe cpp/tests/test_json_fuzz.cpp cpp/src/json.cpp -static
//  运行（工作目录必须是仓库根）：
//      cpp\build\test_json_fuzz.exe
// =============================================================================
#include "json.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

const int kIndents[] = {0, 1, 2, 4};
const std::size_t kIndentCount = sizeof(kIndents) / sizeof(kIndents[0]);

std::string visible(const std::string& text, std::size_t limit = 160) {
    std::string out;
    for (std::size_t i = 0; i < text.size() && out.size() < limit; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20 || c >= 0x80) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\x%02x", c);
                    out += buffer;
                } else {
                    out += static_cast<char>(c);
                }
                break;
        }
    }
    if (text.size() > limit) out += "...";
    return out;
}

// 找出第一处不同的偏移，用来给出可定位的错误信息
std::size_t firstDifference(const std::string& a, const std::string& b) {
    const std::size_t limit = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < limit; ++i) {
        if (a[i] != b[i]) return i;
    }
    return limit;
}

bool readWholeFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

// 按单个分隔字符切分（分隔符不会出现在 JSON 文本里）
std::vector<std::string> splitBy(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::string current;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == separator) {
            parts.push_back(current);
            current.clear();
        } else {
            current += text[i];
        }
    }
    if (!current.empty()) parts.push_back(current);
    return parts;
}

}  // namespace

int main(int argc, char** argv) {
    // --dump 模式：只把 C++ 的序列化结果按「期望文件」的格式写出去，
    // 交给 python cpp/tests/diagnose_fuzz_diff.py 做语义级差异分析。
    const bool dumpMode = (argc > 1 && std::string(argv[1]) == "--dump");

    const std::string fuzzPath = "cpp/build/out/fuzz.jsonl";
    const std::string expectPath = "cpp/build/out/fuzz_expect.jsonl";
    const std::string cppOutPath = "cpp/build/out/cpp_fuzz_out.jsonl";

    std::string fuzzText;
    std::string expectText;
    if (!readWholeFile(fuzzPath, fuzzText) || !readWholeFile(expectPath, expectText)) {
        std::cerr << "读不到语料文件，请先运行：\n"
                  << "    python cpp/tests/gen_fuzz_json.py 300\n";
        return 2;
    }

    std::vector<std::string> inputLines;
    {
        std::istringstream stream(fuzzText);
        std::string line;
        while (std::getline(stream, line)) {
            if (!line.empty()) inputLines.push_back(line);
        }
    }
    // 期望文件以 \x1e 开头，splitBy 会产生一个空的首段，去掉它
    std::vector<std::string> records = splitBy(expectText, '\x1e');
    if (!records.empty() && records[0].empty()) records.erase(records.begin());

    if (inputLines.size() != records.size()) {
        std::cerr << "语料与期望条数不一致：" << inputLines.size()
                  << " vs " << records.size() << "\n";
        return 2;
    }

    int failures = 0;
    int checks = 0;

    std::ofstream dumpFile;
    if (dumpMode) {
        dumpFile.open(cppOutPath, std::ios::binary);
        if (!dumpFile) {
            std::cerr << "无法写入 " << cppOutPath << "\n";
            return 2;
        }
    }

    for (std::size_t i = 0; i < records.size(); ++i) {
        const std::string& line = inputLines[i];
        const std::vector<std::string> expected = splitBy(records[i], '\x1f');
        if (expected.size() != kIndentCount) {
            std::cerr << "第 " << i << " 条期望值格式不对\n";
            ++failures;
            continue;
        }

        lag::json::Value value;
        std::string error;
        if (!lag::json::parse(line, value, &error)) {
            ++failures;
            std::cout << "[FAIL] #" << i << " 解析失败：" << error << "\n"
                      << "       输入：" << visible(line) << "\n";
            continue;
        }

        const std::string compact = value.dump();

        if (dumpMode) {
            dumpFile << '\x1e' << compact;
            for (std::size_t k = 0; k < kIndentCount; ++k) {
                dumpFile << '\x1f' << value.dumpIndented(kIndents[k]);
            }
            continue;
        }

        // 1) 紧凑往返必须与原文逐字节相同
        ++checks;
        if (compact != line) {
            const std::size_t at = firstDifference(compact, line);
            ++failures;
            std::cout << "[FAIL] #" << i << " dump() 与原文不一致，首个差异在字节 "
                      << at << "\n"
                      << "       原文：" << visible(line) << "\n"
                      << "       实际：" << visible(compact) << "\n";
        }

        // 2) 各缩进宽度必须与 Python 的 ensure_ascii=False 输出逐字节相同
        for (std::size_t k = 0; k < kIndentCount; ++k) {
            ++checks;
            const std::string pretty = value.dumpIndented(kIndents[k]);
            if (pretty != expected[k]) {
                if (failures < 20) {
                    const std::size_t at = firstDifference(pretty, expected[k]);
                    std::cout << "[FAIL] #" << i << " dumpIndented(" << kIndents[k]
                              << ") 不一致，首个差异在字节 " << at << "\n"
                              << "       Python：" << visible(expected[k]) << "\n"
                              << "       C++   ：" << visible(pretty) << "\n";
                }
                ++failures;
            }
        }
    }

    std::cout << "\n随机语料往返测试：共 " << checks << " 项检查，失败 "
              << failures << " 项（用例 " << records.size() << " 条）。\n";
    if (failures > 0) {
        std::cout << "（只打印了前 20 处差异；完整语义差异分析请运行"
                     " python cpp/tests/diagnose_fuzz_diff.py）\n";
    }
    return failures == 0 ? 0 : 1;
}
