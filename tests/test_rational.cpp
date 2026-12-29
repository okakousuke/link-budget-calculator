// 有理数・128bit比較・検査付き演算の単体テスト。
#include <limits>

#include "lbc/display.hpp"
#include "lbc/rational.hpp"
#include "test_support.hpp"

using lbc::ErrorCode;
using lbc::Field;
using lbc::Rational;
using lbct::rat;

namespace {
constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
}

LBC_TEST(make_normalizes_by_gcd) {
    CHECK_RATIONAL(rat(10, 4), 5, 2);
    CHECK_RATIONAL(rat(0, 7), 0, 1);
    CHECK_RATIONAL(rat(1024000000000ULL, 1040), 12800000000ULL, 13);
    CHECK_RATIONAL(rat(30000, 1001), 30000, 1001);
}

LBC_TEST(make_rejects_zero_denominator) {
    CHECK_ERROR(Rational::make(1, 0), ErrorCode::Invalid, Field::Arithmetic);
}

LBC_TEST(checked_mul_and_add_detect_overflow) {
    std::uint64_t out = 123;
    CHECK(lbc::checked_mul(kMax, 1, out));
    CHECK_EQ(out, kMax);
    CHECK(lbc::checked_mul(0, kMax, out));
    CHECK_EQ(out, 0ULL);
    out = 7;
    CHECK(!lbc::checked_mul(std::uint64_t{1} << 32, std::uint64_t{1} << 32, out));
    CHECK_EQ(out, 7ULL);  // 失敗時は変更しない
    CHECK(lbc::checked_mul(std::uint64_t{1} << 32, (std::uint64_t{1} << 32) - 1, out));
    CHECK(!lbc::checked_add(kMax, 1, out));
    CHECK(lbc::checked_add(kMax - 1, 1, out));
    CHECK_EQ(out, kMax);
}

LBC_TEST(mul_wide_matches_known_products) {
    const lbc::U128 a = lbc::mul_wide(kMax, kMax);  // (2^64-1)^2 = 2^128 - 2^65 + 1
    CHECK_EQ(a.hi, kMax - 1);
    CHECK_EQ(a.lo, 1ULL);
    const lbc::U128 b = lbc::mul_wide(std::uint64_t{1} << 32, std::uint64_t{1} << 32);
    CHECK_EQ(b.hi, 1ULL);
    CHECK_EQ(b.lo, 0ULL);
    const lbc::U128 c = lbc::mul_wide(123456789ULL, 987654321ULL);
    CHECK_EQ(c.hi, 0ULL);
    CHECK_EQ(c.lo, 121932631112635269ULL);
}

LBC_TEST(sub_wide_borrows) {
    lbc::U128 a;
    a.hi = 1;
    a.lo = 0;
    lbc::U128 b;
    b.hi = 0;
    b.lo = 1;
    const lbc::U128 d = lbc::sub_wide(a, b);
    CHECK_EQ(d.hi, 0ULL);
    CHECK_EQ(d.lo, kMax);
    CHECK(lbc::wide_to_double(a) == 18446744073709551616.0);
}

LBC_TEST(compare_is_exact_where_double_is_not) {
    // 2^53+1 と 2^53 は double では同じ値になる。
    const Rational big_plus = Rational::from_integer(9007199254740993ULL);
    const Rational big = Rational::from_integer(9007199254740992ULL);
    CHECK(lbc::display::to_double(big_plus) == lbc::display::to_double(big));
    CHECK_EQ(lbc::compare(big_plus, big), 1);
    CHECK_EQ(lbc::compare(big, big_plus), -1);

    // 交差積が64bitを超える分数比較：(M-1)/(M-2) < (M-2)/(M-3)、M = 2^64。
    const Rational x = rat(kMax, kMax - 1);
    const Rational y = rat(kMax - 1, kMax - 2);
    CHECK(lbc::display::to_double(x) == lbc::display::to_double(y));
    CHECK_EQ(lbc::compare(x, y), -1);
    CHECK_EQ(lbc::compare(y, x), 1);
    CHECK_EQ(lbc::compare(x, x), 0);
}

LBC_TEST(equality_uses_normalized_form) {
    CHECK(rat(2, 4) == rat(1, 2));
    CHECK(rat(2997, 100) != rat(30000, 1001));
    CHECK_EQ(lbc::compare(rat(2997, 100), rat(30000, 1001)), -1);  // 29.97 < 29.97002997...
}

LBC_TEST(multiply_cross_reduces_before_overflow_check) {
    const auto r = lbc::multiply(rat(std::uint64_t{1} << 63, 3), rat(3, std::uint64_t{1} << 62));
    REQUIRE(r.ok());
    CHECK_RATIONAL(r.value(), 2, 1);
}

LBC_TEST(multiply_reports_overflow) {
    CHECK_ERROR(lbc::multiply(Rational::from_integer(std::uint64_t{1} << 63),
                              Rational::from_integer(2)),
                ErrorCode::Overflow, Field::Arithmetic);
    CHECK_ERROR(lbc::multiply(rat(1, std::uint64_t{1} << 63), rat(1, 2)), ErrorCode::Overflow,
                Field::Arithmetic);
    const auto edge = lbc::multiply(Rational::from_integer(std::uint64_t{1} << 62),
                                    Rational::from_integer(2));
    REQUIRE(edge.ok());
    CHECK_RATIONAL(edge.value(), std::uint64_t{1} << 63, 1);
}

LBC_TEST(divide_rejects_zero_and_inverts) {
    CHECK_ERROR(lbc::divide(rat(1, 2), Rational()), ErrorCode::Invalid, Field::Arithmetic);
    const auto r = lbc::divide(rat(5, 48), rat(4, 5));
    REQUIRE(r.ok());
    CHECK_RATIONAL(r.value(), 25, 192);
}

LBC_TEST(subtract_exact_and_rejects_negative) {
    const auto r = lbc::subtract(Rational::from_integer(8), rat(15, 2));
    REQUIRE(r.ok());
    CHECK_RATIONAL(r.value(), 1, 2);
    const auto zero = lbc::subtract(rat(3, 7), rat(6, 14));
    REQUIRE(zero.ok());
    CHECK_RATIONAL(zero.value(), 0, 1);
    CHECK_ERROR(lbc::subtract(rat(15, 2), Rational::from_integer(8)), ErrorCode::Invalid,
                Field::Arithmetic);
    CHECK_ERROR(lbc::subtract(Rational::from_integer(kMax), rat(1, 2)), ErrorCode::Overflow,
                Field::Arithmetic);
}

LBC_TEST(ceil_to_integer_rounds_up_only_fractions) {
    CHECK_EQ(lbc::ceil_to_integer(rat(15, 2)), 8ULL);
    CHECK_EQ(lbc::ceil_to_integer(rat(16, 2)), 8ULL);
    CHECK_EQ(lbc::ceil_to_integer(Rational()), 0ULL);
    CHECK_EQ(lbc::ceil_to_integer(rat(1, kMax)), 1ULL);
}
