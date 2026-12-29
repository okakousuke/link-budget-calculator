// 内部用：double で受けた入力を、符号なし整数へ変換する前に検査する。
// 将来の WASM/JS 境界（Number）と同じ経路で NaN/Inf/負値/非整数を拒否するため double を受ける。
#ifndef LBC_SRC_VALIDATE_HPP
#define LBC_SRC_VALIDATE_HPP

#include <cmath>
#include <cstdint>

#include "lbc/types.hpp"

namespace lbc {
namespace detail {

inline Result<std::uint64_t> integer_error(ErrorCode code, Field field, double value) {
    return Result<std::uint64_t>::failure(Error{code, field, value});
}

// [min, max] の整数のみ受理し、それ以外は invalid。max は 2^53 以下であること。
inline Result<std::uint64_t> to_bounded_integer(double value, std::uint64_t min, std::uint64_t max,
                                                Field field) {
    if (!std::isfinite(value)) {
        return integer_error(ErrorCode::Invalid, field, value);
    }
    if (value < static_cast<double>(min)) {
        return integer_error(ErrorCode::Invalid, field, value);
    }
    if (std::floor(value) != value) {
        return integer_error(ErrorCode::Invalid, field, value);
    }
    if (value > static_cast<double>(max)) {
        return integer_error(ErrorCode::Invalid, field, value);
    }
    return Result<std::uint64_t>::success(static_cast<std::uint64_t>(value));
}

// 選択肢型の数値（Gen、lane、ビット数、データbit）。
// 有限な1以上の整数でなければ invalid。整数として妥当でも選択肢外かどうかは呼び出し側で判定し unsupported とする。
inline Result<std::uint64_t> to_positive_choice(double value, Field field) {
    if (!std::isfinite(value) || value < 1.0 || std::floor(value) != value) {
        return integer_error(ErrorCode::Invalid, field, value);
    }
    if (value > 4294967295.0) {
        return integer_error(ErrorCode::Unsupported, field, value);
    }
    return Result<std::uint64_t>::success(static_cast<std::uint64_t>(value));
}

}  // namespace detail
}  // namespace lbc

#endif  // LBC_SRC_VALIDATE_HPP
