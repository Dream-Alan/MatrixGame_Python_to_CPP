// =============================================================================
//  test_json_roundtrip.cpp —— 真实存档的读写小工具（供 Python 脚本驱动）
// -----------------------------------------------------------------------------
//  用法：test_json_roundtrip.exe <game_progress.json 路径>
//
//  行为（模拟 C++ 版真正要做的存档读写）：
//      1) 读入文件（UTF-8，可能带 BOM，可能带 Windows 的 CRLF）；
//      2) 用 lag::json::parse 解析，取出 mode1 / mode2；
//      3) 两个值各加一；
//      4) 用 Value::dump() 写回文件（与 Python 的 json.dump(obj, f) 逐字节一致）。
//
//  配套的 cpp/tests/roundtrip_progress.py 会先用真 Python 的 json.dump 造出
//  存档，再调用本工具，最后检查「C++ 写回的字节 == Python 写同样数据的字节」。
//  这是整个模块最实际的一条验收线：两个版本必须能无缝共用同一个存档文件。
//
//  编译（MinGW-w64 g++，一整行）：
//      g++ -std=c++17 -Wall -Wextra -Icpp/include -o cpp/build/test_json_roundtrip.exe cpp/tests/test_json_roundtrip.cpp cpp/src/json.cpp -static
// =============================================================================
#include "json.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

bool readWholeFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

bool writeWholeFile(const std::string& path, const std::string& text) {
    // 二进制模式：JSON 的换行由 json 模块决定，这里不能再让 Windows 做 CRLF
    // 翻译，否则写出来的字节就和 Python 的 json.dump 不一样了。
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return static_cast<bool>(out);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "用法：test_json_roundtrip.exe <game_progress.json>\n";
        return 2;
    }
    const std::string path = argv[1];

    std::string text;
    if (!readWholeFile(path, text)) {
        std::cerr << "读不到文件：" << path << "\n";
        return 2;
    }
    std::cout << "C++ 读到的存档（" << text.size() << " 字节）：";

    lag::json::Value root;
    std::string error;
    if (!lag::json::parse(text, root, &error)) {
        std::cerr << "解析失败：" << error << "\n";
        return 2;
    }
    if (!root.isObject()) {
        std::cerr << "存档不是一个 JSON 对象\n";
        return 2;
    }

    const long long mode1 = root.get("mode1").asInt(1) + 1;
    const long long mode2 = root.get("mode2").asInt(31) + 1;
    std::cout << "mode1=" << root.get("mode1").asInt() << " mode2="
              << root.get("mode2").asInt() << " -> 各加一\n";

    lag::json::Value out = lag::json::Value::object();
    out.set("mode1", lag::json::Value(mode1));
    out.set("mode2", lag::json::Value(mode2));

    const std::string dumped = out.dump();
    if (!writeWholeFile(path, dumped)) {
        std::cerr << "写不进去：" << path << "\n";
        return 2;
    }
    std::cout << "C++ 写回：" << dumped << "\n";
    return 0;
}
