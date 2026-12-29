// C ABI と直接C++呼出しの差分比較、レイアウト、計算核側の到達性。
// 比較側のオフセットは設計 v0.4〜v0.6 の数値を直接書き、ヘッダ定数は配置試験で別に照合する。
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "abi_test_util.h"
#include "lbc/c_abi.h"
#include "test_support.hpp"

using lbc::ColorFormat;
using lbc::ErrorCode;
using lbc::Field;
using lbc::LinkKind;
using lbc::Rational;
using lbc::UartParity;

namespace {

using AssessIn = std::array<unsigned char, 144>;
using AssessOut = std::array<unsigned char, 456>;
using UartIn = std::array<unsigned char, 56>;
using UartOut = std::array<unsigned char, 104>;

struct Case {
    lbc::VideoInput video;
    lbc::LinkInput link;
    double efficiency_bp = 10000;
};

struct UartCase {
    lbc::UartInput uart;
    double byte_count = 1;
    double efficiency_bp = 10000;
};

AssessIn encode(const Case& c) {
    AssessIn b{};
    unsigned char* p = b.data();
    abi_set_u32(p, 0, 1);
    abi_set_u32(p, 4, 144);
    abi_set_u32(p, 8, static_cast<std::uint32_t>(c.video.color_format));
    abi_set_u32(p, 12, static_cast<std::uint32_t>(c.link.kind));
    abi_set_u32(p, 16, c.video.has_actual_bytes_per_frame ? 1U : 0U);
    abi_set_u32(p, 20, static_cast<std::uint32_t>(c.link.uart.parity));
    const double values[14] = {
        c.video.width,       c.video.height,    c.video.fps_numerator,
        c.video.fps_denominator, c.video.bit_depth, c.video.streams,
        c.video.actual_bytes_per_frame, c.link.pcie.generation, c.link.pcie.lanes,
        c.link.ethernet.mac_rate_bits_per_second, c.link.uart.baud, c.link.uart.data_bits,
        c.link.uart.stop_bits, c.efficiency_bp};
    for (std::size_t i = 0; i < 14; ++i) {
        abi_set_f64(p, 32 + 8 * i, values[i]);
    }
    return b;
}

UartIn encode(const UartCase& c) {
    UartIn b{};
    unsigned char* p = b.data();
    abi_set_u32(p, 0, 1);
    abi_set_u32(p, 4, 56);
    abi_set_u32(p, 8, static_cast<std::uint32_t>(c.uart.parity));
    const double values[5] = {c.uart.baud, c.uart.data_bits, c.uart.stop_bits, c.byte_count,
                              c.efficiency_bp};
    for (std::size_t i = 0; i < 5; ++i) {
        abi_set_f64(p, 16 + 8 * i, values[i]);
    }
    return b;
}

void check_ratio(const unsigned char* p, std::size_t at, const Rational& expected) {
    CHECK_EQ(abi_u64(p, at), expected.numerator());
    CHECK_EQ(abi_u64(p, at + 8), expected.denominator());
}

void check_f64_bits(const unsigned char* p, std::size_t at, double expected) {
    CHECK_EQ(abi_u64(p, at), abi_bits(expected));
}

void check_failure(const unsigned char* p, std::uint32_t size, std::uint32_t rc,
                   const lbc::Error& e) {
    CHECK_EQ(rc, static_cast<std::uint32_t>(e.code));
    CHECK_EQ(abi_u32(p, 0), 1U);
    CHECK_EQ(abi_u32(p, 4), size);
    CHECK_EQ(abi_u32(p, 8), static_cast<std::uint32_t>(e.code));
    CHECK_EQ(abi_u32(p, 12), static_cast<std::uint32_t>(e.field));
    CHECK(abi_all(p, 16, 24, 0) != 0);
    if (std::isnan(e.value)) {
        CHECK(std::isnan(abi_f64(p, 24)));
    } else {
        check_f64_bits(p, 24, e.value);
    }
    CHECK(abi_all(p, 32, size, 0) != 0);
}

// 1ケースを直接C++とABIの両方で評価し、全項目を比較する。成功なら true。
bool compare_assess(const Case& c) {
    const AssessIn in = encode(c);
    AssessOut out;
    out.fill(0xDB);
    const std::uint32_t rc = lbc_assess(in.data(), in.size(), out.data(), out.size());
    const auto direct = lbc::assess(c.video, c.link, c.efficiency_bp);
    const unsigned char* p = out.data();
    if (!direct.ok()) {
        check_failure(p, 456, rc, direct.error());
        return false;
    }
    const lbc::VideoResult& v = direct.value().video;
    const lbc::LinkCapacity& l = direct.value().link;
    const lbc::Comparison& cmp = direct.value().comparison;

    CHECK_EQ(rc, 0U);
    CHECK_EQ(abi_u32(p, 0), 1U);
    CHECK_EQ(abi_u32(p, 4), 456U);
    CHECK_EQ(abi_u32(p, 8), 0U);
    CHECK_EQ(abi_u32(p, 12), 0U);
    CHECK_EQ(abi_u32(p, 16), static_cast<std::uint32_t>(cmp.verdict));
    CHECK_EQ(abi_u32(p, 20), static_cast<std::uint32_t>(static_cast<std::int32_t>(cmp.ordering)));
    CHECK_EQ(abi_u64(p, 24), 0ULL);
    CHECK_EQ(abi_u64(p, 32), v.width);
    CHECK_EQ(abi_u64(p, 40), v.height);
    CHECK_EQ(abi_u64(p, 48), v.bit_depth);
    CHECK_EQ(abi_u64(p, 56), v.streams);
    CHECK_EQ(abi_u32(p, 64), static_cast<std::uint32_t>(v.color_format));
    CHECK_EQ(abi_u32(p, 68), v.has_actual_bytes_per_frame ? 1U : 0U);
    check_ratio(p, 72, v.fps);
    CHECK_EQ(abi_u64(p, 88), v.samples_per_frame);
    CHECK_EQ(abi_u64(p, 96), v.ideal_bits_per_frame);
    check_ratio(p, 104, v.ideal_bytes_per_frame);
    CHECK_EQ(abi_u64(p, 120), v.minimum_bytes_per_frame);
    CHECK_EQ(abi_u64(p, 128), v.actual_bytes_per_frame);
    CHECK_EQ(abi_u64(p, 136), v.comparison_bytes_per_frame);
    check_ratio(p, 144, v.comparison_minus_ideal_bytes_per_frame);
    check_ratio(p, 160, v.ideal_bytes_per_second);
    // required は video と comparison の両方と一致すること（出力では重複させない前提の確認）。
    check_ratio(p, 176, v.required_bytes_per_second);
    check_ratio(p, 176, cmp.required_bytes_per_second);
    CHECK_EQ(abi_u32(p, 192), static_cast<std::uint32_t>(l.kind));
    CHECK_EQ(abi_u32(p, 196), static_cast<std::uint32_t>(l.uart_parity));
    CHECK_EQ(abi_u64(p, 200), l.pcie_generation);
    CHECK_EQ(abi_u64(p, 208), l.pcie_lanes);
    CHECK_EQ(abi_u64(p, 216), l.pcie_transfers_per_second_per_lane);
    check_ratio(p, 224, l.pcie_encoding_efficiency);
    CHECK_EQ(abi_u64(p, 240), l.ethernet_mac_rate_bits_per_second);
    CHECK_EQ(abi_u64(p, 248), l.uart_baud);
    CHECK_EQ(abi_u64(p, 256), l.uart_frame_bits);
    CHECK_EQ(abi_u64(p, 264), l.uart_stop_bits);
    check_ratio(p, 272, l.theoretical_bytes_per_second);
    CHECK_EQ(abi_u64(p, 288), direct.value().efficiency_basis_points);
    check_ratio(p, 296, cmp.usable_bytes_per_second);
    check_f64_bits(p, 312, cmp.utilization_percent);
    check_f64_bits(p, 320, cmp.headroom_percent);

    const Rational rates[4] = {v.ideal_bytes_per_second, cmp.required_bytes_per_second,
                               l.theoretical_bytes_per_second, cmp.usable_bytes_per_second};
    for (std::size_t i = 0; i < 4; ++i) {
        const std::size_t at = 328 + 32 * i;
        check_f64_bits(p, at, lbc::display::bits_per_second(rates[i]));
        check_f64_bits(p, at + 8, lbc::display::megabytes_per_second(rates[i]));
        check_f64_bits(p, at + 16, lbc::display::gigabytes_per_second(rates[i]));
        check_f64_bits(p, at + 24, lbc::display::mebibytes_per_second(rates[i]));
        // ABI上の正確値から試験側で独立に換算した値とも許容差内で一致する。
        static const std::size_t exact_at[4] = {160, 176, 272, 296};
        const long double exact = static_cast<long double>(abi_u64(p, exact_at[i])) /
                                  static_cast<long double>(abi_u64(p, exact_at[i] + 8));
        CHECK_NEAR(abi_f64(p, at), static_cast<double>(exact * 8.0L));
        CHECK_NEAR(abi_f64(p, at + 8), static_cast<double>(exact / 1e6L));
        CHECK_NEAR(abi_f64(p, at + 16), static_cast<double>(exact / 1e9L));
        CHECK_NEAR(abi_f64(p, at + 24), static_cast<double>(exact / 1048576.0L));
    }
    return true;
}

bool compare_uart(const UartCase& c) {
    const UartIn in = encode(c);
    UartOut out;
    out.fill(0xDB);
    const std::uint32_t rc = lbc_uart_time(in.data(), in.size(), out.data(), out.size());
    const auto direct = lbc::uart_transfer_time(c.uart, c.byte_count, c.efficiency_bp);
    const unsigned char* p = out.data();
    if (!direct.ok()) {
        check_failure(p, 104, rc, direct.error());
        return false;
    }
    const lbc::UartTransferTime& t = direct.value();
    CHECK_EQ(rc, 0U);
    CHECK_EQ(abi_u32(p, 0), 1U);
    CHECK_EQ(abi_u32(p, 4), 104U);
    CHECK(abi_all(p, 8, 32, 0) != 0);
    CHECK_EQ(abi_u64(p, 32), t.byte_count);
    CHECK_EQ(abi_u64(p, 40), t.frame_bits);
    CHECK_EQ(abi_u64(p, 48), t.efficiency_basis_points);
    check_ratio(p, 56, t.theoretical_seconds);
    check_ratio(p, 72, t.estimated_seconds);
    check_f64_bits(p, 88, lbc::display::milliseconds(t.theoretical_seconds));
    check_f64_bits(p, 96, lbc::display::milliseconds(t.estimated_seconds));
    return true;
}

Case base_case() {
    Case c;
    c.video = lbct::video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444);
    c.link = lbct::pcie_link(2, 1);
    c.efficiency_bp = 8000;
    return c;
}

struct Slot {
    std::size_t offset;
    std::size_t size;
};

// 先頭から隙間・重複なく total まで並び、各項目が自然境界にあること。
void check_tiling(const std::vector<Slot>& slots, std::size_t total) {
    std::size_t next = 0;
    for (const Slot& s : slots) {
        CHECK_EQ(s.offset, next);
        CHECK_EQ(s.offset % (s.size == 4 ? 4U : 8U), 0U);
        next = s.offset + s.size;
    }
    CHECK_EQ(next, total);
}

struct Pair {
    std::size_t actual;
    std::size_t expected;
};
void check_pairs(const std::vector<Pair>& pairs) {
    for (const Pair& p : pairs) {
        CHECK_EQ(p.actual, p.expected);
    }
}

const double kSpecial[] = {std::numeric_limits<double>::quiet_NaN(),
                           -std::numeric_limits<double>::quiet_NaN(),
                           std::numeric_limits<double>::infinity(),
                           -std::numeric_limits<double>::infinity(),
                           0.0,
                           -0.0,
                           -1.0,
                           0.5,
                           1.5,
                           3.0,
                           std::numeric_limits<double>::denorm_min(),
                           std::nextafter(1.0, 0.0),
                           4294967295.0,
                           4294967296.0,
                           9007199254740993.0,
                           1e300,
                           std::numeric_limits<double>::max()};

}  // namespace

// ABI02：ヘッダ定数が設計のオフセットと一致し、重複・欠落がない
LBC_TEST(abi02_layout) {
    check_tiling({{LBC_ABI_HEADER_ABI_VERSION, 4},
                  {LBC_ABI_HEADER_STRUCT_SIZE, 4},
                  {LBC_ABI_HEADER_ERROR_CODE, 4},
                  {LBC_ABI_HEADER_ERROR_FIELD, 4},
                  {LBC_ABI_HEADER_VERDICT, 4},
                  {LBC_ABI_HEADER_ORDERING, 4},
                  {LBC_ABI_HEADER_ERROR_VALUE, 8}},
                 32);
    check_tiling({{LBC_ABI_ASSESS_IN_ABI_VERSION, 4},
                  {LBC_ABI_ASSESS_IN_STRUCT_SIZE, 4},
                  {LBC_ABI_ASSESS_IN_COLOR_FORMAT, 4},
                  {LBC_ABI_ASSESS_IN_LINK_KIND, 4},
                  {LBC_ABI_ASSESS_IN_HAS_ACTUAL, 4},
                  {LBC_ABI_ASSESS_IN_UART_PARITY, 4},
                  {LBC_ABI_ASSESS_IN_RESERVED0, 4},
                  {LBC_ABI_ASSESS_IN_RESERVED1, 4},
                  {LBC_ABI_ASSESS_IN_WIDTH, 8},
                  {LBC_ABI_ASSESS_IN_HEIGHT, 8},
                  {LBC_ABI_ASSESS_IN_FPS_NUMERATOR, 8},
                  {LBC_ABI_ASSESS_IN_FPS_DENOMINATOR, 8},
                  {LBC_ABI_ASSESS_IN_BIT_DEPTH, 8},
                  {LBC_ABI_ASSESS_IN_STREAMS, 8},
                  {LBC_ABI_ASSESS_IN_ACTUAL_BYTES_PER_FRAME, 8},
                  {LBC_ABI_ASSESS_IN_PCIE_GENERATION, 8},
                  {LBC_ABI_ASSESS_IN_PCIE_LANES, 8},
                  {LBC_ABI_ASSESS_IN_ETHERNET_MAC_RATE, 8},
                  {LBC_ABI_ASSESS_IN_UART_BAUD, 8},
                  {LBC_ABI_ASSESS_IN_UART_DATA_BITS, 8},
                  {LBC_ABI_ASSESS_IN_UART_STOP_BITS, 8},
                  {LBC_ABI_ASSESS_IN_EFFICIENCY_BP, 8}},
                 144);
    check_tiling({{0, 32},
                  {LBC_ABI_ASSESS_OUT_WIDTH, 8},
                  {LBC_ABI_ASSESS_OUT_HEIGHT, 8},
                  {LBC_ABI_ASSESS_OUT_BIT_DEPTH, 8},
                  {LBC_ABI_ASSESS_OUT_STREAMS, 8},
                  {LBC_ABI_ASSESS_OUT_COLOR_FORMAT, 4},
                  {LBC_ABI_ASSESS_OUT_HAS_ACTUAL, 4},
                  {LBC_ABI_ASSESS_OUT_FPS, 16},
                  {LBC_ABI_ASSESS_OUT_SAMPLES_PER_FRAME, 8},
                  {LBC_ABI_ASSESS_OUT_IDEAL_BITS_PER_FRAME, 8},
                  {LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_FRAME, 16},
                  {LBC_ABI_ASSESS_OUT_MINIMUM_BYTES_PER_FRAME, 8},
                  {LBC_ABI_ASSESS_OUT_ACTUAL_BYTES_PER_FRAME, 8},
                  {LBC_ABI_ASSESS_OUT_COMPARISON_BYTES_PER_FRAME, 8},
                  {LBC_ABI_ASSESS_OUT_COMPARISON_MINUS_IDEAL, 16},
                  {LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_SECOND, 16},
                  {LBC_ABI_ASSESS_OUT_REQUIRED_BYTES_PER_SECOND, 16},
                  {LBC_ABI_ASSESS_OUT_LINK_KIND, 4},
                  {LBC_ABI_ASSESS_OUT_UART_PARITY, 4},
                  {LBC_ABI_ASSESS_OUT_PCIE_GENERATION, 8},
                  {LBC_ABI_ASSESS_OUT_PCIE_LANES, 8},
                  {LBC_ABI_ASSESS_OUT_PCIE_TRANSFERS_PER_SECOND, 8},
                  {LBC_ABI_ASSESS_OUT_PCIE_ENCODING_EFFICIENCY, 16},
                  {LBC_ABI_ASSESS_OUT_ETHERNET_MAC_RATE, 8},
                  {LBC_ABI_ASSESS_OUT_UART_BAUD, 8},
                  {LBC_ABI_ASSESS_OUT_UART_FRAME_BITS, 8},
                  {LBC_ABI_ASSESS_OUT_UART_STOP_BITS, 8},
                  {LBC_ABI_ASSESS_OUT_THEORETICAL_BYTES_PER_SECOND, 16},
                  {LBC_ABI_ASSESS_OUT_EFFICIENCY_BP, 8},
                  {LBC_ABI_ASSESS_OUT_USABLE_BYTES_PER_SECOND, 16},
                  {LBC_ABI_ASSESS_OUT_UTILIZATION_PERCENT, 8},
                  {LBC_ABI_ASSESS_OUT_HEADROOM_PERCENT, 8},
                  {LBC_ABI_ASSESS_OUT_DISPLAY_IDEAL, 32},
                  {LBC_ABI_ASSESS_OUT_DISPLAY_REQUIRED, 32},
                  {LBC_ABI_ASSESS_OUT_DISPLAY_THEORETICAL, 32},
                  {LBC_ABI_ASSESS_OUT_DISPLAY_USABLE, 32}},
                 456);
    check_tiling({{LBC_ABI_DISPLAY_BITS_PER_SECOND, 8},
                  {LBC_ABI_DISPLAY_MB_PER_SECOND, 8},
                  {LBC_ABI_DISPLAY_GB_PER_SECOND, 8},
                  {LBC_ABI_DISPLAY_MIB_PER_SECOND, 8}},
                 32);
    check_tiling({{LBC_ABI_UART_IN_ABI_VERSION, 4},
                  {LBC_ABI_UART_IN_STRUCT_SIZE, 4},
                  {LBC_ABI_UART_IN_PARITY, 4},
                  {LBC_ABI_UART_IN_RESERVED0, 4},
                  {LBC_ABI_UART_IN_BAUD, 8},
                  {LBC_ABI_UART_IN_DATA_BITS, 8},
                  {LBC_ABI_UART_IN_STOP_BITS, 8},
                  {LBC_ABI_UART_IN_BYTE_COUNT, 8},
                  {LBC_ABI_UART_IN_EFFICIENCY_BP, 8}},
                 56);
    check_tiling({{0, 32},
                  {LBC_ABI_UART_OUT_BYTE_COUNT, 8},
                  {LBC_ABI_UART_OUT_FRAME_BITS, 8},
                  {LBC_ABI_UART_OUT_EFFICIENCY_BP, 8},
                  {LBC_ABI_UART_OUT_THEORETICAL_SECONDS, 16},
                  {LBC_ABI_UART_OUT_ESTIMATED_SECONDS, 16},
                  {LBC_ABI_UART_OUT_THEORETICAL_MS, 8},
                  {LBC_ABI_UART_OUT_ESTIMATED_MS, 8}},
                 104);
    // 隙間なし配置だけでは同じ幅の項目の入替えを検出できないので、設計の数値とも照合する。
    check_pairs({{LBC_ABI_ASSESS_IN_COLOR_FORMAT, 8},
                 {LBC_ABI_ASSESS_IN_LINK_KIND, 12},
                 {LBC_ABI_ASSESS_IN_HAS_ACTUAL, 16},
                 {LBC_ABI_ASSESS_IN_UART_PARITY, 20},
                 {LBC_ABI_ASSESS_IN_ACTUAL_BYTES_PER_FRAME, 80},
                 {LBC_ABI_ASSESS_IN_PCIE_GENERATION, 88},
                 {LBC_ABI_ASSESS_IN_ETHERNET_MAC_RATE, 104},
                 {LBC_ABI_ASSESS_IN_UART_BAUD, 112},
                 {LBC_ABI_ASSESS_IN_EFFICIENCY_BP, 136},
                 {LBC_ABI_ASSESS_OUT_FPS, 72},
                 {LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_SECOND, 160},
                 {LBC_ABI_ASSESS_OUT_REQUIRED_BYTES_PER_SECOND, 176},
                 {LBC_ABI_ASSESS_OUT_LINK_KIND, 192},
                 {LBC_ABI_ASSESS_OUT_PCIE_TRANSFERS_PER_SECOND, 216},
                 {LBC_ABI_ASSESS_OUT_THEORETICAL_BYTES_PER_SECOND, 272},
                 {LBC_ABI_ASSESS_OUT_USABLE_BYTES_PER_SECOND, 296},
                 {LBC_ABI_ASSESS_OUT_UTILIZATION_PERCENT, 312},
                 {LBC_ABI_ASSESS_OUT_DISPLAY_IDEAL, 328},
                 {LBC_ABI_ASSESS_OUT_DISPLAY_REQUIRED, 360},
                 {LBC_ABI_ASSESS_OUT_DISPLAY_THEORETICAL, 392},
                 {LBC_ABI_ASSESS_OUT_DISPLAY_USABLE, 424},
                 {LBC_ABI_UART_IN_BYTE_COUNT, 40},
                 {LBC_ABI_UART_OUT_THEORETICAL_SECONDS, 56},
                 {LBC_ABI_UART_OUT_ESTIMATED_SECONDS, 72}});
}

// ABI01/24：C++側から見たサイズ関数・Field番号・エラー番号
LBC_TEST(abi01_24_sizes_and_field_numbers) {
    CHECK_EQ(lbc_abi_version(), 1U);
    CHECK_EQ(lbc_sizeof_assess_input(), 144U);
    CHECK_EQ(lbc_sizeof_assess_output(), 456U);
    CHECK_EQ(lbc_sizeof_uart_input(), 56U);
    CHECK_EQ(lbc_sizeof_uart_output(), 104U);
    const std::uint32_t abi[20] = {LBC_ABI_FIELD_NONE,
                                   LBC_ABI_FIELD_WIDTH,
                                   LBC_ABI_FIELD_HEIGHT,
                                   LBC_ABI_FIELD_FPS_NUMERATOR,
                                   LBC_ABI_FIELD_FPS_DENOMINATOR,
                                   LBC_ABI_FIELD_BIT_DEPTH,
                                   LBC_ABI_FIELD_COLOR_FORMAT,
                                   LBC_ABI_FIELD_STREAMS,
                                   LBC_ABI_FIELD_ACTUAL_BYTES_PER_FRAME,
                                   LBC_ABI_FIELD_LINK_KIND,
                                   LBC_ABI_FIELD_PCIE_GENERATION,
                                   LBC_ABI_FIELD_PCIE_LANES,
                                   LBC_ABI_FIELD_ETHERNET_MAC_RATE,
                                   LBC_ABI_FIELD_UART_BAUD,
                                   LBC_ABI_FIELD_UART_DATA_BITS,
                                   LBC_ABI_FIELD_UART_PARITY,
                                   LBC_ABI_FIELD_UART_STOP_BITS,
                                   LBC_ABI_FIELD_EFFICIENCY,
                                   LBC_ABI_FIELD_BYTE_COUNT,
                                   LBC_ABI_FIELD_ARITHMETIC};
    const Field core[20] = {Field::None,           Field::Width,
                            Field::Height,         Field::FpsNumerator,
                            Field::FpsDenominator, Field::BitDepth,
                            Field::ColorFormat,    Field::Streams,
                            Field::ActualBytesPerFrame, Field::LinkKind,
                            Field::PcieGeneration, Field::PcieLanes,
                            Field::EthernetMacRate, Field::UartBaud,
                            Field::UartDataBits,   Field::UartParity,
                            Field::UartStopBits,   Field::Efficiency,
                            Field::ByteCount,      Field::Arithmetic};
    for (std::uint32_t i = 0; i < 20; ++i) {
        CHECK_EQ(abi[i], i);
        CHECK_EQ(static_cast<std::uint32_t>(core[i]), i);
    }
    CHECK_EQ(static_cast<std::uint32_t>(ErrorCode::Invalid), LBC_ABI_ERR_INVALID);
    CHECK_EQ(static_cast<std::uint32_t>(ErrorCode::Unsupported), LBC_ABI_ERR_UNSUPPORTED);
    CHECK_EQ(static_cast<std::uint32_t>(ErrorCode::Overflow), LBC_ABI_ERR_OVERFLOW);
}

// ABI04/08/17：入力の組合せ全体で全項目が一致（表示値もネイティブではビット一致）
LBC_TEST(abi04_assess_matrix_matches_core) {
    const ColorFormat formats[] = {ColorFormat::Rgb444, ColorFormat::Yuv422, ColorFormat::Yuv420};
    const double depths[] = {8, 10, 12, 16};
    const double dims[][2] = {{2, 2}, {1, 1}, {1366, 768}, {1920, 1080}, {32768, 32768}};
    const double rates[][2] = {{1, 1}, {2997, 100}, {30000, 1001}, {1000999, 1001}};
    const double streams[] = {1, 3, 1024};
    std::vector<lbc::LinkInput> links = {
        lbct::pcie_link(1, 1),       lbct::pcie_link(3, 1),     lbct::pcie_link(3, 16),
        lbct::ethernet_link(1),      lbct::ethernet_link(1e9),  lbct::ethernet_link(1.6e12),
        lbct::uart_link(lbct::uart(9600)),
        lbct::uart_link(lbct::uart(100000000, UartParity::Odd, 2))};
    const double bps[] = {1, 7999, 10000};
    unsigned success = 0;
    unsigned failure = 0;
    for (const ColorFormat f : formats) {
        for (const double depth : depths) {
            for (const auto& d : dims) {
                for (const auto& r : rates) {
                    for (const double s : streams) {
                        for (const lbc::LinkInput& link : links) {
                            for (const double bp : bps) {
                                Case c;
                                c.video = lbct::video(d[0], d[1], r[0], r[1], depth, f, s);
                                c.link = link;
                                c.efficiency_bp = bp;
                                ++(compare_assess(c) ? success : failure);
                                c.video = lbct::with_actual(c.video, 8589934591.0);
                                ++(compare_assess(c) ? success : failure);
                            }
                        }
                    }
                }
            }
        }
    }
    // 1×1 は 4:2:2 / 4:2:0 で奇数寸法エラーになるので両方の経路を通る。
    CHECK(success > 0 && failure > 0);
    std::cout << "  assess matrix: " << success << " success, " << failure << " error case(s)\n";
}

// ABI10/21/25：全 f64 項目 × 特殊値 × 全経路で、エラー区分・field・value が一致
LBC_TEST(abi10_21_25_special_values_match_core) {
    const lbc::LinkInput selected[] = {lbct::pcie_link(2, 1), lbct::ethernet_link(1e9),
                                       lbct::uart_link(lbct::uart(9600))};
    for (const lbc::LinkInput& link : selected) {
        for (const double x : kSpecial) {
            for (int item = 0; item < 14; ++item) {
                Case c = base_case();
                c.link = link;
                if (item == 6) {
                    c.video.has_actual_bytes_per_frame = true;
                }
                double* const targets[14] = {&c.video.width,
                                             &c.video.height,
                                             &c.video.fps_numerator,
                                             &c.video.fps_denominator,
                                             &c.video.bit_depth,
                                             &c.video.streams,
                                             &c.video.actual_bytes_per_frame,
                                             &c.link.pcie.generation,
                                             &c.link.pcie.lanes,
                                             &c.link.ethernet.mac_rate_bits_per_second,
                                             &c.link.uart.baud,
                                             &c.link.uart.data_bits,
                                             &c.link.uart.stop_bits,
                                             &c.efficiency_bp};
                *targets[item] = x;
                const bool ok = compare_assess(c);
                const bool unselected =
                    (item >= 7 && item <= 8 && link.kind != LinkKind::Pcie) ||
                    (item == 9 && link.kind != LinkKind::Ethernet) ||
                    (item >= 10 && item <= 12 && link.kind != LinkKind::Uart);
                if (unselected) {
                    CHECK(ok);
                }
            }
            for (const std::uint32_t e : {0U, 1U, 2U, 3U, 4U, 0x80000000U, 0xFFFFFFFFU}) {
                Case c = base_case();
                c.link = link;
                c.video.color_format = static_cast<ColorFormat>(e);
                compare_assess(c);
                c = base_case();
                c.link = link;
                c.link.kind = static_cast<LinkKind>(e);
                compare_assess(c);
                c = base_case();
                c.link = link;
                c.link.uart.parity = static_cast<UartParity>(e);
                compare_assess(c);
            }
        }
    }
}

// 検査順：複数の不正が同時にあるとき、最初のエラーは直接呼出しと同じ
LBC_TEST(abi04_first_error_order_matches_core) {
    Case c = base_case();
    c.efficiency_bp = 0;
    c.link = lbct::pcie_link(4, 3);
    c.video.width = 0;
    CHECK(!compare_assess(c));
    c.video.width = 1920;
    CHECK(!compare_assess(c));
    c.link.pcie.generation = 2;
    CHECK(!compare_assess(c));
    c.link.pcie.lanes = 1;
    CHECK(!compare_assess(c));
}

// ABI09/16/26：UART時間
LBC_TEST(abi16_26_uart_matches_core) {
    unsigned success = 0;
    for (const double baud : {1.0, 9600.0, 115200.0, 99999999.0, 100000000.0}) {
        for (const UartParity parity : {UartParity::None, UartParity::Even, UartParity::Odd}) {
            for (const double stop : {1.0, 2.0}) {
                for (const double count : {1.0, 100.0, 8589934591.0, 8589934592.0}) {
                    for (const double bp : {1.0, 3333.0, 10000.0}) {
                        UartCase c;
                        c.uart = lbct::uart(baud, parity, stop);
                        c.byte_count = count;
                        c.efficiency_bp = bp;
                        success += compare_uart(c) ? 1U : 0U;
                    }
                }
            }
        }
    }
    CHECK_EQ(success, 5U * 3U * 2U * 4U * 3U);
    for (const double x : kSpecial) {
        for (int item = 0; item < 5; ++item) {
            UartCase c;
            c.uart = lbct::uart(9600);
            double* const targets[5] = {&c.uart.baud, &c.uart.data_bits, &c.uart.stop_bits,
                                        &c.byte_count, &c.efficiency_bp};
            *targets[item] = x;
            compare_uart(c);
        }
    }
    for (const std::uint32_t e : {3U, 256U, 0xFFFFFFFFU}) {
        UartCase c;
        c.uart = lbct::uart(9600, static_cast<UartParity>(e));
        CHECK(!compare_uart(c));
    }
}

// ABI27（計算核の直接確認のみ）：Overflow / Arithmetic と usable=0。
// ABI入力からの到達可否は別途、入力上限から導く（報告書参照）。
LBC_TEST(abi27_core_direct_overflow_and_zero_usable) {
    const Rational big = Rational::from_integer(std::numeric_limits<std::uint64_t>::max());
    CHECK_ERROR(lbc::multiply(big, big), ErrorCode::Overflow, Field::Arithmetic);
    CHECK_ERROR(lbc::compare_rates(Rational::from_integer(1), Rational()), ErrorCode::Invalid,
                Field::Arithmetic);
}

// ABI27 の補助：入力上限の角の組合せで Overflow / Arithmetic が一度も出ない
LBC_TEST(abi27_limit_corners_never_reach_arithmetic_errors) {
    for (const double w : {1.0, 2.0, 32767.0, 32768.0}) {
        for (const double num : {1.0, 1000999.0, 1001000.0}) {
            for (const double actual : {0.0, 8589934591.0, 8589934592.0}) {
                for (const double bp : {1.0, 9999.0, 10000.0}) {
                    for (const ColorFormat f :
                         {ColorFormat::Rgb444, ColorFormat::Yuv422, ColorFormat::Yuv420}) {
                        for (const lbc::LinkInput& link :
                             {lbct::pcie_link(3, 16), lbct::ethernet_link(1),
                              lbct::ethernet_link(1.6e12), lbct::uart_link(lbct::uart(1))}) {
                            Case c;
                            c.video = lbct::video(w, w, num, 1001, 16, f, 1024);
                            if (actual != 0.0) {
                                c.video = lbct::with_actual(c.video, actual);
                            }
                            c.link = link;
                            c.efficiency_bp = bp;
                            const AssessIn in = encode(c);
                            AssessOut out;
                            lbc_assess(in.data(), in.size(), out.data(), out.size());
                            CHECK(abi_u32(out.data(), 8) != LBC_ABI_ERR_OVERFLOW);
                            CHECK(abi_u32(out.data(), 12) != LBC_ABI_FIELD_ARITHMETIC);
                        }
                    }
                }
            }
        }
    }
}
