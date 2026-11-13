// =============================================================================
//  expr.h —— 精确符号表达式（替代原 Python 版的 sympy）
// -----------------------------------------------------------------------------
//  v1.7 的原程序把矩阵元素从 fractions.Fraction 换成了 sympy 的
//  Integer / Rational / Symbol，于是矩阵元素可以是 "2*a+1" 这样的符号表达式。
//  C++ 这边不引入（也不存在）sympy，因此自己实现一个**刚好够用**的精确符号层。
//
//  数学上的选择：把表达式表示成「多元有理函数」
//        Expr = 分子多项式 / 分母多项式        （分母恒不为零）
//  系数是精确有理数（Fraction），符号是用户输入的任意标识符。
//  有理函数对加、减、乘、除封闭，于是：
//    * 零判定是精确的：num == 0  ⟺  表达式 == 0（不需要约分）
//    * 相等判定是精确的：a/b == c/d  ⟺  a*d == c*b
//    * 矩阵求秩可以完全照搬数值情形的高斯消元
//  这与 sympy 在「有理函数域」上的行为一致，不会出现浮点误差或 "无法判定"。
//
//  与原 sympy 的差异（仅影响符号表达式的**显示形式**，不影响任何运算结果）：
//    * sympy 会保留 "a/2 + b/2" 这种和式形式；本实现统一通分成 "(a + b)/2"。
//      两者数学上完全相等。程序内部的行变换只用整数倍，因此运算后的结果一致。
//    * 不支持 sin / sqrt / pi / 小数等非有理表达式，遇到会给出明确的错误提示。
// =============================================================================
#ifndef LAG_EXPR_H
#define LAG_EXPR_H

#include <map>
#include <string>
#include <vector>

#include "fraction.h"

namespace lag {

// 单项式：符号名 -> 指数（只保存指数非零的符号，按符号名字典序排列）
using Monomial = std::map<std::string, int>;

// -----------------------------------------------------------------------------
//  多元多项式：单项式 -> 有理系数
// -----------------------------------------------------------------------------
class Polynomial {
public:
    Polynomial() {}
    explicit Polynomial(const Fraction& constant);

    bool isZero() const { return terms_.empty(); }
    bool isConstant() const;                     // 只有一个常数项
    Fraction constantValue() const;              // 仅当 isConstant()
    bool isSingleTerm() const { return terms_.size() == 1; }

    // 单一时取出系数与单项式
    bool singleTerm(Fraction& coefficient, Monomial& monomial) const;

    const std::map<Monomial, Fraction>& terms() const { return terms_; }
    std::size_t termCount() const { return terms_.size(); }

    void addTerm(const Monomial& monomial, const Fraction& coefficient);

    Polynomial operator+(const Polynomial& rhs) const;
    Polynomial operator-(const Polynomial& rhs) const;
    Polynomial operator-() const;
    Polynomial operator*(const Polynomial& rhs) const;
    bool operator==(const Polynomial& rhs) const { return terms_ == rhs.terms_; }
    bool operator!=(const Polynomial& rhs) const { return !(*this == rhs); }

    // 按 sympy 的规则打印（项序、系数写法、括号都与 sympy 对齐）
    std::string toString() const;

    // 各系数的"内容"：使所有系数都是它的整数倍的、最大的非负有理数。
    // 例如 (2*a + 4*b) 的内容是 2。矩阵求秩时用它压制系数膨胀。
    Fraction content() const;

private:
    std::map<Monomial, Fraction> terms_;
};

// -----------------------------------------------------------------------------
//  精确符号表达式：有理函数 num/den
// -----------------------------------------------------------------------------
class Expr {
public:
    Expr() : num_(), den_(Fraction(1)) {}
    Expr(long long value) : num_(Fraction(value)), den_(Fraction(1)) {}
    Expr(const Fraction& value) : num_(value), den_(Fraction(1)) {}

    // 造一个符号，如 symbol("a")
    static Expr symbol(const std::string& name);

    // 由多项式直接构造（分母为 1）。矩阵求秩时会用它消去分母。
    static Expr fromPolynomial(const Polynomial& poly);

    // 约掉分子分母的公共"内容"（数值部分）。这是纯粹为了控制中间表达式规模的
    // 内部运算，不用于显示 —— sympy 本身并不做这种约分，例如
    // (2*a + 2)/(4*b + 4) 会原样保留。
    Expr reduceContent() const;

    // 解析表达式；失败返回 false 并给出错误说明
    static bool tryParse(const std::string& text, Expr& out, std::string* error = nullptr);
    static Expr parse(const std::string& text);          // 失败抛 std::invalid_argument

    // ---- 性质（对应 sympy 的 is_Integer / is_Rational / 等）--------------
    bool isZero() const { return num_.isZero(); }
    bool isNumber() const;                               // 不含符号
    bool isInteger() const;                              // 整数
    bool isRational() const { return isNumber(); }        // 有理数（含整数）
    Fraction asFraction() const;                          // 仅当 isNumber()

    // ---- 输出（对应 common.fmt + sympy 的 str()）-------------------------
    std::string toString() const;

    // ---- 算术 -------------------------------------------------------------
    Expr operator-() const;
    Expr operator+(const Expr& rhs) const;
    Expr operator-(const Expr& rhs) const;
    Expr operator*(const Expr& rhs) const;
    Expr operator/(const Expr& rhs) const;                // 除零抛 std::domain_error

    Expr& operator+=(const Expr& rhs) { return *this = *this + rhs; }
    Expr& operator-=(const Expr& rhs) { return *this = *this - rhs; }
    Expr& operator*=(const Expr& rhs) { return *this = *this * rhs; }
    Expr& operator/=(const Expr& rhs) { return *this = *this / rhs; }

    // ---- 比较（精确）------------------------------------------------------
    bool operator==(const Expr& rhs) const;
    bool operator!=(const Expr& rhs) const { return !(*this == rhs); }
    bool operator==(long long value) const { return *this == Expr(value); }
    bool operator!=(long long value) const { return !(*this == Expr(value)); }

    // 本实现构造时即完成归一，"simplify" 因此是恒等操作。
    // 保留这个名字是为了与原程序 common.simplify(...) 的调用位置一一对应。
    Expr simplify() const { return *this; }

    const Polynomial& numerator()   const { return num_; }
    const Polynomial& denominator() const { return den_; }

private:
    Polynomial num_;
    Polynomial den_;

    void normalize();
};

}  // namespace lag

#endif  // LAG_EXPR_H
