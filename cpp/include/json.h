// =============================================================================
//  json.h —— 极简 JSON 读写（只为「与 Python 原版共用同一批数据文件」而存在）
// -----------------------------------------------------------------------------
//  为什么不用现成的库：
//  1) 本项目的硬约束是「不依赖任何第三方库」，编译只需要一个 g++；
//  2) 真正的难点不是解析，而是**输出必须与 Python 的 json 模块逐字节相同**。
//     原程序用 json.dump(...) 保存存档，如果 C++ 版写出的字节哪怕只差一个空格，
//     两个版本就会互相判定为「文件被改过」，共用存档的目标也就失效了。
//
//  需要复刻的两种 Python 输出（详见 json.cpp 顶部的对照说明）：
//      json.dump(obj, f)                                -> dump()
//      json.dump(obj, f, ensure_ascii=False, indent=n)  -> dumpIndented(n)
//
//  设计说明：
//  - Value 采用手写的「标签联合」，而不是 std::variant。
//    本项目不需要访问者模式，而手写联合能顺便把「数字是整数还是浮点」这一位
//    显式留下来（见下面的 isReal_），用 variant 反而要多包一层结构体。
//  - 对象成员用 std::vector<std::pair<...>> 保存，而不是 std::map。
//    因为 Python 3.7+ 的 dict 保证「插入顺序」，而 json.dump 就是按插入顺序
//    输出的；用 map 会按字典序重排键，输出就和 Python 不一致了。
//  - 数组与对象用 shared_ptr 存放，让 Value 可以自由拷贝、可以直接放进容器。
//  - <map> 是为了与原设定保持一致的引入，实质上没有用到；保留它不影响编译，
//    但如果将来追求最小编译依赖，可以安全删掉。
// =============================================================================
#ifndef LAG_JSON_H
#define LAG_JSON_H

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace lag {
namespace json {

enum class Type { Null, Bool, Number, String, Array, Object };

class Value;

// 紧凑（单行）输出的内部实现。声明在这里是为了让它成为 Value 的友元，
// 从而能读到私有的 isReal()；它不是公开 API，调用方请直接用 Value::dump()。
void dumpCompact(const Value& value, std::string& out);

class Value {
public:
    Value();                                   // null
    Value(bool b);
    Value(long long i);
    Value(double d);                           // 若为整数值按整数输出
    Value(const std::string& s);               // UTF-8
    Value(const char* s);

    static Value array();
    static Value object();

    Type type() const;
    bool isNull()   const;
    bool isBool()   const;
    bool isNumber() const;
    bool isString() const;
    bool isArray()  const;
    bool isObject() const;

    bool               asBool(bool fallback = false) const;
    long long          asInt(long long fallback = 0) const;
    double             asDouble(double fallback = 0.0) const;
    const std::string& asString() const;       // 非字符串时返回空串引用

    // 数组操作
    void push_back(const Value& v);
    std::size_t size() const;                  // 数组或对象元素数
    const Value& at(std::size_t index) const;

    // 对象操作（保持插入顺序遍历）
    void set(const std::string& key, const Value& v);   // 覆盖或追加
    bool has(const std::string& key) const;
    const Value& get(const std::string& key) const;     // 不存在返回静态 null
    const std::vector<std::pair<std::string, Value>>& members() const;

    // 序列化
    // Python: json.dump(obj, f)              -> 分隔符 ", " 与 ": "，单行
    // 注意：Python 的 json.dump 默认 ensure_ascii=True，也就是紧凑模式下中文
    // 会被写成 \uXXXX；这一点必须复刻，否则两个版本的存档无法逐字节相同。
    std::string dump() const;
    // Python: json.dump(obj, f, ensure_ascii=False, indent=n)
    // 缩进模式下中文原样输出 UTF-8。
    // 注意 indent=0 不是「紧凑」：Python 仍然逐元素换行，只是不补空格。
    // 想要紧凑输出请直接调用 dump()。
    std::string dumpIndented(int indent = 2) const;

private:
    // 数字的两种表示：整数走 int_，浮点走 double_。
    // 任务约定「double 恰好是整数值时按整数输出」，所以格式化的结果只取决于
    // 数值；但 isReal_ 这一位仍然必须保留，因为 long long 能精确表示 2^63-1，
    // double 不能 —— 把它先转成 double 再输出就会变成 9223372036854775808。
    Type type_ = Type::Null;
    bool bool_ = false;
    bool isReal_ = false;
    long long int_ = 0;
    double double_ = 0.0;
    std::string str_;
    std::shared_ptr<std::vector<Value>> array_;
    std::shared_ptr<std::vector<std::pair<std::string, Value>>> object_;

    // 该数字是否由 double 构造（内部使用，供 dump 选择整数/浮点路径）
    bool isReal() const;

    // json.cpp 里的紧凑输出函数需要读 isReal()。friendship 写在头文件里，
    // 是为了让「谁能碰私有状态」这件事在接口上一眼可见。
    friend void dumpCompact(const Value& value, std::string& out);
};

// 解析 UTF-8 JSON 文本；失败返回 false 并给出错误信息
bool parse(const std::string& text, Value& out, std::string* error = nullptr);

}  // namespace json
}  // namespace lag

#endif  // LAG_JSON_H
