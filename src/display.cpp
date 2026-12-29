#include "lbc/display.hpp"

#include <algorithm>
#include <cmath>

namespace lbc {
namespace display {

double to_double(const Rational& value) noexcept {
    return static_cast<double>(value.numerator()) / static_cast<double>(value.denominator());
}

double bits_per_second(const Rational& bytes_per_second) noexcept {
    return to_double(bytes_per_second) * 8.0;
}

double megabytes_per_second(const Rational& bytes_per_second) noexcept {
    return to_double(bytes_per_second) / 1e6;
}

double gigabytes_per_second(const Rational& bytes_per_second) noexcept {
    return to_double(bytes_per_second) / 1e9;
}

double mebibytes_per_second(const Rational& bytes_per_second) noexcept {
    return to_double(bytes_per_second) / 1048576.0;
}

double milliseconds(const Rational& seconds) noexcept {
    return to_double(seconds) * 1000.0;
}

bool nearly_equal(double a, double b, double relative, double absolute) noexcept {
    if (!std::isfinite(a) || !std::isfinite(b)) {
        return false;
    }
    const double tolerance = std::max(absolute, relative * std::max(std::fabs(a), std::fabs(b)));
    return std::fabs(a - b) <= tolerance;
}

}  // namespace display
}  // namespace lbc
