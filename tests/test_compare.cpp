// 効率η、厳密比較、等値前後、表示と判定の分離、assess の検査順。
#include <cstdio>
#include <string>

#include "lbc/compare.hpp"
#include "lbc/display.hpp"
#include "test_support.hpp"

using lbc::ColorFormat;
using lbc::ErrorCode;
using lbc::Field;
using lbc::Rational;
using lbc::Verdict;
using lbct::nan_value;
using lbct::rat;
using lbct::video;
using lbct::with_actual;

namespace {

std::string format3(double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.3f", value);
    return std::string(buffer);
}

}  // namespace

LBC_TEST(efficiency_basis_point_bounds) {
    const auto min = lbc::efficiency_fraction(1);
    REQUIRE(min.ok());
    CHECK_RATIONAL(min.value(), 1, 10000);
    const auto max = lbc::efficiency_fraction(10000);
    REQUIRE(max.ok());
    CHECK_RATIONAL(max.value(), 1, 1);
    const auto eighty = lbc::efficiency_fraction(8000);
    REQUIRE(eighty.ok());
    CHECK_RATIONAL(eighty.value(), 4, 5);

    CHECK_ERROR(lbc::efficiency_fraction(0), ErrorCode::Invalid, Field::Efficiency);
    CHECK_ERROR(lbc::efficiency_fraction(10001), ErrorCode::Invalid, Field::Efficiency);
    CHECK_ERROR(lbc::efficiency_fraction(-1), ErrorCode::Invalid, Field::Efficiency);
    CHECK_ERROR(lbc::efficiency_fraction(80.5), ErrorCode::Invalid, Field::Efficiency);
    CHECK_ERROR(lbc::efficiency_fraction(nan_value()), ErrorCode::Invalid, Field::Efficiency);
    CHECK_ERROR(lbc::efficiency_fraction(lbct::inf_value()), ErrorCode::Invalid,
                Field::Efficiency);
}

LBC_TEST(apply_efficiency_exact) {
    const auto usable = lbc::apply_efficiency(rat(12800000000ULL, 13), 8000);
    REQUIRE(usable.ok());
    CHECK_RATIONAL(usable.value(), 10240000000ULL, 13);
    const auto tiny = lbc::apply_efficiency(rat(1, 10), 1);
    REQUIRE(tiny.ok());
    CHECK_RATIONAL(tiny.value(), 1, 100000);
}

LBC_TEST(equal_rates_fit_with_zero_headroom) {
    const auto c = lbc::compare_rates(Rational::from_integer(400000000),
                                      Rational::from_integer(400000000));
    REQUIRE(c.ok());
    CHECK_EQ(c.value().ordering, 0);
    CHECK_EQ(c.value().verdict, Verdict::Fits);
    CHECK(c.value().utilization_percent == 100.0);
    CHECK(c.value().headroom_percent == 0.0);
}

LBC_TEST(equal_rates_with_different_representation) {
    // 12.8e9/13 × 80% と 10.24e9/13 は同じ値
    const auto c = lbc::compare_rates(rat(10240000000ULL, 13), rat(20480000000ULL, 26));
    REQUIRE(c.ok());
    CHECK_EQ(c.value().ordering, 0);
    CHECK_EQ(c.value().verdict, Verdict::Fits);
    CHECK(c.value().headroom_percent == 0.0);
}

LBC_TEST(below_and_above_usable) {
    const auto below =
        lbc::compare_rates(Rational::from_integer(300), Rational::from_integer(400));
    REQUIRE(below.ok());
    CHECK_EQ(below.value().ordering, -1);
    CHECK_EQ(below.value().verdict, Verdict::Fits);
    CHECK_NEAR(below.value().utilization_percent, 75.0);
    CHECK_NEAR(below.value().headroom_percent, 25.0);

    const auto above =
        lbc::compare_rates(Rational::from_integer(500), Rational::from_integer(400));
    REQUIRE(above.ok());
    CHECK_EQ(above.value().ordering, 1);
    CHECK_EQ(above.value().verdict, Verdict::Exceeds);
    CHECK_NEAR(above.value().utilization_percent, 125.0);
    CHECK_NEAR(above.value().headroom_percent, -25.0);
}

LBC_TEST(tiny_excess_shows_100_000_but_exceeds) {
    // 必要 = 400,000,000 + 1e-9 B/s。表示は 100.000% だが判定は超過。
    const Rational required = rat(400000000000000001ULL, 1000000000ULL);
    const Rational usable = Rational::from_integer(400000000);
    const auto c = lbc::compare_rates(required, usable);
    REQUIRE(c.ok());
    CHECK_EQ(c.value().ordering, 1);
    CHECK_EQ(c.value().verdict, Verdict::Exceeds);
    CHECK_EQ(format3(c.value().utilization_percent), std::string("100.000"));
    CHECK(c.value().headroom_percent < 0.0);

    const auto under = lbc::compare_rates(rat(399999999999999999ULL, 1000000000ULL), usable);
    REQUIRE(under.ok());
    CHECK_EQ(under.value().ordering, -1);
    CHECK_EQ(under.value().verdict, Verdict::Fits);
    CHECK_EQ(format3(under.value().utilization_percent), std::string("100.000"));
    CHECK(under.value().headroom_percent > 0.0);
}

LBC_TEST(double_equal_but_exact_exceeds) {
    // 2^53+1 と 2^53 は double で同値になり利用率表示は 100% ちょうど。判定は超過。
    const auto c = lbc::compare_rates(Rational::from_integer(9007199254740993ULL),
                                      Rational::from_integer(9007199254740992ULL));
    REQUIRE(c.ok());
    CHECK_EQ(c.value().ordering, 1);
    CHECK_EQ(c.value().verdict, Verdict::Exceeds);
    CHECK(c.value().utilization_percent == 100.0);
}

LBC_TEST(wide_cross_products_compare_exactly) {
    // 上限複合の必要帯域 vs Gen3 x16（交差積は64bitを超える）
    const Rational required = rat(8804880319137185792ULL, 1001);
    const Rational usable = rat(204800000000ULL, 13);
    const auto c = lbc::compare_rates(required, usable);
    REQUIRE(c.ok());
    CHECK_EQ(c.value().ordering, 1);
    CHECK_EQ(c.value().verdict, Verdict::Exceeds);
    const auto reverse = lbc::compare_rates(usable, required);
    REQUIRE(reverse.ok());
    CHECK_EQ(reverse.value().ordering, -1);
    CHECK_EQ(reverse.value().verdict, Verdict::Fits);
}

LBC_TEST(zero_usable_is_rejected_without_division) {
    CHECK_ERROR(lbc::compare_rates(Rational::from_integer(1), Rational()), ErrorCode::Invalid,
                Field::Arithmetic);
    const auto zero_required = lbc::compare_rates(Rational(), Rational::from_integer(1));
    REQUIRE(zero_required.ok());
    CHECK_EQ(zero_required.value().verdict, Verdict::Fits);
    CHECK(zero_required.value().utilization_percent == 0.0);
    CHECK(zero_required.value().headroom_percent == 100.0);
}

LBC_TEST(assess_end_to_end) {
    const auto a = lbc::assess(video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444),
                               lbct::pcie_link(2, 1), 8000);
    REQUIRE(a.ok());
    CHECK_RATIONAL(a.value().comparison.required_bytes_per_second, 186624000, 1);
    CHECK_RATIONAL(a.value().comparison.usable_bytes_per_second, 400000000, 1);
    CHECK_EQ(a.value().comparison.verdict, Verdict::Fits);
    CHECK_EQ(a.value().efficiency_basis_points, 8000ULL);
    CHECK_NEAR(a.value().comparison.utilization_percent, 46.656);
    CHECK_NEAR(a.value().comparison.headroom_percent, 53.344);
}

LBC_TEST(assess_uart_is_exceeded_by_video) {
    const auto a = lbc::assess(video(2, 2, 1, 1, 8, ColorFormat::Yuv420),
                               lbct::uart_link(lbct::uart(9600)), 10000);
    REQUIRE(a.ok());
    CHECK_RATIONAL(a.value().comparison.required_bytes_per_second, 6, 1);
    CHECK_RATIONAL(a.value().comparison.usable_bytes_per_second, 960, 1);
    CHECK_EQ(a.value().comparison.verdict, Verdict::Fits);

    const auto b = lbc::assess(video(640, 480, 30, 1, 8, ColorFormat::Rgb444),
                               lbct::uart_link(lbct::uart(115200)), 10000);
    REQUIRE(b.ok());
    CHECK_EQ(b.value().comparison.verdict, Verdict::Exceeds);
}

LBC_TEST(assess_reports_first_error_in_order) {
    lbc::LinkInput bad_link = lbct::pcie_link(4, 1);
    // 映像エラーが最優先
    CHECK_ERROR(lbc::assess(video(0, 1080, 30, 1, 8, ColorFormat::Rgb444), bad_link, 0),
                ErrorCode::Invalid, Field::Width);
    // 次に転送路
    CHECK_ERROR(lbc::assess(video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444), bad_link, 0),
                ErrorCode::Unsupported, Field::PcieGeneration);
    // 最後に効率
    CHECK_ERROR(lbc::assess(video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444),
                            lbct::pcie_link(2, 1), 0),
                ErrorCode::Invalid, Field::Efficiency);
}

LBC_TEST(display_units_are_separate_from_judgement) {
    const Rational ac01 = Rational::from_integer(186624000);
    CHECK_NEAR(lbc::display::bits_per_second(ac01), 1492992000.0);
    CHECK_NEAR(lbc::display::megabytes_per_second(ac01), 186.624);
    CHECK_NEAR(lbc::display::gigabytes_per_second(ac01), 0.186624);
    CHECK(lbc::display::mebibytes_per_second(ac01) == 177.978515625);
    CHECK_NEAR(lbc::display::megabytes_per_second(rat(12800000000ULL, 13)), 984.6153846153846);
    CHECK_NEAR(lbc::display::milliseconds(rat(5, 48)), 104.16666666666667);
}

LBC_TEST(nearly_equal_tolerances) {
    CHECK(lbc::display::nearly_equal(1.0, 1.0 + 1e-13));
    CHECK(!lbc::display::nearly_equal(1.0, 1.0 + 1e-10));
    CHECK(lbc::display::nearly_equal(0.0, 5e-13));
    CHECK(!lbc::display::nearly_equal(0.0, 5e-12));
    CHECK(!lbc::display::nearly_equal(nan_value(), nan_value()));
}

LBC_TEST(actual_bytes_change_requirement_not_ideal) {
    const auto a = lbc::assess(with_actual(video(1920, 1080, 30, 1, 8, ColorFormat::Yuv420),
                                           3317760),
                               lbct::ethernet_link(1e9), 8000);
    REQUIRE(a.ok());
    CHECK_RATIONAL(a.value().video.ideal_bytes_per_second, 93312000, 1);
    CHECK_RATIONAL(a.value().comparison.required_bytes_per_second, 99532800, 1);
    CHECK_RATIONAL(a.value().comparison.usable_bytes_per_second, 100000000, 1);
    CHECK_EQ(a.value().comparison.verdict, Verdict::Fits);
}
