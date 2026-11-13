// =============================================================================
//  fraction.cpp —— 精确有理数的实现
// =============================================================================
#include "fraction.h"

#include <algorithm>     // std::gcd
#include <cctype>
#include <cmath>
#include <ostream>
#include <stdexcept>
#include <string>

namespace lag {

namespace {

// 取绝对值（避免 std::abs 对 long long 的重载问题）
inline long long iabs(long long v) { return v < 0 ? -v : v; }

// 用 __int128 计算 gcd，防止 iabs(LLONG_MIN) 之类的边界问题
inline long long gcd128(long long a, long long b) {
    unsigned long long x = static_cast<unsigned long long>(iabs(a));
    unsigned long long y = static_cast<unsigned long long>(iabs(b));
    while (y != 0) {
        unsigned long long t = x % y;
        x = y;
        y = t;
    }
    return static_cast<long long>(x == 0 ? 1 : x);
}

// 检查 long long 乘法是否溢出（用 __int128 中转，这里只做缩减）
inline long long reduceDivide(long long value, long long divisor) {
    return value / divisor;
}

// 把字符串两端的空白去掉
std::string trim(const std::string& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

}  // namespace

// -----------------------------------------------------------------------------
//  构造
// -----------------------------------------------------------------------------
Fraction::Fraction(long long value) : num_(value), den_(1) {}

Fraction::Fraction(long long numerator, long long denominator)
    : num_(numerator), den_(denominator) {
    if (den_ == 0) {
        throw std::domain_error("Fraction: denominator must not be zero");
    }
    normalize();
}

// 约分并把符号统一到分子上
void Fraction::normalize() {
    if (den_ < 0) {         // 分母为负 -> 符号挪到分子
        num_ = -num_;
        den_ = -den_;
    }
    if (num_ == 0) {        // 0 一律写作 0/1
        den_ = 1;
        return;
    }
    long long g = gcd128(num_, den_);
    if (g > 1) {
        num_ /= g;
        den_ /= g;
    }
}

// -----------------------------------------------------------------------------
//  字符串解析
// -----------------------------------------------------------------------------
bool Fraction::tryParse(const std::string& text, Fraction& out) {
    std::string s = trim(text);
    if (s.empty()) return false;

    // 情况一：形如 "a/b"
    std::size_t slash = s.find('/');
    if (slash != std::string::npos) {
        std::string left  = trim(s.substr(0, slash));
        std::string right = trim(s.substr(slash + 1));
        if (left.empty() || right.empty()) return false;
        try {
            std::size_t posL = 0, posR = 0;
            long long n = std::stoll(left, &posL);
            long long d = std::stoll(right, &posR);
            if (posL != left.size() || posR != right.size()) return false;
            if (d == 0) return false;         // 分母为零视为非法
            out = Fraction(n, d);
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }

    // 情况二：形如 "1.25" 的小数（支持负号）
    std::size_t dot = s.find('.');
    if (dot != std::string::npos) {
        // 允许 "-.5" 这种写法：先规范化成 "-0.5" / "0.5"
        std::string fixed;
        if (dot == 0 || (dot == 1 && (s[0] == '+' || s[0] == '-'))) {
            fixed = s.substr(0, dot) + "0" + s.substr(dot);
        } else {
            fixed = s;
        }
        std::size_t pos = 0;
        try {
            (void)std::stod(fixed, &pos);
        } catch (const std::exception&) {
            return false;
        }
        if (pos != fixed.size()) return false;

        std::size_t p = fixed.find('.');
        std::string intPart  = fixed.substr(0, p);
        std::string fracPart = fixed.substr(p + 1);
        if (fracPart.empty()) return false;
        for (char c : fracPart) {
            if (!std::isdigit(static_cast<unsigned char>(c))) return false;
        }

        bool negative = false;
        if (!intPart.empty() && (intPart[0] == '+' || intPart[0] == '-')) {
            negative = (intPart[0] == '-');
            intPart.erase(0, 1);
        }
        if (intPart.empty()) intPart = "0";

        long long den = 1;
        for (std::size_t i = 0; i < fracPart.size(); ++i) den *= 10;
        long long num = 0;
        try {
            num = std::stoll(intPart);
        } catch (const std::exception&) {
            return false;
        }
        long long frac = 0;
        try {
            frac = std::stoll(fracPart);
        } catch (const std::exception&) {
            return false;
        }
        long long total = num * den + frac;
        if (negative) total = -total;
        out = Fraction(total, den);
        return true;
    }

    // 情况三：纯整数
    std::size_t pos = 0;
    try {
        long long v = std::stoll(s, &pos);
        if (pos != s.size()) return false;
        out = Fraction(v);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

Fraction Fraction::parse(const std::string& text) {
    Fraction f;
    if (!tryParse(text, f)) {
        throw std::invalid_argument("无法解析为分数: " + text);
    }
    return f;
}

// -----------------------------------------------------------------------------
//  输出
// -----------------------------------------------------------------------------
std::string Fraction::toString() const {
    if (den_ == 1) return std::to_string(num_);
    return std::to_string(num_) + "/" + std::to_string(den_);
}

std::ostream& operator<<(std::ostream& os, const Fraction& f) {
    return os << f.toString();
}

// -----------------------------------------------------------------------------
//  算术
// -----------------------------------------------------------------------------
Fraction Fraction::operator-() const {
    Fraction r(*this);
    r.num_ = -r.num_;
    return r;
}

Fraction Fraction::operator+(const Fraction& rhs) const {
    // a/b + c/d = (a*d + c*b) / (b*d)，用 __int128 防止中间结果溢出
    __int128 num = static_cast<__int128>(num_) * rhs.den_ +
                   static_cast<__int128>(rhs.num_) * den_;
    __int128 den = static_cast<__int128>(den_) * rhs.den_;
    return Fraction(static_cast<long long>(num), static_cast<long long>(den));
}

Fraction Fraction::operator-(const Fraction& rhs) const {
    __int128 num = static_cast<__int128>(num_) * rhs.den_ -
                   static_cast<__int128>(rhs.num_) * den_;
    __int128 den = static_cast<__int128>(den_) * rhs.den_;
    return Fraction(static_cast<long long>(num), static_cast<long long>(den));
}

Fraction Fraction::operator*(const Fraction& rhs) const {
    // 先做交叉约分，尽量压小中间值
    long long g1 = gcd128(num_, rhs.den_);
    long long g2 = gcd128(rhs.num_, den_);
    long long n = (num_ / g1) * (rhs.num_ / g2);
    long long d = (den_ / g2) * (rhs.den_ / g1);
    return Fraction(n, d);
}

Fraction Fraction::operator/(const Fraction& rhs) const {
    if (rhs.isZero()) {
        throw std::domain_error("Fraction: division by zero");
    }
    // a/b / (c/d) = a*d / (b*c)；除以 0/1 的情形已在上方拦截
    long long g1 = gcd128(num_, rhs.num_);
    long long g2 = gcd128(rhs.den_, den_);
    long long n = (num_ / g1) * (rhs.den_ / g2);
    long long d = (den_ / g2) * (rhs.num_ / g1);
    if (d < 0) { n = -n; d = -d; }
    return Fraction(n, d);
}

bool Fraction::operator<(const Fraction& rhs) const {
    return static_cast<__int128>(num_) * rhs.den_ <
           static_cast<__int128>(rhs.num_) * den_;
}

}  // namespace lag
