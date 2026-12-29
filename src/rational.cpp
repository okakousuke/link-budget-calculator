#include "lbc/rational.hpp"

#include <limits>
#include <numeric>

namespace lbc {

namespace {

constexpr std::uint64_t kU64Max = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t kLow32Mask = 0xFFFFFFFFULL;

Result<Rational> arithmetic_error(ErrorCode code) {
    return Result<Rational>::failure(Error{code, Field::Arithmetic, 0.0});
}

}  // namespace

U128 mul_wide(std::uint64_t a, std::uint64_t b) noexcept {
    const std::uint64_t a_lo = a & kLow32Mask;
    const std::uint64_t a_hi = a >> 32;
    const std::uint64_t b_lo = b & kLow32Mask;
    const std::uint64_t b_hi = b >> 32;

    const std::uint64_t p0 = a_lo * b_lo;
    const std::uint64_t p1 = a_lo * b_hi;
    const std::uint64_t p2 = a_hi * b_lo;
    const std::uint64_t p3 = a_hi * b_hi;

    // 各項は 2^32 未満なので和は 2^34 未満に収まる。
    const std::uint64_t mid = (p0 >> 32) + (p1 & kLow32Mask) + (p2 & kLow32Mask);

    U128 r;
    r.lo = (p0 & kLow32Mask) | (mid << 32);
    r.hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    return r;
}

int compare_wide(const U128& a, const U128& b) noexcept {
    if (a.hi != b.hi) {
        return a.hi < b.hi ? -1 : 1;
    }
    if (a.lo != b.lo) {
        return a.lo < b.lo ? -1 : 1;
    }
    return 0;
}

U128 sub_wide(const U128& a, const U128& b) noexcept {
    U128 r;
    const std::uint64_t borrow = a.lo < b.lo ? 1U : 0U;
    r.lo = a.lo - b.lo;
    r.hi = a.hi - b.hi - borrow;
    return r;
}

double wide_to_double(const U128& v) noexcept {
    return static_cast<double>(v.hi) * 18446744073709551616.0 + static_cast<double>(v.lo);
}

bool checked_mul(std::uint64_t a, std::uint64_t b, std::uint64_t& out) noexcept {
    if (a != 0 && b > kU64Max / a) {
        return false;
    }
    out = a * b;
    return true;
}

bool checked_add(std::uint64_t a, std::uint64_t b, std::uint64_t& out) noexcept {
    if (b > kU64Max - a) {
        return false;
    }
    out = a + b;
    return true;
}

Result<Rational> Rational::make(std::uint64_t numerator, std::uint64_t denominator) {
    if (denominator == 0) {
        return arithmetic_error(ErrorCode::Invalid);
    }
    const std::uint64_t g = std::gcd(numerator, denominator);
    return Result<Rational>::success(Rational(numerator / g, denominator / g));
}

Rational Rational::from_integer(std::uint64_t value) noexcept {
    return Rational(value, 1);
}

int compare(const Rational& x, const Rational& y) noexcept {
    return compare_wide(mul_wide(x.numerator(), y.denominator()),
                        mul_wide(y.numerator(), x.denominator()));
}

bool operator==(const Rational& x, const Rational& y) noexcept {
    return x.numerator() == y.numerator() && x.denominator() == y.denominator();
}

bool operator!=(const Rational& x, const Rational& y) noexcept {
    return !(x == y);
}

Result<Rational> multiply(const Rational& x, const Rational& y) {
    const std::uint64_t g1 = std::gcd(x.numerator(), y.denominator());
    const std::uint64_t g2 = std::gcd(y.numerator(), x.denominator());
    std::uint64_t num = 0;
    std::uint64_t den = 0;
    if (!checked_mul(x.numerator() / g1, y.numerator() / g2, num) ||
        !checked_mul(x.denominator() / g2, y.denominator() / g1, den)) {
        return arithmetic_error(ErrorCode::Overflow);
    }
    return Rational::make(num, den);
}

Result<Rational> divide(const Rational& x, const Rational& y) {
    if (y.is_zero()) {
        return arithmetic_error(ErrorCode::Invalid);
    }
    const Result<Rational> reciprocal = Rational::make(y.denominator(), y.numerator());
    if (!reciprocal.ok()) {
        return reciprocal;
    }
    return multiply(x, reciprocal.value());
}

Result<Rational> subtract(const Rational& x, const Rational& y) {
    if (compare(x, y) < 0) {
        return arithmetic_error(ErrorCode::Invalid);
    }
    const std::uint64_t g = std::gcd(x.denominator(), y.denominator());
    std::uint64_t a = 0;
    std::uint64_t b = 0;
    std::uint64_t den = 0;
    if (!checked_mul(x.numerator(), y.denominator() / g, a) ||
        !checked_mul(y.numerator(), x.denominator() / g, b) ||
        !checked_mul(x.denominator() / g, y.denominator(), den)) {
        return arithmetic_error(ErrorCode::Overflow);
    }
    return Rational::make(a - b, den);
}

std::uint64_t ceil_to_integer(const Rational& x) noexcept {
    const std::uint64_t whole = x.numerator() / x.denominator();
    return x.numerator() % x.denominator() != 0 ? whole + 1 : whole;
}

}  // namespace lbc
