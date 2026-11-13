// =============================================================================
//  json.cpp —— 与 Python json 模块逐字节一致的 JSON 读写实现
// -----------------------------------------------------------------------------
//  本文件的核心目标只有一句话：**同样的数据，C++ 版写出的字节必须和 Python 版
//  一模一样**。原程序（Python/tkinter）用 json.dump 保存进度与矩阵，只要有一
//  个空格不同，两边就会互相认为「文件被改坏了」，共用数据文件的意义随之消失。
//
//  因此这里不是「实现一个 JSON 库」，而是「复刻 CPython json 编码器的那几条规则」：
//
//  规则 1（紧凑模式，json.dump(obj, f) 的默认参数）：
//      indent=None -> 元素间用 ", "、键值间用 ": "，整个文档一行，结尾无换行。
//      {"a": 1, "b": [1, 2]} -> {"a": 1, "b": [1, 2]}
//      同时 ensure_ascii 默认为 True，所以非 ASCII 字符（中文）必须写成
//      \uXXXX。这一点很容易漏：中文在缩进模式下是原样输出的，两种模式的
//      转义规则并不一样，必须分别复刻。
//
//  规则 2（缩进模式，json.dump(obj, f, ensure_ascii=False, indent=n)）：
//      - 容器为空 -> [] 或 {}，不换行、不缩进；
//      - 非空容器的 "[" / "{" 留在当前行，随后换行；
//      - 每个元素单独占一行，行首是 (depth+1)*n 个空格；
//      - 元素之间用 ",\n" 连接（逗号在行尾，不是行首）；
//      - 收尾的 "]" / "}" 单独一行，缩进与开始的那一行对齐；
//      - 键值分隔符仍然是 ": "；
//      - 任何一行都没有行尾空格；整个文档结尾也没有换行符。
//      [
//        {
//          "name": "测试"
//        }
//      ]
//
//  规则 3（字符串转义）：
//      只转义 \" \\ \b \f \n \r \t 以及 0x00~0x1F 的 \uXXXX；
//      再按 ensure_ascii 决定 >=0x80 的字符是原样写出还是写成 \uXXXX。
//
//  规则 4（整数与浮点）：
//      Python 里 3 是 int、3.0 是 float，输出分别是 "3" 和 "3.0"。
//      本项目的数值全部来自 int，为稳妥起见这里遵循任务约定：
//      「由 long long 构造，或 double 恰好是整数值，都按整数输出」，
//      其余情况再用最短往返（round-trip）表示法输出，避免出现 3.0000000000000004
//      这种在 Windows 上尤其容易踩到的精度噪声。
// =============================================================================
#include "json.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace lag {
namespace json {

namespace {

// -----------------------------------------------------------------------------
//  共享的空值 / 空串：get()、at()、asString() 在查不到东西时要返回引用，
//  又不能让调用方拿到野引用，于是返回这两个函数级静态对象。
//  C++11 起函数内静态变量的初始化是线程安全的，这里也顺便避免全局构造顺序问题。
// -----------------------------------------------------------------------------
const Value& nullValue() {
    static const Value value;      // 默认构造即为 null
    return value;
}

const std::string& emptyString() {
    static const std::string value;
    return value;
}

// -----------------------------------------------------------------------------
//  UTF-8 解码（只在需要转义或需要看码点的地方用）
// -----------------------------------------------------------------------------
// 字符串转义与 ensure_ascii 都需要知道「一个字符」的码点，所以这里实现一个
// 严格的 UTF-8 解码器：非法序列返回 false，由调用方决定是忽略还是报错。
bool decodeUtf8(const std::string& s, std::size_t& i, unsigned& codePoint) {
    const std::size_t size = s.size();
    const unsigned char c0 = static_cast<unsigned char>(s[i]);

    if (c0 < 0x80) {
        codePoint = c0;
        ++i;
        return true;
    }

    int extra = 0;
    unsigned value = 0;
    unsigned lowest = 0;                 // 当前长度的最短编码，用来拒绝过长编码
    if ((c0 & 0xE0) == 0xC0) {
        extra = 1; value = c0 & 0x1Fu; lowest = 0x80;
    } else if ((c0 & 0xF0) == 0xE0) {
        extra = 2; value = c0 & 0x0Fu; lowest = 0x800;
    } else if ((c0 & 0xF8) == 0xF0) {
        extra = 3; value = c0 & 0x07u; lowest = 0x10000;
    } else {
        return false;                    // 0x80~0xBF 的孤立续字节，或 0xF8 以上
    }

    if (i + static_cast<std::size_t>(extra) >= size) return false;   // 序列被截断
    for (int k = 1; k <= extra; ++k) {
        const unsigned char cc = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
        if ((cc & 0xC0) != 0x80) return false;
        value = (value << 6) | (cc & 0x3Fu);
    }
    // 拒绝过长编码、UTF-16 代理区、超出 U+10FFFF 的值（RFC 3629 的合法性要求）
    if (value < lowest || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) {
        return false;
    }
    i += static_cast<std::size_t>(extra) + 1;
    codePoint = value;
    return true;
}

// -----------------------------------------------------------------------------
//  字符串转义
// -----------------------------------------------------------------------------
// asciiOnly 就是 Python 的 ensure_ascii：
//   true  -> 非 ASCII 写成 \uXXXX（代理对拆成两个 \uXXXX），紧凑模式用；
//   false -> 非 ASCII 原样输出 UTF-8，缩进模式用（原程序写矩阵文件时就是这么调的）。
void escapeString(const std::string& src, bool asciiOnly, std::string& out) {
    static const char* kHex = "0123456789abcdef";   // Python 用的小写十六进制

    out += '"';
    std::size_t i = 0;
    while (i < src.size()) {
        const unsigned char c = static_cast<unsigned char>(src[i]);

        if (c >= 0x20 && c < 0x80) {
            // 绝大多数字符走这条最快的路
            switch (c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                default:   out += static_cast<char>(c); break;
            }
            ++i;
            continue;
        }

        if (c < 0x20) {
            switch (c) {
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    // 其余控制字符一律 \u00XX，与 Python 的 ESCAPE_ASCII 表一致
                    out += "\\u00";
                    out += kHex[(c >> 4) & 0x0F];
                    out += kHex[c & 0x0F];
                    break;
            }
            ++i;
            continue;
        }

        // c >= 0x80：先尝试按 UTF-8 解码出码点
        unsigned codePoint = 0;
        std::size_t next = i;
        if (decodeUtf8(src, next, codePoint)) {
            if (!asciiOnly) {
                out.append(src, i, next - i);       // ensure_ascii=False：原样保留
            } else if (codePoint <= 0xFFFF) {
                out += "\\u";
                for (int shift = 12; shift >= 0; shift -= 4) {
                    out += kHex[(codePoint >> shift) & 0x0F];
                }
            } else {
                // 超出 BMP 的码点拆成 UTF-16 代理对，例如 U+1F600 -> \ud83d\ude00
                const unsigned v = codePoint - 0x10000;
                const unsigned high = 0xD800 + (v >> 10);
                const unsigned low = 0xDC00 + (v & 0x3FF);
                out += "\\u";
                for (int shift = 12; shift >= 0; shift -= 4) out += kHex[(high >> shift) & 0x0F];
                out += "\\u";
                for (int shift = 12; shift >= 0; shift -= 4) out += kHex[(low >> shift) & 0x0F];
            }
            i = next;
            continue;
        }

        // 非法 UTF-8：直接按字节走 \u00XX，保证输出永远是合法 JSON
        // （Python 遇到这种情况会抛 UnicodeDecodeError，但 C++ 这边更希望
        //   「至少能存下数据」，而不是因为一个坏字节丢掉整个存档）。
        out += "\\u00";
        out += kHex[(c >> 4) & 0x0F];
        out += kHex[c & 0x0F];
        ++i;
    }
    out += '"';
}

// -----------------------------------------------------------------------------
//  数字格式化
// -----------------------------------------------------------------------------
// 整数值直接走这里，保证 "3" 而不是 "3.0"
void formatInteger(long long value, std::string& out) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%lld", value);
    out += buffer;
}

// 判断一个 double 是不是「能安全转成 long long 的整数值」。
// 上界用 2^63 = 9223372036854775808.0 而不是 9e18：long long 的最大值是
// 2^63-1，它转成 double 就正好是 2^63，用 d <= (double)max 判断会漏掉这一格，
// 于是 long_max 会被写成 9.223372036854776e+18，与 Python 的
// 9223372036854775807 不一致（这个坑是逐字节对照测出来的）。
// 用 d < 2^63 可以保证强转一定落在 long long 的可表示范围内，不触发 UB。
bool fitsInLongLong(double d) {
    return std::isfinite(d) && d == std::floor(d) && d < 9223372036854775808.0;
}

// 浮点：先按「整数」判定，再退到最短往返表示
void formatDouble(double value, std::string& out) {
    // 1) 恰好是整数 -> 按整数写（任务的约定：整数值不出现小数点）
    if (fitsInLongLong(value)) {
        formatInteger(static_cast<long long>(value), out);
        return;
    }

    // 2) 非有限值：JSON 没有 inf/nan，Python 会写 Infinity/NaN。
    //    本项目不会产生这种值，写成 null 至少保证输出仍是合法 JSON。
    if (!std::isfinite(value)) {
        out += "null";
        return;
    }

    // 3) 最短往返：从 1 位有效数字开始试，第一个能原样读回来的精度就是最短表示。
    //    17 位十进制有效数字一定可以唯一确定一个 double，所以循环一定会命中。
    char buffer[64];
    for (int precision = 1; precision <= 17; ++precision) {
        std::snprintf(buffer, sizeof(buffer), "%.*g", precision, value);
        if (std::strtod(buffer, nullptr) == value) {
            out += buffer;
            return;
        }
    }

    // 理论上到不了这里，保底输出一个不会丢精度的形式
    std::snprintf(buffer, sizeof(buffer), "%.17g", value);
    out += buffer;
}

}  // namespace

// -----------------------------------------------------------------------------
//  紧凑输出（单行）
// -----------------------------------------------------------------------------
// 注意：这个函数虽然只在 json.cpp 内部使用，但不能放进匿名命名空间 ——
// 它需要访问 Value 的私有 isReal()，而头文件里声明友元时必须写出一个
// 属于 lag::json 的、可被引用的名字（匿名命名空间的实体做不到）。
void dumpCompact(const Value& value, std::string& out) {
    switch (value.type()) {
        case Type::Null:
            out += "null";
            break;
        case Type::Bool:
            out += value.asBool() ? "true" : "false";
            break;
        case Type::Number: {
            // 关键：整数不能绕道 double。
            // 9223372036854775807 转成 double 会变成 9223372036854775808，
            // 再「按整数输出」就会溢出判断，最后写成 9.223372036854776e+18，
            // 与 Python 的 9223372036854775807 不一致。
            if (value.isReal()) {
                formatDouble(value.asDouble(), out);
            } else {
                formatInteger(value.asInt(), out);
            }
            break;
        }
        case Type::String:
            // 紧凑模式 = json.dump 的默认参数，ensure_ascii=True：中文写成 \uXXXX
            escapeString(value.asString(), true, out);
            break;
        case Type::Array: {
            out += '[';
            for (std::size_t i = 0; i < value.size(); ++i) {
                if (i != 0) out += ", ";
                dumpCompact(value.at(i), out);
            }
            out += ']';
            break;
        }
        case Type::Object: {
            out += '{';
            const std::vector<std::pair<std::string, Value>>& items = value.members();
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (i != 0) out += ", ";
                escapeString(items[i].first, true, out);
                out += ": ";
                dumpCompact(items[i].second, out);
            }
            out += '}';
            break;
        }
    }
}

// -----------------------------------------------------------------------------
//  缩进输出
// -----------------------------------------------------------------------------
namespace {

// 缩进模式（ensure_ascii=False）下的标量输出。
// 标量的文本形式与紧凑模式一样，唯一的区别在字符串：这里不把中文转成
// \uXXXX，而是原样输出 UTF-8。所以不能直接复用 dumpCompact。
void dumpScalarPretty(const Value& value, std::string& out) {
    if (value.isString()) {
        escapeString(value.asString(), false, out);
        return;
    }
    dumpCompact(value, out);
}

void appendNewlineIndent(std::string& out, int depth, int indent) {
    out += '\n';
    // CPython 的 _make_iterencode 里是这样算缩进的：
    //     newline_indent = '\n' + indent * level   (indent 为 None 时是 '')
    //     if not newline_indent: newline_indent = '\n'
    // 也就是说 indent=0 时缩进串整体为空，于是只剩下 '\n'，**不会补空格**。
    // 如果这里照旧补 0 个空格，indent=0 时就会写出 "\n" + 若干空格的行尾空白，
    // 与 Python 的输出产生差异（而且是那种最难查的「看不见的差异」）。
    if (indent > 0) {
        out.append(static_cast<std::size_t>(depth) * static_cast<std::size_t>(indent), ' ');
    }
}

void dumpPretty(const Value& value, int indent, int depth, std::string& out) {
    switch (value.type()) {
        case Type::Array: {
            if (value.size() == 0) {          // 空数组 -> []，不换行
                out += "[]";
                break;
            }
            out += '[';
            for (std::size_t i = 0; i < value.size(); ++i) {
                if (i != 0) out += ',';
                appendNewlineIndent(out, depth + 1, indent);
                dumpPretty(value.at(i), indent, depth + 1, out);
            }
            appendNewlineIndent(out, depth, indent);
            out += ']';
            break;
        }
        case Type::Object: {
            const std::vector<std::pair<std::string, Value>>& items = value.members();
            if (items.empty()) {              // 空对象 -> {}，不换行
                out += "{}";
                break;
            }
            out += '{';
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (i != 0) out += ',';
                appendNewlineIndent(out, depth + 1, indent);
                // 缩进模式 = json.dump(..., ensure_ascii=False)：中文原样输出
                escapeString(items[i].first, false, out);
                out += ": ";
                dumpPretty(items[i].second, indent, depth + 1, out);
            }
            appendNewlineIndent(out, depth, indent);
            out += '}';
            break;
        }
        default:
            // 标量在两种模式下的差别只有字符串转义，交给 dumpScalarPretty
            dumpScalarPretty(value, out);
            break;
    }
}

}  // namespace

// =============================================================================
//  Value —— 构造与查询
// =============================================================================
Value::Value() = default;

Value::Value(bool b) : type_(Type::Bool), bool_(b) {}

Value::Value(long long i) : type_(Type::Number), int_(i), double_(static_cast<double>(i)) {}

Value::Value(double d) : type_(Type::Number), isReal_(true), double_(d) {
    // 允许 asInt() 直接拿到整数值，避免调用方到处做转换
    int_ = fitsInLongLong(d) ? static_cast<long long>(d) : 0;
}

Value::Value(const std::string& s) : type_(Type::String), str_(s) {}

Value::Value(const char* s) : type_(Type::String), str_(s ? s : "") {}

Value Value::array() {
    Value v;
    v.type_ = Type::Array;
    v.array_ = std::make_shared<std::vector<Value>>();
    return v;
}

Value Value::object() {
    Value v;
    v.type_ = Type::Object;
    v.object_ = std::make_shared<std::vector<std::pair<std::string, Value>>>();
    return v;
}

Type Value::type() const { return type_; }

bool Value::isNull()   const { return type_ == Type::Null; }
bool Value::isBool()   const { return type_ == Type::Bool; }
bool Value::isNumber() const { return type_ == Type::Number; }
bool Value::isString() const { return type_ == Type::String; }
bool Value::isArray()  const { return type_ == Type::Array; }
bool Value::isObject() const { return type_ == Type::Object; }

bool Value::asBool(bool fallback) const {
    if (type_ == Type::Bool) return bool_;
    if (type_ == Type::Number) return int_ != 0 || double_ != 0.0;
    return fallback;
}

long long Value::asInt(long long fallback) const {
    switch (type_) {
        case Type::Number: return int_;
        case Type::Bool:   return bool_ ? 1 : 0;
        // 只有字符串可能存的是数字文本，这里刻意不做隐式转换：
        // 原程序的存档里 mode1 是纯数字，转换只会掩盖数据错误。调用方若需要
        // 容错（例如 {"mode1": "3"}），应当自己用 strtoll 处理。
        default:           return fallback;
    }
}

double Value::asDouble(double fallback) const {
    if (type_ == Type::Number) return isReal_ ? double_ : static_cast<double>(int_);
    if (type_ == Type::Bool)   return bool_ ? 1.0 : 0.0;
    return fallback;
}

bool Value::isReal() const { return type_ == Type::Number && isReal_; }

const std::string& Value::asString() const {
    return type_ == Type::String ? str_ : emptyString();
}

void Value::push_back(const Value& v) {
    if (type_ != Type::Array) {
        // 宽容处理：对非数组调用 push_back 说明调用方逻辑有问题，但直接抛异常
        // 会让整个 GUI 崩掉。这里把 null 隐式升级成数组（和 JS 的行为一致），
        // 其余类型直接忽略，保证主流程不中断。
        if (type_ != Type::Null) return;
        type_ = Type::Array;
        array_ = std::make_shared<std::vector<Value>>();
    }
    array_->push_back(v);
}

std::size_t Value::size() const {
    if (type_ == Type::Array)  return array_ ? array_->size() : 0;
    if (type_ == Type::Object) return object_ ? object_->size() : 0;
    return 0;
}

const Value& Value::at(std::size_t index) const {
    if (type_ != Type::Array || !array_ || index >= array_->size()) return nullValue();
    return (*array_)[index];
}

void Value::set(const std::string& key, const Value& v) {
    if (type_ != Type::Object) {
        if (type_ != Type::Null) return;
        type_ = Type::Object;
        object_ = std::make_shared<std::vector<std::pair<std::string, Value>>>();
    }
    for (std::size_t i = 0; i < object_->size(); ++i) {
        if ((*object_)[i].first == key) {
            // 重复键：覆盖值，但保留第一次插入的位置。
            // Python 的 dict 就是这个语义，保持它可以让存档的键顺序稳定，
            // 从而保证「读进来再写出去」与原文逐字节相同。
            (*object_)[i].second = v;
            return;
        }
    }
    object_->push_back(std::make_pair(key, v));
}

bool Value::has(const std::string& key) const {
    if (type_ != Type::Object || !object_) return false;
    for (std::size_t i = 0; i < object_->size(); ++i) {
        if ((*object_)[i].first == key) return true;
    }
    return false;
}

const Value& Value::get(const std::string& key) const {
    if (type_ != Type::Object || !object_) return nullValue();
    for (std::size_t i = 0; i < object_->size(); ++i) {
        if ((*object_)[i].first == key) return (*object_)[i].second;
    }
    return nullValue();
}

const std::vector<std::pair<std::string, Value>>& Value::members() const {
    static const std::vector<std::pair<std::string, Value>> kEmpty;
    if (type_ != Type::Object || !object_) return kEmpty;
    return *object_;
}

// =============================================================================
//  Value —— 序列化
// =============================================================================
std::string Value::dump() const {
    std::string out;
    dumpCompact(*this, out);
    return out;
}

std::string Value::dumpIndented(int indent) const {
    // 负数缩进会被 appendNewlineIndent 当成 0，这里显式夹一下更直观
    if (indent < 0) indent = 0;
    std::string out;
    dumpPretty(*this, indent, 0, out);
    return out;
}

// =============================================================================
//  解析器
// =============================================================================
//  说明：解析器状态全部放在这个只在本文件可见的结构体里。它不碰 Value 的私有
//  成员，而是完全通过公开接口（Value::array / push_back / set）构造结果 ——
//  少一个 friend，就少一处将来可能被绕过的封装口子。
struct Parser {
    const std::string& text;
    std::size_t pos = 0;

    explicit Parser(const std::string& t) : text(t) {}

    // 抛出即代表语法错误，parse() 会捕获并翻译成「错误信息 + 字节偏移」
    [[noreturn]] void fail(const std::string& reason) const {
        throw std::runtime_error(reason);
    }

    void skipWhitespace() {
        // JSON 允许的空白只有这四个字符，不能用 isspace（它会放过 \v 等）
        while (pos < text.size()) {
            const char c = text[pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos;
            } else {
                break;
            }
        }
    }

    char peek() const { return pos < text.size() ? text[pos] : '\0'; }

    bool literal(const char* word) {
        const std::size_t len = std::strlen(word);
        if (text.compare(pos, len, word) != 0) return false;
        pos += len;
        return true;
    }

    static int hexDigit(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    unsigned readHex4() {
        if (pos + 4 > text.size()) fail("字符串中的 \\u 转义不完整");
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            const int digit = hexDigit(text[pos + static_cast<std::size_t>(i)]);
            if (digit < 0) fail("字符串中的 \\u 转义包含非法十六进制字符");
            value = (value << 4) | static_cast<unsigned>(digit);
        }
        pos += 4;
        return value;
    }

    static void appendUtf8(unsigned codePoint, std::string& out) {
        if (codePoint < 0x80) {
            out += static_cast<char>(codePoint);
        } else if (codePoint < 0x800) {
            out += static_cast<char>(0xC0 | (codePoint >> 6));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        } else if (codePoint < 0x10000) {
            out += static_cast<char>(0xE0 | (codePoint >> 12));
            out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (codePoint >> 18));
            out += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        }
    }

    std::string parseString() {
        if (peek() != '"') fail("期望字符串");
        ++pos;                                     // 吃掉起始引号

        std::string out;
        for (;;) {
            if (pos >= text.size()) fail("字符串没有收尾的双引号");

            const unsigned char c = static_cast<unsigned char>(text[pos]);
            if (c == '"') {
                ++pos;
                return out;
            }
            if (c == '\\') {
                ++pos;
                if (pos >= text.size()) fail("字符串以反斜杠结尾");
                const char esc = text[pos++];
                switch (esc) {
                    case '"':  out += '"';  break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/';  break;   // JSON 允许 \/，Python 也能读
                    case 'b':  out += '\b'; break;
                    case 'f':  out += '\f'; break;
                    case 'n':  out += '\n'; break;
                    case 'r':  out += '\r'; break;
                    case 't':  out += '\t'; break;
                    case 'u': {
                        unsigned code = readHex4();
                        // 代理对：高位 D800~DBFF 后面必须跟一个低位 DC00~DFFF，
                        // 合起来才是完整的一个字符（例如 emoji）。这里按标准做法
                        // 合并成一个码点，再编码成 UTF-8，保证与 Python 解析结果一致。
                        if (code >= 0xD800 && code <= 0xDBFF &&
                            pos + 1 < text.size() && text[pos] == '\\' && text[pos + 1] == 'u') {
                            const std::size_t saved = pos;
                            pos += 2;
                            const unsigned low = readHex4();
                            if (low >= 0xDC00 && low <= 0xDFFF) {
                                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                            } else {
                                pos = saved;               // 不是合法低位代理，回退
                            }
                        }
                        appendUtf8(code, out);
                        break;
                    }
                    default:
                        fail("无法识别的转义字符");
                }
                continue;
            }
            if (c < 0x20) fail("字符串中出现未转义的控制字符");

            // 0x20 以上的字节原样搬运：UTF-8 的多字节序列里不会出现 < 0x80
            // 的字节，因此这样按字节拷贝不会破坏编码，也不需要在解析阶段做校验。
            out += static_cast<char>(c);
            ++pos;
        }
    }

    Value parseNumber() {
        const std::size_t start = pos;

        if (peek() == '-') ++pos;
        if (pos >= text.size() || !(text[pos] >= '0' && text[pos] <= '9')) {
            fail("数字格式错误（缺少整数部分）");
        }
        // 前导零：JSON 只允许单个 0
        if (text[pos] == '0') {
            ++pos;
        } else {
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
        }

        bool floating = false;
        if (pos < text.size() && text[pos] == '.') {
            floating = true;
            ++pos;
            if (pos >= text.size() || !(text[pos] >= '0' && text[pos] <= '9')) {
                fail("数字格式错误（小数点后缺少数字）");
            }
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
        }
        if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E')) {
            floating = true;
            ++pos;
            if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) ++pos;
            if (pos >= text.size() || !(text[pos] >= '0' && text[pos] <= '9')) {
                fail("数字格式错误（指数部分缺少数字）");
            }
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
        }

        const std::string token = text.substr(start, pos - start);
        if (!floating) {
            // 整数优先走 long long：Python 的 int 是任意精度，C++ 这边用 64 位
            // 已经远超本项目需要（关卡数、行列数都是个位/十位数）。
            errno = 0;
            char* end = nullptr;
            const long long value = std::strtoll(token.c_str(), &end, 10);
            if (errno != ERANGE && end == token.c_str() + token.size()) {
                return Value(value);
            }
            // 超出 64 位才退化成 double，至少不丢文档结构
        }

        errno = 0;
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (end != token.c_str() + token.size()) fail("数字格式错误");
        if (errno == ERANGE && (value == HUGE_VAL || value == -HUGE_VAL)) {
            fail("数字超出 double 表示范围");
        }
        return Value(value);
    }

    Value parseValue(int depth) {
        // 递归深度上限：防止恶意文件（例如一千层 [[[[...]]]]）把栈打爆。
        // 正常的存档只有三四层，128 已经足够宽松。
        if (depth > 128) fail("嵌套层数过深");

        skipWhitespace();
        if (pos >= text.size()) fail("内容意外结束");

        switch (text[pos]) {
            case '{': return parseObject(depth);
            case '[': return parseArray(depth);
            case '"': return Value(parseString());
            case 't':
                if (literal("true")) return Value(true);
                fail("无法识别的字面量（想写 true？）");
            case 'f':
                if (literal("false")) return Value(false);
                fail("无法识别的字面量（想写 false？）");
            case 'n':
                if (literal("null")) return Value();
                fail("无法识别的字面量（想写 null？）");
            default:
                if (text[pos] == '-' || (text[pos] >= '0' && text[pos] <= '9')) {
                    return parseNumber();
                }
                fail("不是合法的 JSON 值");
        }
    }

    Value parseArray(int depth) {
        ++pos;                                     // 吃掉 '['
        Value result = Value::array();

        skipWhitespace();
        if (peek() == ']') {
            ++pos;
            return result;                         // 空数组
        }
        for (;;) {
            result.push_back(parseValue(depth + 1));
            skipWhitespace();
            if (peek() == ',') {
                ++pos;
                continue;
            }
            if (peek() == ']') {
                ++pos;
                return result;
            }
            fail("数组元素之间缺少逗号或右方括号");
        }
    }

    Value parseObject(int depth) {
        ++pos;                                     // 吃掉 '{'
        Value result = Value::object();

        skipWhitespace();
        if (peek() == '}') {
            ++pos;
            return result;                         // 空对象
        }
        for (;;) {
            skipWhitespace();
            if (peek() != '"') fail("对象的键必须是字符串");
            const std::string key = parseString();

            skipWhitespace();
            if (peek() != ':') fail("对象的键后面缺少冒号");
            ++pos;

            // set() 已经实现了「重复键：值取最后一个、位置保留第一个」，
            // 与 Python dict 的语义一致，这里不需要额外处理。
            result.set(key, parseValue(depth + 1));

            skipWhitespace();
            if (peek() == ',') {
                ++pos;
                continue;
            }
            if (peek() == '}') {
                ++pos;
                return result;
            }
            fail("对象成员之间缺少逗号或右花括号");
        }
    }
};

// =============================================================================
//  解析入口
// =============================================================================
bool parse(const std::string& text, Value& out, std::string* error) {
    Parser parser(text);
    try {
        parser.skipWhitespace();
        // 先把 UTF-8 BOM 吃掉：Windows 上某些编辑器会给文件加 BOM，
        // Python 的 json.load 用 utf-8 编码读会因此报错，但 C++ 这边宽容一点
        // 更有利于排错（写出去时不会带 BOM，不会影响逐字节一致）。
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) parser.pos = 3;

        Value result = parser.parseValue(0);
        parser.skipWhitespace();
        if (parser.pos != text.size()) {
            parser.fail("结尾有多余内容");
        }
        out = result;
        return true;
    } catch (const std::exception& e) {
        if (error) {
            std::string message = e.what();
            message += "（字节偏移 ";
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%llu",
                          static_cast<unsigned long long>(parser.pos));
            message += buffer;
            message += "）";
            *error = message;
        }
        return false;
    }
}

}  // namespace json
}  // namespace lag
