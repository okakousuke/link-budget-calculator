// C ABI アダプター：バイト配列 ⇔ 既存C++計算核の型変換と境界検査のみを行う。計算・判定はしない。
#include "lbc/c_abi.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>

#include "lbc/compare.hpp"
#include "lbc/display.hpp"
#include "lbc/link.hpp"
#include "lbc/rational.hpp"
#include "lbc/types.hpp"
#include "lbc/video.hpp"

namespace {

static_assert(std::numeric_limits<unsigned char>::digits == 8, "8-bit bytes required");
static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559,
              "IEEE 754 binary64 double required");

// 入力列挙は u32 のまま計算核へ渡し、範囲外は計算核が Unsupported にする。そのため値の一致を固定する。
static_assert(static_cast<std::uint32_t>(lbc::ColorFormat::Rgb444) == LBC_ABI_COLOR_RGB444, "");
static_assert(static_cast<std::uint32_t>(lbc::ColorFormat::Yuv422) == LBC_ABI_COLOR_YUV422, "");
static_assert(static_cast<std::uint32_t>(lbc::ColorFormat::Yuv420) == LBC_ABI_COLOR_YUV420, "");
static_assert(static_cast<std::uint32_t>(lbc::LinkKind::Pcie) == LBC_ABI_LINK_PCIE, "");
static_assert(static_cast<std::uint32_t>(lbc::LinkKind::Ethernet) == LBC_ABI_LINK_ETHERNET, "");
static_assert(static_cast<std::uint32_t>(lbc::LinkKind::Uart) == LBC_ABI_LINK_UART, "");
static_assert(static_cast<std::uint32_t>(lbc::UartParity::None) == LBC_ABI_PARITY_NONE, "");
static_assert(static_cast<std::uint32_t>(lbc::UartParity::Even) == LBC_ABI_PARITY_EVEN, "");
static_assert(static_cast<std::uint32_t>(lbc::UartParity::Odd) == LBC_ABI_PARITY_ODD, "");

// 出力側は計算核の列挙値に依存せず、明示的に対応付ける（追加時は -Wswitch で気付ける）。
std::uint32_t map_code(lbc::ErrorCode code) noexcept {
    switch (code) {
        case lbc::ErrorCode::None: return LBC_ABI_OK;
        case lbc::ErrorCode::Invalid: return LBC_ABI_ERR_INVALID;
        case lbc::ErrorCode::Unsupported: return LBC_ABI_ERR_UNSUPPORTED;
        case lbc::ErrorCode::Overflow: return LBC_ABI_ERR_OVERFLOW;
    }
    return LBC_ABI_ERR_INVALID;
}

std::uint32_t map_field(lbc::Field field) noexcept {
    switch (field) {
        case lbc::Field::None: return LBC_ABI_FIELD_NONE;
        case lbc::Field::Width: return LBC_ABI_FIELD_WIDTH;
        case lbc::Field::Height: return LBC_ABI_FIELD_HEIGHT;
        case lbc::Field::FpsNumerator: return LBC_ABI_FIELD_FPS_NUMERATOR;
        case lbc::Field::FpsDenominator: return LBC_ABI_FIELD_FPS_DENOMINATOR;
        case lbc::Field::BitDepth: return LBC_ABI_FIELD_BIT_DEPTH;
        case lbc::Field::ColorFormat: return LBC_ABI_FIELD_COLOR_FORMAT;
        case lbc::Field::Streams: return LBC_ABI_FIELD_STREAMS;
        case lbc::Field::ActualBytesPerFrame: return LBC_ABI_FIELD_ACTUAL_BYTES_PER_FRAME;
        case lbc::Field::LinkKind: return LBC_ABI_FIELD_LINK_KIND;
        case lbc::Field::PcieGeneration: return LBC_ABI_FIELD_PCIE_GENERATION;
        case lbc::Field::PcieLanes: return LBC_ABI_FIELD_PCIE_LANES;
        case lbc::Field::EthernetMacRate: return LBC_ABI_FIELD_ETHERNET_MAC_RATE;
        case lbc::Field::UartBaud: return LBC_ABI_FIELD_UART_BAUD;
        case lbc::Field::UartDataBits: return LBC_ABI_FIELD_UART_DATA_BITS;
        case lbc::Field::UartParity: return LBC_ABI_FIELD_UART_PARITY;
        case lbc::Field::UartStopBits: return LBC_ABI_FIELD_UART_STOP_BITS;
        case lbc::Field::Efficiency: return LBC_ABI_FIELD_EFFICIENCY;
        case lbc::Field::ByteCount: return LBC_ABI_FIELD_BYTE_COUNT;
        case lbc::Field::Arithmetic: return LBC_ABI_FIELD_ARITHMETIC;
    }
    return LBC_ABI_FIELD_NONE;
}

std::uint32_t map_verdict(lbc::Verdict verdict) noexcept {
    switch (verdict) {
        case lbc::Verdict::Fits: return LBC_ABI_VERDICT_FITS;
        case lbc::Verdict::Exceeds: return LBC_ABI_VERDICT_EXCEEDS;
    }
    return LBC_ABI_VERDICT_NONE;
}

// ローカルの固定長バイト列。境界検査後にだけ呼び出し側メモリと一括コピーする。
template <std::size_t N>
class Bytes {
public:
    unsigned char* data() noexcept { return bytes_.data(); }
    const unsigned char* data() const noexcept { return bytes_.data(); }

    std::uint32_t u32(std::size_t offset) const noexcept {
        std::uint32_t v = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            v |= static_cast<std::uint32_t>(bytes_[offset + i]) << (8 * i);
        }
        return v;
    }
    double f64(std::size_t offset) const noexcept {
        std::uint64_t bits = 0;
        for (std::size_t i = 0; i < 8; ++i) {
            bits |= static_cast<std::uint64_t>(bytes_[offset + i]) << (8 * i);
        }
        double v = 0.0;
        std::memcpy(&v, &bits, sizeof v);
        return v;
    }

    void put_u32(std::size_t offset, std::uint32_t v) noexcept {
        for (std::size_t i = 0; i < 4; ++i) {
            bytes_[offset + i] = static_cast<unsigned char>((v >> (8 * i)) & 0xFFU);
        }
    }
    void put_i32(std::size_t offset, std::int32_t v) noexcept {
        put_u32(offset, static_cast<std::uint32_t>(v));
    }
    void put_u64(std::size_t offset, std::uint64_t v) noexcept {
        for (std::size_t i = 0; i < 8; ++i) {
            bytes_[offset + i] = static_cast<unsigned char>((v >> (8 * i)) & 0xFFU);
        }
    }
    void put_f64(std::size_t offset, double v) noexcept {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &v, sizeof bits);
        put_u64(offset, bits);
    }
    void put_ratio(std::size_t offset, const lbc::Rational& v) noexcept {
        put_u64(offset, v.numerator());
        put_u64(offset + 8, v.denominator());
    }
    void put_display_rates(std::size_t offset, const lbc::Rational& v) noexcept {
        put_f64(offset + LBC_ABI_DISPLAY_BITS_PER_SECOND, lbc::display::bits_per_second(v));
        put_f64(offset + LBC_ABI_DISPLAY_MB_PER_SECOND, lbc::display::megabytes_per_second(v));
        put_f64(offset + LBC_ABI_DISPLAY_GB_PER_SECOND, lbc::display::gigabytes_per_second(v));
        put_f64(offset + LBC_ABI_DISPLAY_MIB_PER_SECOND, lbc::display::mebibytes_per_second(v));
    }

private:
    std::array<unsigned char, N> bytes_{};
};

template <std::size_t N>
void put_header(Bytes<N>& out, std::uint32_t code, std::uint32_t field, double value) noexcept {
    out.put_u32(LBC_ABI_HEADER_ABI_VERSION, LBC_ABI_VERSION);
    out.put_u32(LBC_ABI_HEADER_STRUCT_SIZE, static_cast<std::uint32_t>(N));
    out.put_u32(LBC_ABI_HEADER_ERROR_CODE, code);
    out.put_u32(LBC_ABI_HEADER_ERROR_FIELD, field);
    out.put_f64(LBC_ABI_HEADER_ERROR_VALUE, value);
}

// 書込安全を確認済みの出力へ、ヘッダ＋成功部全0を書く。
template <std::size_t N>
std::uint32_t write_failure(void* output, std::uint32_t code, std::uint32_t field = LBC_ABI_FIELD_NONE,
                            double value = 0.0) noexcept {
    Bytes<N> out;
    put_header(out, code, field, value);
    std::memcpy(output, out.data(), N);
    return code;
}

template <std::size_t N>
std::uint32_t write_core_failure(void* output, const lbc::Error& error) noexcept {
    return write_failure<N>(output, map_code(error.code), map_field(error.field), error.value);
}

// [address, address + size) がアドレス空間に収まるか。
bool range_is_valid(std::uintptr_t address, std::size_t size) noexcept {
    return size <= std::numeric_limits<std::uintptr_t>::max() - address;
}

// 境界検査：出力の安全 → 入力NULL → 範囲・重複 → 入力外側長 → struct_size → 版。
// 書込安全を確認できない失敗では output に触れない。成功時だけ in に入力を写す。
template <std::size_t InputSize, std::size_t OutputSize>
std::uint32_t load_input(const void* input, std::size_t input_size, void* output,
                         std::size_t output_size, Bytes<InputSize>& in) noexcept {
    if (output == nullptr) {
        return LBC_ABI_ERR_NULL;
    }
    if (output_size < OutputSize) {
        return LBC_ABI_ERR_SIZE;
    }
    const auto out_begin = reinterpret_cast<std::uintptr_t>(output);
    if (!range_is_valid(out_begin, output_size)) {
        return LBC_ABI_ERR_OVERLAP;
    }
    if (input == nullptr) {
        return write_failure<OutputSize>(output, LBC_ABI_ERR_NULL);
    }
    const auto in_begin = reinterpret_cast<std::uintptr_t>(input);
    if (!range_is_valid(in_begin, input_size)) {
        return LBC_ABI_ERR_OVERLAP;
    }
    // 宣言された外側の長さ全体で判定する。長さ0の入力は範囲なし。
    if (input_size != 0 && in_begin < out_begin + output_size &&
        out_begin < in_begin + input_size) {
        return LBC_ABI_ERR_OVERLAP;
    }
    if (input_size < InputSize) {
        return write_failure<OutputSize>(output, LBC_ABI_ERR_SIZE);
    }

    std::memcpy(in.data(), input, InputSize);
    // 版とサイズの位置は両入力で共通。
    static_assert(LBC_ABI_ASSESS_IN_ABI_VERSION == LBC_ABI_UART_IN_ABI_VERSION, "");
    static_assert(LBC_ABI_ASSESS_IN_STRUCT_SIZE == LBC_ABI_UART_IN_STRUCT_SIZE, "");
    if (in.u32(LBC_ABI_ASSESS_IN_STRUCT_SIZE) != InputSize) {
        return write_failure<OutputSize>(output, LBC_ABI_ERR_SIZE);
    }
    if (in.u32(LBC_ABI_ASSESS_IN_ABI_VERSION) != LBC_ABI_VERSION) {
        return write_failure<OutputSize>(output, LBC_ABI_ERR_VERSION);
    }
    return LBC_ABI_OK;
}

}  // namespace

extern "C" {

uint32_t lbc_abi_version(void) noexcept { return LBC_ABI_VERSION; }
uint32_t lbc_sizeof_assess_input(void) noexcept { return LBC_ABI_ASSESS_INPUT_SIZE; }
uint32_t lbc_sizeof_assess_output(void) noexcept { return LBC_ABI_ASSESS_OUTPUT_SIZE; }
uint32_t lbc_sizeof_uart_input(void) noexcept { return LBC_ABI_UART_INPUT_SIZE; }
uint32_t lbc_sizeof_uart_output(void) noexcept { return LBC_ABI_UART_OUTPUT_SIZE; }

uint32_t lbc_assess(const void* input, size_t input_size, void* output,
                    size_t output_size) noexcept {
    constexpr std::size_t kOut = LBC_ABI_ASSESS_OUTPUT_SIZE;
    Bytes<LBC_ABI_ASSESS_INPUT_SIZE> in;
    const std::uint32_t status =
        load_input<LBC_ABI_ASSESS_INPUT_SIZE, kOut>(input, input_size, output, output_size, in);
    if (status != LBC_ABI_OK) {
        return status;
    }
    if (in.u32(LBC_ABI_ASSESS_IN_RESERVED0) != 0 || in.u32(LBC_ABI_ASSESS_IN_RESERVED1) != 0) {
        return write_failure<kOut>(output, LBC_ABI_ERR_RESERVED);
    }
    const std::uint32_t has_actual = in.u32(LBC_ABI_ASSESS_IN_HAS_ACTUAL);
    if (has_actual > 1) {
        return write_failure<kOut>(output, LBC_ABI_ERR_HAS_ACTUAL);
    }

    lbc::VideoInput video;
    video.width = in.f64(LBC_ABI_ASSESS_IN_WIDTH);
    video.height = in.f64(LBC_ABI_ASSESS_IN_HEIGHT);
    video.fps_numerator = in.f64(LBC_ABI_ASSESS_IN_FPS_NUMERATOR);
    video.fps_denominator = in.f64(LBC_ABI_ASSESS_IN_FPS_DENOMINATOR);
    video.bit_depth = in.f64(LBC_ABI_ASSESS_IN_BIT_DEPTH);
    video.color_format = static_cast<lbc::ColorFormat>(in.u32(LBC_ABI_ASSESS_IN_COLOR_FORMAT));
    video.streams = in.f64(LBC_ABI_ASSESS_IN_STREAMS);
    video.has_actual_bytes_per_frame = has_actual == 1;
    video.actual_bytes_per_frame = in.f64(LBC_ABI_ASSESS_IN_ACTUAL_BYTES_PER_FRAME);

    lbc::LinkInput link;
    link.kind = static_cast<lbc::LinkKind>(in.u32(LBC_ABI_ASSESS_IN_LINK_KIND));
    link.pcie.generation = in.f64(LBC_ABI_ASSESS_IN_PCIE_GENERATION);
    link.pcie.lanes = in.f64(LBC_ABI_ASSESS_IN_PCIE_LANES);
    link.ethernet.mac_rate_bits_per_second = in.f64(LBC_ABI_ASSESS_IN_ETHERNET_MAC_RATE);
    link.uart.baud = in.f64(LBC_ABI_ASSESS_IN_UART_BAUD);
    link.uart.data_bits = in.f64(LBC_ABI_ASSESS_IN_UART_DATA_BITS);
    link.uart.parity = static_cast<lbc::UartParity>(in.u32(LBC_ABI_ASSESS_IN_UART_PARITY));
    link.uart.stop_bits = in.f64(LBC_ABI_ASSESS_IN_UART_STOP_BITS);

    const lbc::Result<lbc::Assessment> result =
        lbc::assess(video, link, in.f64(LBC_ABI_ASSESS_IN_EFFICIENCY_BP));
    if (!result.ok()) {
        return write_core_failure<kOut>(output, result.error());
    }

    const lbc::VideoResult& v = result.value().video;
    const lbc::LinkCapacity& l = result.value().link;
    const lbc::Comparison& c = result.value().comparison;

    Bytes<kOut> out;
    put_header(out, LBC_ABI_OK, LBC_ABI_FIELD_NONE, 0.0);
    out.put_u32(LBC_ABI_HEADER_VERDICT, map_verdict(c.verdict));
    out.put_i32(LBC_ABI_HEADER_ORDERING, static_cast<std::int32_t>(c.ordering));

    out.put_u64(LBC_ABI_ASSESS_OUT_WIDTH, v.width);
    out.put_u64(LBC_ABI_ASSESS_OUT_HEIGHT, v.height);
    out.put_u64(LBC_ABI_ASSESS_OUT_BIT_DEPTH, v.bit_depth);
    out.put_u64(LBC_ABI_ASSESS_OUT_STREAMS, v.streams);
    out.put_u32(LBC_ABI_ASSESS_OUT_COLOR_FORMAT, static_cast<std::uint32_t>(v.color_format));
    out.put_u32(LBC_ABI_ASSESS_OUT_HAS_ACTUAL, v.has_actual_bytes_per_frame ? 1U : 0U);
    out.put_ratio(LBC_ABI_ASSESS_OUT_FPS, v.fps);
    out.put_u64(LBC_ABI_ASSESS_OUT_SAMPLES_PER_FRAME, v.samples_per_frame);
    out.put_u64(LBC_ABI_ASSESS_OUT_IDEAL_BITS_PER_FRAME, v.ideal_bits_per_frame);
    out.put_ratio(LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_FRAME, v.ideal_bytes_per_frame);
    out.put_u64(LBC_ABI_ASSESS_OUT_MINIMUM_BYTES_PER_FRAME, v.minimum_bytes_per_frame);
    out.put_u64(LBC_ABI_ASSESS_OUT_ACTUAL_BYTES_PER_FRAME, v.actual_bytes_per_frame);
    out.put_u64(LBC_ABI_ASSESS_OUT_COMPARISON_BYTES_PER_FRAME, v.comparison_bytes_per_frame);
    out.put_ratio(LBC_ABI_ASSESS_OUT_COMPARISON_MINUS_IDEAL,
                  v.comparison_minus_ideal_bytes_per_frame);
    out.put_ratio(LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_SECOND, v.ideal_bytes_per_second);
    out.put_ratio(LBC_ABI_ASSESS_OUT_REQUIRED_BYTES_PER_SECOND, c.required_bytes_per_second);

    // 未選択方式の項目は計算核の既定値（u64=0、有理数=0/1、parity=0）がそのまま入る。
    out.put_u32(LBC_ABI_ASSESS_OUT_LINK_KIND, static_cast<std::uint32_t>(l.kind));
    out.put_u32(LBC_ABI_ASSESS_OUT_UART_PARITY, static_cast<std::uint32_t>(l.uart_parity));
    out.put_u64(LBC_ABI_ASSESS_OUT_PCIE_GENERATION, l.pcie_generation);
    out.put_u64(LBC_ABI_ASSESS_OUT_PCIE_LANES, l.pcie_lanes);
    out.put_u64(LBC_ABI_ASSESS_OUT_PCIE_TRANSFERS_PER_SECOND,
                l.pcie_transfers_per_second_per_lane);
    out.put_ratio(LBC_ABI_ASSESS_OUT_PCIE_ENCODING_EFFICIENCY, l.pcie_encoding_efficiency);
    out.put_u64(LBC_ABI_ASSESS_OUT_ETHERNET_MAC_RATE, l.ethernet_mac_rate_bits_per_second);
    out.put_u64(LBC_ABI_ASSESS_OUT_UART_BAUD, l.uart_baud);
    out.put_u64(LBC_ABI_ASSESS_OUT_UART_FRAME_BITS, l.uart_frame_bits);
    out.put_u64(LBC_ABI_ASSESS_OUT_UART_STOP_BITS, l.uart_stop_bits);
    out.put_ratio(LBC_ABI_ASSESS_OUT_THEORETICAL_BYTES_PER_SECOND, l.theoretical_bytes_per_second);
    out.put_u64(LBC_ABI_ASSESS_OUT_EFFICIENCY_BP, result.value().efficiency_basis_points);
    out.put_ratio(LBC_ABI_ASSESS_OUT_USABLE_BYTES_PER_SECOND, c.usable_bytes_per_second);
    out.put_f64(LBC_ABI_ASSESS_OUT_UTILIZATION_PERCENT, c.utilization_percent);
    out.put_f64(LBC_ABI_ASSESS_OUT_HEADROOM_PERCENT, c.headroom_percent);

    out.put_display_rates(LBC_ABI_ASSESS_OUT_DISPLAY_IDEAL, v.ideal_bytes_per_second);
    out.put_display_rates(LBC_ABI_ASSESS_OUT_DISPLAY_REQUIRED, c.required_bytes_per_second);
    out.put_display_rates(LBC_ABI_ASSESS_OUT_DISPLAY_THEORETICAL, l.theoretical_bytes_per_second);
    out.put_display_rates(LBC_ABI_ASSESS_OUT_DISPLAY_USABLE, c.usable_bytes_per_second);

    std::memcpy(output, out.data(), kOut);
    return LBC_ABI_OK;
}

uint32_t lbc_uart_time(const void* input, size_t input_size, void* output,
                       size_t output_size) noexcept {
    constexpr std::size_t kOut = LBC_ABI_UART_OUTPUT_SIZE;
    Bytes<LBC_ABI_UART_INPUT_SIZE> in;
    const std::uint32_t status =
        load_input<LBC_ABI_UART_INPUT_SIZE, kOut>(input, input_size, output, output_size, in);
    if (status != LBC_ABI_OK) {
        return status;
    }
    if (in.u32(LBC_ABI_UART_IN_RESERVED0) != 0) {
        return write_failure<kOut>(output, LBC_ABI_ERR_RESERVED);
    }

    lbc::UartInput uart;
    uart.baud = in.f64(LBC_ABI_UART_IN_BAUD);
    uart.data_bits = in.f64(LBC_ABI_UART_IN_DATA_BITS);
    uart.parity = static_cast<lbc::UartParity>(in.u32(LBC_ABI_UART_IN_PARITY));
    uart.stop_bits = in.f64(LBC_ABI_UART_IN_STOP_BITS);

    const lbc::Result<lbc::UartTransferTime> result = lbc::uart_transfer_time(
        uart, in.f64(LBC_ABI_UART_IN_BYTE_COUNT), in.f64(LBC_ABI_UART_IN_EFFICIENCY_BP));
    if (!result.ok()) {
        return write_core_failure<kOut>(output, result.error());
    }

    const lbc::UartTransferTime& t = result.value();
    Bytes<kOut> out;
    put_header(out, LBC_ABI_OK, LBC_ABI_FIELD_NONE, 0.0);
    out.put_u64(LBC_ABI_UART_OUT_BYTE_COUNT, t.byte_count);
    out.put_u64(LBC_ABI_UART_OUT_FRAME_BITS, t.frame_bits);
    out.put_u64(LBC_ABI_UART_OUT_EFFICIENCY_BP, t.efficiency_basis_points);
    out.put_ratio(LBC_ABI_UART_OUT_THEORETICAL_SECONDS, t.theoretical_seconds);
    out.put_ratio(LBC_ABI_UART_OUT_ESTIMATED_SECONDS, t.estimated_seconds);
    out.put_f64(LBC_ABI_UART_OUT_THEORETICAL_MS, lbc::display::milliseconds(t.theoretical_seconds));
    out.put_f64(LBC_ABI_UART_OUT_ESTIMATED_MS, lbc::display::milliseconds(t.estimated_seconds));

    std::memcpy(output, out.data(), kOut);
    return LBC_ABI_OK;
}

}  // extern "C"
