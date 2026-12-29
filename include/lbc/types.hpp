// 共通型：エラー種別、フィールド識別、結果型、入力上限。
// 計算核は例外を投げず、最初に見つかったエラーを Result で返す。
#ifndef LBC_TYPES_HPP
#define LBC_TYPES_HPP

#include <cstdint>
#include <utility>

namespace lbc {

enum class ErrorCode : std::uint8_t {
    None = 0,
    Invalid = 1,      // 範囲外・不正値（NaN/Inf/負/0/非整数/上限超過/奇数寸法など）
    Unsupported = 2,  // 未対応の色形式・規格・Gen・lane・データbit・parity・stop・ビット数
    Overflow = 3,     // 演算途中の上限超過
};

enum class Field : std::uint8_t {
    None = 0,
    Width,
    Height,
    FpsNumerator,
    FpsDenominator,
    BitDepth,
    ColorFormat,
    Streams,
    ActualBytesPerFrame,
    LinkKind,
    PcieGeneration,
    PcieLanes,
    EthernetMacRate,
    UartBaud,
    UartDataBits,
    UartParity,
    UartStopBits,
    Efficiency,
    ByteCount,
    Arithmetic,  // 入力項目ではなく内部演算（有理数演算・乗算）由来
};

struct Error {
    ErrorCode code = ErrorCode::None;
    Field field = Field::None;
    double value = 0.0;  // 問題となった入力値。内部演算由来のエラーでは 0。
};

// 成功時は value()、失敗時は error() を参照する。失敗時の value() は既定値で、結果として使わない。
template <typename T>
class Result {
public:
    static Result success(T value) {
        Result r;
        r.value_ = std::move(value);
        return r;
    }
    static Result failure(Error error) {
        Result r;
        r.error_ = error;
        return r;
    }

    bool ok() const noexcept { return error_.code == ErrorCode::None; }
    const T& value() const noexcept { return value_; }
    const Error& error() const noexcept { return error_; }

private:
    T value_{};
    Error error_{};
};

const char* to_string(ErrorCode code) noexcept;
const char* to_string(Field field) noexcept;

// 要件 v0.2 / 基本設計 v0.2 の上限。すべて 2^53 以下で double から厳密に表現できる。
namespace limits {
inline constexpr std::uint64_t kMaxDimension = 32768;
inline constexpr std::uint64_t kMaxFps = 1000;
inline constexpr std::uint64_t kMaxFpsDenominator = 1001;
inline constexpr std::uint64_t kMaxFpsNumerator = kMaxFps * kMaxFpsDenominator;
inline constexpr std::uint64_t kMaxStreams = 1024;
inline constexpr std::uint64_t kMaxActualBytesPerFrame = std::uint64_t{1} << 33;
inline constexpr std::uint64_t kMaxEthernetMacRate = 1'600'000'000'000ULL;
inline constexpr std::uint64_t kMaxUartBaud = 100'000'000ULL;
inline constexpr std::uint64_t kMaxUartByteCount = std::uint64_t{1} << 33;
inline constexpr std::uint64_t kMinEfficiencyBasisPoints = 1;
inline constexpr std::uint64_t kMaxEfficiencyBasisPoints = 10000;
}  // namespace limits

}  // namespace lbc

#endif  // LBC_TYPES_HPP
