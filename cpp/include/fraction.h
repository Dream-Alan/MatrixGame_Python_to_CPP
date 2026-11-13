// =============================================================================
//  fraction.h —— 精确有理数类
// -----------------------------------------------------------------------------
//  对应原 Python 程序所使用的 fractions.Fraction。
//
//  为什么必须自己实现：原程序的矩阵元素全部是 Fraction，初等行变换过程中会
//  反复出现 1/3、2/7 这类分数。如果用 double，多次加减之后会出现 0.333333
//  这类误差，导致“判断是否等于单位矩阵”因人眼与机器不一致而永远无法通关。
//  因此这里用「分子/分母」两个 64 位整数精确表示，并在每次运算后约分。
//
//  设计要点：
//    1. 不变式(invariant)：分母恒 > 0，且 gcd(|分子|, 分母) == 1；0 表示为 0/1。
//       —— 与 Python Fraction 完全一致，因此 == 比较可以直接比对分子分母。
//    2. 中间乘加运算使用 __int128，避免 long long 相乘溢出。
// =============================================================================
#ifndef LAG_FRACTION_H
#define LAG_FRACTION_H

#include <string>
#include <iosfwd>

namespace lag {

class Fraction {
public:
    // ---- 构造 -------------------------------------------------------------
    Fraction() : num_(0), den_(1) {}                       // 默认 0
    Fraction(long long value);                             // 整数
    Fraction(long long numerator, long long denominator);  // 分式（自动约分/规范符号）

    // ---- 解析 / 输出 -------------------------------------------------------
    // 支持："3"、"-5"、"3/4"、"-7/2"、"1.25"、" 2 / 4 "（容忍空格）
    static bool tryParse(const std::string& text, Fraction& out);
    static Fraction parse(const std::string& text);        // 失败抛 std::invalid_argument

    // 转成字符串：分母为 1 时输出整数（"5"），否则输出 "分子/分母"（"3/4"）。
    // 语义与 Python 的 str(Fraction) 一致。
    std::string toString() const;

    // ---- 取值 -------------------------------------------------------------
    long long numerator()   const { return num_; }
    long long denominator() const { return den_; }

    bool isZero()    const { return num_ == 0; }
    bool isInteger() const { return den_ == 1; }
    bool isOne()     const { return num_ == 1 && den_ == 1; }

    // ---- 算术运算符 -------------------------------------------------------
    Fraction operator-() const;                                // 取负
    Fraction operator+(const Fraction& rhs) const;
    Fraction operator-(const Fraction& rhs) const;
    Fraction operator*(const Fraction& rhs) const;
    Fraction operator/(const Fraction& rhs) const;             // 除零抛 std::domain_error

    Fraction& operator+=(const Fraction& rhs) { return *this = *this + rhs; }
    Fraction& operator-=(const Fraction& rhs) { return *this = *this - rhs; }
    Fraction& operator*=(const Fraction& rhs) { return *this = *this * rhs; }
    Fraction& operator/=(const Fraction& rhs) { return *this = *this / rhs; }

    // ---- 比较 -------------------------------------------------------------
    bool operator==(const Fraction& rhs) const { return num_ == rhs.num_ && den_ == rhs.den_; }
    bool operator!=(const Fraction& rhs) const { return !(*this == rhs); }
    bool operator< (const Fraction& rhs) const;
    bool operator> (const Fraction& rhs) const { return rhs < *this; }
    bool operator<=(const Fraction& rhs) const { return !(rhs < *this); }
    bool operator>=(const Fraction& rhs) const { return !(*this < rhs); }

    // 与整数比较（Python 里 mat[i][j] != 1 这类写法用得上）
    bool operator==(long long v) const { return *this == Fraction(v); }
    bool operator!=(long long v) const { return *this != Fraction(v); }

private:
    long long num_;
    long long den_;

    void normalize();          // 约分 + 规范符号
};

std::ostream& operator<<(std::ostream& os, const Fraction& f);

}  // namespace lag

#endif  // LAG_FRACTION_H
