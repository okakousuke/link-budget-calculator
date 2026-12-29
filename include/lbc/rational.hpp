// 正規化された非負有理数と、オーバーフロー検査付きの整数演算。
// 大小比較は 64bit×64bit→128bit の自前実装で行い、__int128 や浮動小数に依存しない。
#ifndef LBC_RATIONAL_HPP
#define LBC_RATIONAL_HPP

#include <cstdint>

#include "lbc/types.hpp"

namespace lbc {

// 符号なし128bit値（比較・差・表示変換専用）。
struct U128 {
    std::uint64_t hi = 0;
    std::uint64_t lo = 0;
};

U128 mul_wide(std::uint64_t a, std::uint64_t b) noexcept;
int compare_wide(const U128& a, const U128& b) noexcept;
// a >= b を前提とする。
U128 sub_wide(const U128& a, const U128& b) noexcept;
// 表示用。丸めを含む。
double wide_to_double(const U128& v) noexcept;

// 溢れる場合 false を返し、out は変更しない。
bool checked_mul(std::uint64_t a, std::uint64_t b, std::uint64_t& out) noexcept;
bool checked_add(std::uint64_t a, std::uint64_t b, std::uint64_t& out) noexcept;

// 分子・分母は gcd で約分済み、分母は 1 以上。0 は 0/1。
class Rational {
public:
    Rational() = default;

    // 分母 0 は invalid(arithmetic)。
    static Result<Rational> make(std::uint64_t numerator, std::uint64_t denominator);
    static Rational from_integer(std::uint64_t value) noexcept;

    std::uint64_t numerator() const noexcept { return num_; }
    std::uint64_t denominator() const noexcept { return den_; }
    bool is_zero() const noexcept { return num_ == 0; }
    bool is_integer() const noexcept { return den_ == 1; }

private:
    Rational(std::uint64_t numerator, std::uint64_t denominator) noexcept
        : num_(numerator), den_(denominator) {}

    std::uint64_t num_ = 0;
    std::uint64_t den_ = 1;
};

// 厳密比較。x<y で -1、等しければ 0、x>y で 1。
int compare(const Rational& x, const Rational& y) noexcept;
bool operator==(const Rational& x, const Rational& y) noexcept;
bool operator!=(const Rational& x, const Rational& y) noexcept;

// 交差約分してから検査付き乗算。溢れる場合 overflow(arithmetic)。
Result<Rational> multiply(const Rational& x, const Rational& y);
// y が 0 なら invalid(arithmetic)。
Result<Rational> divide(const Rational& x, const Rational& y);
// 結果が負になる場合 invalid(arithmetic)、溢れる場合 overflow(arithmetic)。
Result<Rational> subtract(const Rational& x, const Rational& y);
// ceil(x)。
std::uint64_t ceil_to_integer(const Rational& x) noexcept;

}  // namespace lbc

#endif  // LBC_RATIONAL_HPP
