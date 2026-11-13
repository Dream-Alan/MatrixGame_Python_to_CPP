// =============================================================================
//  expr.cpp —— 精确符号表达式的实现
// -----------------------------------------------------------------------------
//  打印规则是照着 sympy 1.14 的实际输出对齐的（见文档第 6 章）：
//    * 项序：单项式的指数向量按符号名字典序**降序**排列
//      （sympy 的 Add.as_ordered_terms 用 neg(monomial_key(lex)) 升序，
//        等价于指数向量字典序降序）
//    * 特例：若整式恰好两项，其中一项是**正常数**、另一项是「负有理数 ×
//      只含一个符号的单项式」，则常数项排在最前 —— 这对应 sympy 源码里
//      "Spot the special case of Add(Number, Mul(Number, expr))" 那段，
//      效果是打印成 "1 - a" 而不是 "-a + 1"。
//    * 系数：p/q 打印成 "p*M/q"、"M/q"、"-M/q" 等形式
//    * 分式：分子分母多于一项时加括号，如 "(2*a + 2)/(4*b + 4)"
// =============================================================================
#include "expr.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>

namespace lag {

namespace {

// 整数 gcd / lcm 的前置声明（定义在文件后部的匿名命名空间中）
long long gcdLL(long long a, long long b);
long long lcmLL(long long a, long long b);

// -----------------------------------------------------------------------------
//  单项式辅助
// -----------------------------------------------------------------------------

// 单项式相乘
Monomial monomialMultiply(const Monomial& a, const Monomial& b) {
    Monomial result = a;
    for (const auto& kv : b) {
        int& exponent = result[kv.first];
        exponent += kv.second;
        if (exponent == 0) result.erase(kv.first);
    }
    return result;
}

// 按符号名字典序合并遍历，比较指数向量；a 严格大于 b 时返回 true。
// 这就是 sympy 打印多项式时的项序（降序）。
bool monomialGreater(const Monomial& a, const Monomial& b) {
    auto ia = a.begin();
    auto ib = b.begin();
    while (ia != a.end() || ib != b.end()) {
        int ea = 0;
        int eb = 0;
        if (ia != a.end() && ib != b.end() && ia->first == ib->first) {
            ea = ia->second; eb = ib->second; ++ia; ++ib;
        } else if (ib == b.end() || (ia != a.end() && ia->first < ib->first)) {
            ea = ia->second; ++ia;
        } else {
            eb = ib->second; ++ib;
        }
        if (ea != eb) return ea > eb;          // 第一个不同处，指数大者在前
    }
    return false;
}

// 把有理系数按 sympy 的写法拼到单项式上
//   1/1 * a*b  -> "a*b"
//   -1/1 * a   -> "-a"
//   2/1 * a*b  -> "2*a*b"
//   1/2 * a*b  -> "a*b/2"
//   -1/2 * a   -> "-a/2"
//   3/2 * a    -> "3*a/2"
std::string formatTerm(const Fraction& coefficient, const std::string& monomialText,
                       bool isConstant) {
    const long long p = coefficient.numerator();
    const long long q = coefficient.denominator();

    if (isConstant) return coefficient.toString();     // 常数项直接写 p 或 p/q

    std::string sign;
    long long absP = p;
    if (absP < 0) { sign = "-"; absP = -absP; }

    std::string body;
    if (absP == 1) body = monomialText;
    else           body = std::to_string(absP) + "*" + monomialText;

    if (q == 1) return sign + body;
    return sign + body + "/" + std::to_string(q);
}

// 单项式转文本：a**2*b
std::string monomialText(const Monomial& monomial) {
    std::string out;
    for (const auto& kv : monomial) {
        if (!out.empty()) out += "*";
        out += kv.first;
        if (kv.second != 1) {
            out += "**";
            out += std::to_string(kv.second);
        }
    }
    if (out.empty()) out = "1";
    return out;
}

// 整数最大公约数 / 最小公倍数（供多项式内容使用）
long long gcdLL(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) { long long t = a % b; a = b; b = t; }
    return a == 0 ? 1 : a;
}

long long lcmLL(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    if (a == 0 || b == 0) return 0;
    return a / gcdLL(a, b) * b;
}

// 分母在 "/" 之后，若它不是"一个原子"就必须加括号，否则语义会变：
//   a/2      分母是常数          -> 不加
//   a/b      分母是单个符号      -> 不加
//   a/b**2   分母是单个符号的幂  -> 不加
//   a/(2*b)  分母带系数          -> 必须加（不加就成了 (a/2)*b，值都不一样）
//   a/(b*c)  分母含两个符号      -> 必须加
//   a/(b+1)  分母是多项式        -> 必须加
bool denominatorNeedsParentheses(const Polynomial& denominator) {
    if (denominator.isConstant()) return false;
    if (denominator.termCount() != 1) return true;
    Fraction coefficient;
    Monomial monomial;
    if (!denominator.singleTerm(coefficient, monomial)) return true;
    if (monomial.size() != 1) return true;
    if (coefficient != Fraction(1)) return true;
    return false;
}

}  // namespace

// =============================================================================
//  Polynomial
// =============================================================================
Polynomial::Polynomial(const Fraction& constant) {
    if (!constant.isZero()) terms_[Monomial()] = constant;
}

bool Polynomial::isConstant() const {
    if (terms_.empty()) return true;                  // 零多项式视作常数 0
    return terms_.size() == 1 && terms_.begin()->first.empty();
}

Fraction Polynomial::constantValue() const {
    if (terms_.empty()) return Fraction(0);
    if (terms_.size() == 1 && terms_.begin()->first.empty()) {
        return terms_.begin()->second;
    }
    throw std::logic_error("Polynomial::constantValue: 不是常数多项式");
}

bool Polynomial::singleTerm(Fraction& coefficient, Monomial& monomial) const {
    if (terms_.size() != 1) return false;
    coefficient = terms_.begin()->second;
    monomial    = terms_.begin()->first;
    return true;
}

void Polynomial::addTerm(const Monomial& monomial, const Fraction& coefficient) {
    if (coefficient.isZero()) return;
    auto it = terms_.find(monomial);
    if (it == terms_.end()) {
        terms_[monomial] = coefficient;
        return;
    }
    const Fraction sum = it->second + coefficient;
    if (sum.isZero()) terms_.erase(it);
    else              it->second = sum;
}

Polynomial Polynomial::operator+(const Polynomial& rhs) const {
    Polynomial result = *this;
    for (const auto& kv : rhs.terms_) result.addTerm(kv.first, kv.second);
    return result;
}

Polynomial Polynomial::operator-(const Polynomial& rhs) const {
    Polynomial result = *this;
    for (const auto& kv : rhs.terms_) result.addTerm(kv.first, -kv.second);
    return result;
}

Polynomial Polynomial::operator-() const {
    Polynomial result;
    for (const auto& kv : terms_) result.terms_[kv.first] = -kv.second;
    return result;
}

Polynomial Polynomial::operator*(const Polynomial& rhs) const {
    Polynomial result;
    for (const auto& a : terms_) {
        for (const auto& b : rhs.terms_) {
            result.addTerm(monomialMultiply(a.first, b.first), a.second * b.second);
        }
    }
    return result;
}

Fraction Polynomial::content() const {
    if (terms_.empty()) return Fraction(0);
    // 所有系数都是 num/lcm(den) 的整数倍
    long long numerGcd = 0;
    long long denLcm = 1;
    for (const auto& kv : terms_) {
        const Fraction& c = kv.second;
        numerGcd = (numerGcd == 0) ? (c.numerator() < 0 ? -c.numerator() : c.numerator())
                                   : gcdLL(numerGcd, c.numerator());
        denLcm = lcmLL(denLcm, c.denominator());
    }
    if (numerGcd == 0) return Fraction(0);
    return Fraction(numerGcd, denLcm);
}

std::string Polynomial::toString() const {
    if (terms_.empty()) return "0";

    // 用指针排序，避免复制大量 map
    std::vector<const std::pair<const Monomial, Fraction>*> ordered;
    ordered.reserve(terms_.size());
    for (const auto& kv : terms_) ordered.push_back(&kv);
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const std::pair<const Monomial, Fraction>* a,
                        const std::pair<const Monomial, Fraction>* b) {
                         return monomialGreater(a->first, b->first);
                     });

    // sympy 特例：恰好两项，一项是正常数、另一项是「负有理数 × 只含一个符号的
    // 单项式」时，把常数项排到最前面（打印成 "1 - a" 而不是 "-a + 1"）
    auto isPositiveConstantTerm = [](const std::pair<const Monomial, Fraction>* t) {
        return t->first.empty() && t->second.numerator() > 0;
    };
    auto isNegativeSingleSymbolTerm = [](const std::pair<const Monomial, Fraction>* t) {
        return t->first.size() == 1 && t->second.numerator() < 0;
    };
    if (ordered.size() == 2) {
        if (isNegativeSingleSymbolTerm(ordered[0]) && isPositiveConstantTerm(ordered[1])) {
            std::swap(ordered[0], ordered[1]);
        } else if (isPositiveConstantTerm(ordered[0]) && isNegativeSingleSymbolTerm(ordered[1])) {
            std::swap(ordered[0], ordered[1]);
        }
    }

    std::string out;
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        const Monomial& monomial = ordered[i]->first;
        const Fraction& coefficient = ordered[i]->second;
        const bool isConstantTerm = monomial.empty();
        const bool negative = coefficient.numerator() < 0;

        const std::string body = formatTerm(coefficient, monomialText(monomial), isConstantTerm);
        if (i == 0) {
            out += body;                       // 首项自带负号
        } else if (negative) {
            out += " - ";
            out += body.substr(1);             // 去掉 body 自己的 '-'
        } else {
            out += " + ";
            out += body;
        }
    }
    return out;
}

// =============================================================================
//  Expr
// =============================================================================
Expr Expr::symbol(const std::string& name) {
    Expr result;
    Monomial monomial;
    monomial[name] = 1;
    result.num_.addTerm(monomial, Fraction(1));
    result.den_ = Polynomial(Fraction(1));
    return result;
}

Expr Expr::fromPolynomial(const Polynomial& poly) {
    Expr result;
    result.num_ = poly;
    result.den_ = Polynomial(Fraction(1));
    return result;
}

// 约掉分子分母共有的数值内容：value = (cn*num')/(cd*den')
// 两边同时除以 gcd(cn, cd) 不改变数值，但能显著减小系数规模。
Expr Expr::reduceContent() const {
    if (num_.isZero()) return *this;
    const Fraction cn = num_.content();
    const Fraction cd = den_.content();
    if (cn.isZero() || cd.isZero()) return *this;

    // g = gcd(cn, cd) = gcd(cn.num, cd.num) / lcm(cn.den, cd.den)
    const long long gNum = gcdLL(cn.numerator(), cd.numerator());
    const long long gDen = lcmLL(cn.denominator(), cd.denominator());
    if (gNum <= 1 && gDen == 1) return *this;
    const Fraction g(gNum, gDen);

    Expr result;
    for (const auto& kv : num_.terms()) result.num_.addTerm(kv.first, kv.second / g);
    for (const auto& kv : den_.terms()) result.den_.addTerm(kv.first, kv.second / g);
    result.normalize();
    return result;
}

bool Expr::isNumber() const {
    return num_.isConstant() && den_.isConstant();
}

bool Expr::isInteger() const {
    if (!isNumber()) return false;
    return asFraction().isInteger();
}

Fraction Expr::asFraction() const {
    if (!isNumber()) {
        throw std::logic_error("Expr::asFraction: 表达式含有符号");
    }
    return num_.constantValue() / den_.constantValue();
}

// -----------------------------------------------------------------------------
//  归一化：把 num/den 整理成规范形式
//    1. 分母符号统一（分母若为单项式且系数为负，两边同时变号）
//    2. 若分子分母都是单项式，约掉公共符号因子并合并数值系数
//    3. 若分子与分母完全相同，结果为 1
// -----------------------------------------------------------------------------
void Expr::normalize() {
    if (num_.isZero()) {                       // 0 一律表示成 0/1
        num_ = Polynomial();
        den_ = Polynomial(Fraction(1));
        return;
    }
    if (den_.isZero()) {
        throw std::domain_error("Expr: 分母为零");
    }

    Fraction numCoeff, denCoeff;
    Monomial numMonomial, denMonomial;
    if (num_.singleTerm(numCoeff, numMonomial) && den_.singleTerm(denCoeff, denMonomial)) {
        // ---- 情形一：两边都是单项式 —— 这是 sympy 唯一会自动约分的情形 ----
        Monomial numeratorPart   = numMonomial;
        Monomial denominatorPart = denMonomial;
        for (auto it = numeratorPart.begin(); it != numeratorPart.end();) {
            auto other = denominatorPart.find(it->first);
            if (other != denominatorPart.end()) {
                const int common = std::min(it->second, other->second);
                it->second -= common;
                other->second -= common;
                if (other->second == 0) denominatorPart.erase(other);
                if (it->second == 0) { it = numeratorPart.erase(it); continue; }
            }
            ++it;
        }

        // 数值部分合并成一个既约分数，p 留在分子、q 留在分母
        const Fraction ratio = numCoeff / denCoeff;
        numCoeff = Fraction(ratio.numerator());
        denCoeff = Fraction(ratio.denominator());

        num_ = Polynomial();
        den_ = Polynomial();
        num_.addTerm(numeratorPart, numCoeff);
        den_.addTerm(denominatorPart, denCoeff);

        // 分母系数为正（sympy: 1/(-2*a) 打印成 -1/(2*a)）
        if (denCoeff.numerator() < 0) {
            num_ = -num_;
            den_ = -den_;
        }
        return;
    }

    // ---- 情形二：分子与分母完全相同 -> 1 ----
    if (num_ == den_) {
        num_ = Polynomial(Fraction(1));
        den_ = Polynomial(Fraction(1));
        return;
    }

    // ---- 情形三：分母为单项式且系数为负 -> 两边变号 ----
    Fraction denC;
    Monomial denM;
    if (den_.singleTerm(denC, denM) && denC.numerator() < 0) {
        num_ = -num_;
        den_ = -den_;
    }
}

// -----------------------------------------------------------------------------
//  算术
// -----------------------------------------------------------------------------
Expr Expr::operator-() const {
    Expr result;
    result.num_ = -num_;
    result.den_ = den_;
    return result;
}

Expr Expr::operator+(const Expr& rhs) const {
    Expr result;
    result.num_ = num_ * rhs.den_ + rhs.num_ * den_;
    result.den_ = den_ * rhs.den_;
    result.normalize();
    return result;
}

Expr Expr::operator-(const Expr& rhs) const {
    Expr result;
    result.num_ = num_ * rhs.den_ - rhs.num_ * den_;
    result.den_ = den_ * rhs.den_;
    result.normalize();
    return result;
}

Expr Expr::operator*(const Expr& rhs) const {
    Expr result;
    result.num_ = num_ * rhs.num_;
    result.den_ = den_ * rhs.den_;
    result.normalize();
    return result;
}

Expr Expr::operator/(const Expr& rhs) const {
    if (rhs.isZero()) throw std::domain_error("Expr: 除以零");
    Expr result;
    result.num_ = num_ * rhs.den_;
    result.den_ = den_ * rhs.num_;
    result.normalize();
    return result;
}

bool Expr::operator==(const Expr& rhs) const {
    // a/b == c/d  ⟺  a*d == c*b（都是多项式，比较是精确的）
    return num_ * rhs.den_ == rhs.num_ * den_;
}

// -----------------------------------------------------------------------------
//  输出：对齐 common.fmt() 与 sympy 的 str()
// -----------------------------------------------------------------------------
std::string Expr::toString() const {
    // 纯数值：走 common.fmt() 的规则（整数直接写，否则 p/q）
    if (isNumber()) return asFraction().toString();

    // 分母就是 1：直接打印分子多项式
    if (den_.isConstant() && den_.constantValue() == Fraction(1)) {
        return num_.toString();
    }

    // 一般情形：分子/分母，分子或分母多于一项时加括号
    //   a*b / 2        -> "a*b/2"
    //   2*a*b / 3      -> "2*a*b/3"
    //   a / (a + 1)    -> "a/(a + 1)"
    //   (2a+2)/(4b+4)  -> "(2*a + 2)/(4*b + 4)"
    std::string numeratorText   = num_.toString();
    std::string denominatorText = den_.toString();
    if (num_.termCount() > 1) numeratorText = "(" + numeratorText + ")";
    if (denominatorNeedsParentheses(den_)) denominatorText = "(" + denominatorText + ")";
    return numeratorText + "/" + denominatorText;
}

// =============================================================================
//  解析：递归下降
//    expression := term (('+' | '-') term)*
//    term       := factor (('*' | '/') factor)*
//    factor     := ('+' | '-')* power
//    power      := atom ('**' | '^' signed_integer)?
//    atom       := number | identifier | '(' expression ')'
// =============================================================================
namespace {

// 整数 gcd / lcm 的前置声明（定义在文件后部的匿名命名空间中）
long long gcdLL(long long a, long long b);
long long lcmLL(long long a, long long b);

class Parser {
public:
    explicit Parser(const std::string& text) : text_(text) {}

    bool parse(Expr& out, std::string& error) {
        skipSpaces();
        if (pos_ >= text_.size()) {
            error = "表达式不能为空";
            return false;
        }
        Expr value;
        if (!parseExpression(value, error)) return false;
        skipSpaces();
        if (pos_ != text_.size()) {
            error = "表达式末尾有多余字符: " + text_.substr(pos_);
            return false;
        }
        out = value;
        return true;
    }

private:
    const std::string& text_;
    std::size_t pos_ = 0;

    void skipSpaces() {
        while (pos_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
        }
    }

    bool at(char c) const { return pos_ < text_.size() && text_[pos_] == c; }

    bool parseExpression(Expr& out, std::string& error) {
        Expr left;
        if (!parseTerm(left, error)) return false;
        for (;;) {
            skipSpaces();
            if (at('+')) { ++pos_; Expr right; if (!parseTerm(right, error)) return false; left += right; }
            else if (at('-')) { ++pos_; Expr right; if (!parseTerm(right, error)) return false; left -= right; }
            else break;
        }
        out = left;
        return true;
    }

    bool parseTerm(Expr& out, std::string& error) {
        Expr left;
        if (!parseFactor(left, error)) return false;
        for (;;) {
            skipSpaces();
            if (at('*')) { ++pos_; Expr right; if (!parseFactor(right, error)) return false; left *= right; }
            else if (at('/')) { ++pos_; Expr right; if (!parseFactor(right, error)) return false;
                                if (right.isZero()) { error = "除数不能为零"; return false; }
                                left /= right; }
            else break;
        }
        out = left;
        return true;
    }

    bool parseFactor(Expr& out, std::string& error) {
        skipSpaces();
        bool negative = false;
        while (at('+') || at('-')) {
            if (at('-')) negative = !negative;
            ++pos_;
            skipSpaces();
        }
        Expr value;
        if (!parsePower(value, error)) return false;
        out = negative ? -value : value;
        return true;
    }

    bool parsePower(Expr& out, std::string& error) {
        Expr base;
        if (!parseAtom(base, error)) return false;
        skipSpaces();
        bool isPower = false;
        if (pos_ + 1 < text_.size() && text_[pos_] == '*' && text_[pos_ + 1] == '*') {
            pos_ += 2;
            isPower = true;
        } else if (at('^')) {
            ++pos_;
            isPower = true;
        }
        if (!isPower) { out = base; return true; }

        skipSpaces();
        bool negativeExponent = false;
        if (at('-')) { negativeExponent = true; ++pos_; }
        else if (at('+')) { ++pos_; }
        skipSpaces();

        long long exponent = 0;
        if (at('(')) {
            // 兼容 sympy 的写法，如 x**(-2)
            ++pos_;
            Expr inner;
            if (!parseExpression(inner, error)) return false;
            skipSpaces();
            if (!at(')')) { error = "括号不匹配"; return false; }
            ++pos_;
            if (!inner.isInteger()) {
                error = "指数必须是整数（不支持 sin / sqrt / 小数等非有理表达式）";
                return false;
            }
            exponent = inner.asFraction().numerator();
            if (exponent > 64 || exponent < -64) { error = "指数过大"; return false; }
        } else {
            if (pos_ >= text_.size() || !std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
                error = "指数必须是整数（不支持 sin / sqrt / 小数等非有理表达式）";
                return false;
            }
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
                exponent = exponent * 10 + (text_[pos_] - '0');
                if (exponent > 64) { error = "指数过大"; return false; }
                ++pos_;
            }
        }
        if (negativeExponent) exponent = -exponent;

        Expr result(1);
        Expr factor = base;
        const long long n = exponent < 0 ? -exponent : exponent;
        for (long long i = 0; i < n; ++i) result *= factor;
        if (exponent < 0) {
            if (result.isZero()) { error = "零不能作负数次幂"; return false; }
            result = Expr(1) / result;
        }
        out = result;
        return true;
    }

    bool parseAtom(Expr& out, std::string& error) {
        skipSpaces();
        if (pos_ >= text_.size()) { error = "表达式意外结束"; return false; }

        if (at('(')) {
            ++pos_;
            Expr inner;
            if (!parseExpression(inner, error)) return false;
            skipSpaces();
            if (!at(')')) { error = "括号不匹配"; return false; }
            ++pos_;
            out = inner;
            return true;
        }

        if (std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
            long long value = 0;
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
                value = value * 10 + (text_[pos_] - '0');
                if (value > 1000000000LL) { error = "数值过大"; return false; }
                ++pos_;
            }
            out = Expr(value);
            return true;
        }

        if (std::isalpha(static_cast<unsigned char>(text_[pos_])) || text_[pos_] == '_') {
            std::string name;
            while (pos_ < text_.size() &&
                   (std::isalnum(static_cast<unsigned char>(text_[pos_])) || text_[pos_] == '_')) {
                name += text_[pos_];
                ++pos_;
            }
            // 明确拒绝常见函数与常数，给出比 sympy 更清楚的提示
            static const char* kUnsupported[] = {
                "sin", "cos", "tan", "sqrt", "exp", "log", "ln", "pi", "E", "I", "oo",
            };
            for (const char* word : kUnsupported) {
                if (name == word) {
                    error = "不支持 '" + name + "'（仅支持整数、分数与含字母的多项式/分式）";
                    return false;
                }
            }
            out = Expr::symbol(name);
            return true;
        }

        error = std::string("无法识别的字符 '") + text_[pos_] + "'";
        return false;
    }
};

}  // namespace

bool Expr::tryParse(const std::string& text, Expr& out, std::string* error) {
    std::string localError;
    Parser parser(text);
    if (!parser.parse(out, localError)) {
        if (error) *error = localError;
        return false;
    }
    return true;
}

Expr Expr::parse(const std::string& text) {
    Expr value;
    std::string error;
    if (!tryParse(text, value, &error)) {
        throw std::invalid_argument("无法解析表达式 '" + text + "': " + error);
    }
    return value;
}

}  // namespace lag
