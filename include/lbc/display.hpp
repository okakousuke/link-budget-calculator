// 表示専用の変換。判定には使わない（判定は compare.hpp の厳密比較）。
// SI：MB/s = 10^6 B/s、GB/s = 10^9 B/s。MiB/s = 2^20 B/s は別表示。
#ifndef LBC_DISPLAY_HPP
#define LBC_DISPLAY_HPP

#include "lbc/rational.hpp"

namespace lbc {
namespace display {

double to_double(const Rational& value) noexcept;
double bits_per_second(const Rational& bytes_per_second) noexcept;
double megabytes_per_second(const Rational& bytes_per_second) noexcept;
double gigabytes_per_second(const Rational& bytes_per_second) noexcept;
double mebibytes_per_second(const Rational& bytes_per_second) noexcept;
double milliseconds(const Rational& seconds) noexcept;

// 表示値の一致判定：相対 1e-12、0付近は絶対 1e-12。
bool nearly_equal(double a, double b, double relative = 1e-12, double absolute = 1e-12) noexcept;

}  // namespace display
}  // namespace lbc

#endif  // LBC_DISPLAY_HPP
