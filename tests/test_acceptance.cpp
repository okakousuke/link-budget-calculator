// 受入条件 AC01〜AC10 と要件 v0.2 追加AC。期待値は要件書の手計算値。
#include "lbc/compare.hpp"
#include "lbc/display.hpp"
#include "lbc/link.hpp"
#include "lbc/video.hpp"
#include "test_support.hpp"

using lbc::ColorFormat;
using lbc::ErrorCode;
using lbc::Field;
using lbc::Rational;
using lbc::Verdict;
using lbct::rat;
using lbct::video;
using lbct::with_actual;

// AC01：1920×1080・30fps・8bit RGB：6,220,800 B/frame、186,624,000 B/s
LBC_TEST(ac01_rgb_8bit_1080p30) {
    const auto r = lbc::compute_video(video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().ideal_bits_per_frame, 49766400ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 6220800, 1);
    CHECK_EQ(r.value().minimum_bytes_per_frame, 6220800ULL);
    CHECK_EQ(r.value().comparison_bytes_per_frame, 6220800ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 186624000, 1);
    CHECK_RATIONAL(r.value().required_bytes_per_second, 186624000, 1);
}

// AC02：1920×1080・30fps・10bit 4:2:2 理想：5,184,000 B/frame、155,520,000 B/s
LBC_TEST(ac02_yuv422_10bit_1080p30) {
    const auto r = lbc::compute_video(video(1920, 1080, 30, 1, 10, ColorFormat::Yuv422));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().ideal_bits_per_frame, 41472000ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 5184000, 1);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 155520000, 1);
}

// AC03：1920×1080・30fps・8bit 4:2:0 理想：3,110,400 B/frame、93,312,000 B/s
LBC_TEST(ac03_yuv420_8bit_1080p30) {
    const auto r = lbc::compute_video(video(1920, 1080, 30, 1, 8, ColorFormat::Yuv420));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().ideal_bits_per_frame, 24883200ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 3110400, 1);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 93312000, 1);
}

// AC04：PCIe Gen2 x1：符号化後理論値 500,000,000 B/s、80%仮定で 400,000,000 B/s
LBC_TEST(ac04_pcie_gen2_x1) {
    const auto link = lbc::compute_pcie(lbct::pcie(2, 1));
    REQUIRE(link.ok());
    CHECK_RATIONAL(link.value().theoretical_bytes_per_second, 500000000, 1);
    const auto usable = lbc::apply_efficiency(link.value().theoretical_bytes_per_second, 8000);
    REQUIRE(usable.ok());
    CHECK_RATIONAL(usable.value(), 400000000, 1);
}

// AC05：Gen3 x1：8e9×128/130÷8 B/s（約984.615 MB/s）、片方向
LBC_TEST(ac05_pcie_gen3_x1) {
    const auto link = lbc::compute_pcie(lbct::pcie(3, 1));
    REQUIRE(link.ok());
    CHECK(link.value().theoretical_bytes_per_second == rat(8000000000ULL * 128ULL, 130ULL * 8ULL));
    CHECK_RATIONAL(link.value().theoretical_bytes_per_second, 12800000000ULL, 13);
    CHECK_NEAR(lbc::display::megabytes_per_second(link.value().theoretical_bytes_per_second),
               984.6153846153846);
}

// AC06：1 Gb/s Ethernet：125,000,000 B/s、80%なら 100,000,000 B/s（仮定）
LBC_TEST(ac06_ethernet_1g) {
    const auto link = lbc::compute_ethernet(lbct::ethernet(1e9));
    REQUIRE(link.ok());
    CHECK_RATIONAL(link.value().theoretical_bytes_per_second, 125000000, 1);
    const auto usable = lbc::apply_efficiency(link.value().theoretical_bytes_per_second, 8000);
    REQUIRE(usable.ok());
    CHECK_RATIONAL(usable.value(), 100000000, 1);
}

// AC07：UART 9600・8N1・100byte：100×10/9600 秒 ≒ 104.167 ms
LBC_TEST(ac07_uart_9600_8n1_100_bytes) {
    const auto t = lbc::uart_transfer_time(lbct::uart(9600), 100, 10000);
    REQUIRE(t.ok());
    CHECK_EQ(t.value().frame_bits, 10ULL);
    CHECK(t.value().theoretical_seconds == rat(100 * 10, 9600));
    CHECK_RATIONAL(t.value().theoretical_seconds, 5, 48);
    CHECK_NEAR(lbc::display::milliseconds(t.value().theoretical_seconds), 104.16666666666667);
}

// AC08：0/負/NaN/無限、無効なレーン/色形式/奇数寸法/過大値はエラー
LBC_TEST(ac08_invalid_inputs_are_errors) {
    CHECK_ERROR(lbc::compute_video(video(0, 1080, 30, 1, 8, ColorFormat::Rgb444)),
                ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(video(-1920, 1080, 30, 1, 8, ColorFormat::Rgb444)),
                ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(video(lbct::nan_value(), 1080, 30, 1, 8, ColorFormat::Rgb444)),
                ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(video(1920, lbct::inf_value(), 30, 1, 8, ColorFormat::Rgb444)),
                ErrorCode::Invalid, Field::Height);
    CHECK_ERROR(lbc::compute_pcie(lbct::pcie(2, 3)), ErrorCode::Unsupported, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_video(video(1920, 1080, 30, 1, 8, static_cast<ColorFormat>(9))),
                ErrorCode::Unsupported, Field::ColorFormat);
    CHECK_ERROR(lbc::compute_video(video(1921, 1080, 30, 1, 8, ColorFormat::Yuv422)),
                ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(video(1920, 1081, 30, 1, 8, ColorFormat::Yuv420)),
                ErrorCode::Invalid, Field::Height);
    CHECK_ERROR(lbc::compute_video(video(65536, 1080, 30, 1, 8, ColorFormat::Rgb444)),
                ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_ethernet(lbct::ethernet(1e13)), ErrorCode::Invalid,
                Field::EthernetMacRate);
    CHECK_ERROR(lbc::compute_uart(lbct::uart(-9600)), ErrorCode::Invalid, Field::UartBaud);
}

namespace {

// Gen2 x1・η80% = 400,000,000 B/s に対し、1000×1000 8bit RGB（最小3,000,000B）を
// 実格納 actual B/frame × 100fps で比較する。
lbc::Result<lbc::Assessment> threshold_case(double actual_bytes_per_frame) {
    return lbc::assess(with_actual(video(1000, 1000, 100, 1, 8, ColorFormat::Rgb444),
                                   actual_bytes_per_frame),
                       lbct::pcie_link(2, 1), 8000);
}

}  // namespace

// AC09 / v0.2：供給=必要で余裕0、閾値直上/直下、ゼロ除算なし
LBC_TEST(ac09_threshold_equal_above_below) {
    const auto equal = threshold_case(4000000);
    REQUIRE(equal.ok());
    CHECK_RATIONAL(equal.value().comparison.required_bytes_per_second, 400000000, 1);
    CHECK_RATIONAL(equal.value().comparison.usable_bytes_per_second, 400000000, 1);
    CHECK_EQ(equal.value().comparison.ordering, 0);
    CHECK_EQ(equal.value().comparison.verdict, Verdict::Fits);
    CHECK(equal.value().comparison.headroom_percent == 0.0);
    CHECK(equal.value().comparison.utilization_percent == 100.0);

    const auto above = threshold_case(4000001);
    REQUIRE(above.ok());
    CHECK_RATIONAL(above.value().comparison.required_bytes_per_second, 400000100, 1);
    CHECK_EQ(above.value().comparison.ordering, 1);
    CHECK_EQ(above.value().comparison.verdict, Verdict::Exceeds);
    CHECK(above.value().comparison.headroom_percent < 0.0);

    const auto below = threshold_case(3999999);
    REQUIRE(below.ok());
    CHECK_RATIONAL(below.value().comparison.required_bytes_per_second, 399999900, 1);
    CHECK_EQ(below.value().comparison.ordering, -1);
    CHECK_EQ(below.value().comparison.verdict, Verdict::Fits);
    CHECK(below.value().comparison.headroom_percent > 0.0);
}

// AC10 / v0.2：NV12仮想stride例 1920×1080・8bit 4:2:0・stride2048 = 3,317,760 B/frame
LBC_TEST(ac10_actual_stride_bytes_and_difference) {
    const std::uint64_t stride = 2048;
    const std::uint64_t nv12_bytes = stride * 1080 + stride * 540;  // Y面 + UV面
    CHECK_EQ(nv12_bytes, 3317760ULL);

    const auto r = lbc::compute_video(
        with_actual(video(1920, 1080, 30, 1, 8, ColorFormat::Yuv420), static_cast<double>(nv12_bytes)));
    REQUIRE(r.ok());
    CHECK(r.value().has_actual_bytes_per_frame);
    CHECK_EQ(r.value().actual_bytes_per_frame, 3317760ULL);
    CHECK_EQ(r.value().comparison_bytes_per_frame, 3317760ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 3110400, 1);
    CHECK_RATIONAL(r.value().comparison_minus_ideal_bytes_per_frame, 207360, 1);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 93312000, 1);
    CHECK_RATIONAL(r.value().required_bytes_per_second, 99532800, 1);
}

// v0.2：2×2・10bit 4:2:0 = 60bit、理想7.5B、最小8B、既定比較8B/frame
LBC_TEST(v02_tiny_yuv420_10bit) {
    const auto r = lbc::compute_video(video(2, 2, 1, 1, 10, ColorFormat::Yuv420));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().samples_per_frame, 6ULL);
    CHECK_EQ(r.value().ideal_bits_per_frame, 60ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 15, 2);
    CHECK_EQ(r.value().minimum_bytes_per_frame, 8ULL);
    CHECK(!r.value().has_actual_bytes_per_frame);
    CHECK_EQ(r.value().comparison_bytes_per_frame, 8ULL);
    CHECK_RATIONAL(r.value().comparison_minus_ideal_bytes_per_frame, 1, 2);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 15, 2);
    CHECK_RATIONAL(r.value().required_bytes_per_second, 8, 1);
}

// v0.2：30000/1001fps は分数のまま、29.97 とは別入力
LBC_TEST(v02_fractional_fps_kept_exact) {
    const auto ntsc = lbc::compute_video(video(1920, 1080, 30000, 1001, 8, ColorFormat::Rgb444));
    REQUIRE(ntsc.ok());
    CHECK_RATIONAL(ntsc.value().fps, 30000, 1001);
    CHECK_RATIONAL(ntsc.value().required_bytes_per_second, 186624000000ULL, 1001);

    const auto decimal = lbc::compute_video(video(1920, 1080, 2997, 100, 8, ColorFormat::Rgb444));
    REQUIRE(decimal.ok());
    CHECK_RATIONAL(decimal.value().fps, 2997, 100);
    CHECK(decimal.value().required_bytes_per_second != ntsc.value().required_bytes_per_second);
    CHECK_EQ(lbc::compare(decimal.value().required_bytes_per_second,
                          ntsc.value().required_bytes_per_second),
             -1);
}

// v0.2：複数stream
LBC_TEST(v02_multiple_streams) {
    const auto four = lbc::compute_video(video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444, 4));
    REQUIRE(four.ok());
    CHECK_RATIONAL(four.value().required_bytes_per_second, 746496000, 1);
    const auto two_ntsc =
        lbc::compute_video(video(1920, 1080, 30000, 1001, 8, ColorFormat::Rgb444, 2));
    REQUIRE(two_ntsc.ok());
    CHECK_RATIONAL(two_ntsc.value().required_bytes_per_second, 373248000000ULL, 1001);
}

// v0.2：UART 1byte 1.041667ms（8N1/9600）、100byte 104.166667ms、η推定は別表示
LBC_TEST(v02_uart_times_and_eta_estimate) {
    const auto one = lbc::uart_transfer_time(lbct::uart(9600), 1, 10000);
    REQUIRE(one.ok());
    CHECK_RATIONAL(one.value().theoretical_seconds, 1, 960);
    CHECK_NEAR(lbc::display::milliseconds(one.value().theoretical_seconds), 1.0416666666666667);

    const auto hundred = lbc::uart_transfer_time(lbct::uart(9600), 100, 8000);
    REQUIRE(hundred.ok());
    CHECK_RATIONAL(hundred.value().theoretical_seconds, 5, 48);
    CHECK_RATIONAL(hundred.value().estimated_seconds, 25, 192);  // 理論時間 / 0.8
    CHECK_NEAR(lbc::display::milliseconds(hundred.value().estimated_seconds), 130.20833333333334);
}

// v0.2：表示が100.000%でも超過なら超過
LBC_TEST(v02_display_rounding_does_not_decide) {
    const auto c = lbc::compare_rates(rat(400000000000000001ULL, 1000000000ULL),
                                      Rational::from_integer(400000000));
    REQUIRE(c.ok());
    CHECK_EQ(c.value().verdict, Verdict::Exceeds);
    CHECK_NEAR(c.value().utilization_percent, 100.0);
}

// v0.2：上限複合は成功し、上限+1・0・不正/未対応は区別されたエラー
LBC_TEST(v02_upper_composite_and_off_by_one) {
    const auto max = lbc::assess(
        with_actual(video(32768, 32768, 1000999, 1001, 16, ColorFormat::Rgb444, 1024),
                    8589934592.0),
        lbct::pcie_link(3, 16), 10000);
    REQUIRE(max.ok());
    CHECK_RATIONAL(max.value().comparison.required_bytes_per_second, 8804880319137185792ULL, 1001);
    CHECK_EQ(max.value().comparison.verdict, Verdict::Exceeds);

    CHECK_ERROR(lbc::compute_video(video(32769, 32768, 1000, 1, 16, ColorFormat::Rgb444, 1024)),
                ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(video(32768, 32768, 1000, 1, 16, ColorFormat::Rgb444, 1025)),
                ErrorCode::Invalid, Field::Streams);
    CHECK_ERROR(lbc::compute_video(video(32768, 32768, 1001, 1, 16, ColorFormat::Rgb444, 1024)),
                ErrorCode::Invalid, Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_actual(
                    video(32768, 32768, 1000, 1, 16, ColorFormat::Rgb444, 1024), 8589934593.0)),
                ErrorCode::Invalid, Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(video(1920, 1080, 30, 1, 0, ColorFormat::Rgb444)),
                ErrorCode::Invalid, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(video(1920, 1080, 30, 1, 24, ColorFormat::Rgb444)),
                ErrorCode::Unsupported, Field::BitDepth);
    CHECK_ERROR(lbc::compute_pcie(lbct::pcie(4, 16)), ErrorCode::Unsupported,
                Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_uart(lbct::uart(9600, lbc::UartParity::None, 1.5)),
                ErrorCode::Unsupported, Field::UartStopBits);
    CHECK_ERROR(lbc::apply_efficiency(Rational::from_integer(1), 0), ErrorCode::Invalid,
                Field::Efficiency);
}
