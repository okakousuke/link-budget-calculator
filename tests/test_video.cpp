// 映像payload：境界・上限・上限+1・不正/未対応・実格納サイズ。
#include "lbc/video.hpp"
#include "test_support.hpp"

using lbc::ColorFormat;
using lbc::ErrorCode;
using lbc::Field;
using lbct::inf_value;
using lbct::nan_value;
using lbct::video;
using lbct::with_actual;

namespace {

lbc::VideoInput base() {
    return video(1920, 1080, 30, 1, 8, ColorFormat::Rgb444);
}

lbc::VideoInput with_width(double w) {
    lbc::VideoInput in = base();
    in.width = w;
    return in;
}

lbc::VideoInput with_height(double h) {
    lbc::VideoInput in = base();
    in.height = h;
    return in;
}

lbc::VideoInput with_fps(double num, double den) {
    lbc::VideoInput in = base();
    in.fps_numerator = num;
    in.fps_denominator = den;
    return in;
}

lbc::VideoInput with_bits(double bits) {
    lbc::VideoInput in = base();
    in.bit_depth = bits;
    return in;
}

lbc::VideoInput with_streams(double streams) {
    lbc::VideoInput in = base();
    in.streams = streams;
    return in;
}

lbc::VideoInput with_format(ColorFormat format) {
    lbc::VideoInput in = base();
    in.color_format = format;
    return in;
}

}  // namespace

LBC_TEST(smallest_valid_frame) {
    const auto r = lbc::compute_video(video(1, 1, 1, 1, 8, ColorFormat::Rgb444));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().samples_per_frame, 3ULL);
    CHECK_EQ(r.value().ideal_bits_per_frame, 24ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 3, 1);
    CHECK_EQ(r.value().minimum_bytes_per_frame, 3ULL);
    CHECK_RATIONAL(r.value().required_bytes_per_second, 3, 1);
    CHECK_RATIONAL(r.value().comparison_minus_ideal_bytes_per_frame, 0, 1);
}

LBC_TEST(non_byte_aligned_ideal_rounds_up_for_minimum) {
    const auto r = lbc::compute_video(video(1, 1, 1, 1, 10, ColorFormat::Rgb444));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().ideal_bits_per_frame, 30ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 15, 4);
    CHECK_EQ(r.value().minimum_bytes_per_frame, 4ULL);
    CHECK_EQ(r.value().comparison_bytes_per_frame, 4ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 15, 4);
    CHECK_RATIONAL(r.value().required_bytes_per_second, 4, 1);
    CHECK_RATIONAL(r.value().comparison_minus_ideal_bytes_per_frame, 1, 4);
}

LBC_TEST(all_supported_bit_depths) {
    const double depths[] = {8, 10, 12, 16};
    for (double d : depths) {
        const auto r = lbc::compute_video(video(2, 2, 1, 1, d, ColorFormat::Yuv420));
        REQUIRE(r.ok());
        CHECK_EQ(r.value().samples_per_frame, 6ULL);
        CHECK_EQ(r.value().ideal_bits_per_frame, 6ULL * static_cast<std::uint64_t>(d));
    }
}

LBC_TEST(chroma_subsampling_parity_rules) {
    // 4:2:2 は幅のみ偶数が必要
    const auto ok422 = lbc::compute_video(video(2, 1, 1, 1, 8, ColorFormat::Yuv422));
    REQUIRE(ok422.ok());
    CHECK_EQ(ok422.value().samples_per_frame, 4ULL);
    CHECK_ERROR(lbc::compute_video(video(3, 2, 1, 1, 8, ColorFormat::Yuv422)), ErrorCode::Invalid,
                Field::Width);
    // 4:2:0 は幅・高さとも偶数が必要
    CHECK_ERROR(lbc::compute_video(video(3, 2, 1, 1, 8, ColorFormat::Yuv420)), ErrorCode::Invalid,
                Field::Width);
    CHECK_ERROR(lbc::compute_video(video(2, 1, 1, 1, 8, ColorFormat::Yuv420)), ErrorCode::Invalid,
                Field::Height);
    CHECK_ERROR(lbc::compute_video(video(1919, 1080, 30, 1, 8, ColorFormat::Yuv420)),
                ErrorCode::Invalid, Field::Width);
    // RGB/4:4:4 は奇数寸法を許容
    CHECK(lbc::compute_video(video(3, 3, 1, 1, 8, ColorFormat::Rgb444)).ok());
}

LBC_TEST(dimension_bounds) {
    CHECK(lbc::compute_video(with_width(32768)).ok());
    CHECK(lbc::compute_video(with_height(32768)).ok());
    CHECK_ERROR(lbc::compute_video(with_width(32769)), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_height(32769)), ErrorCode::Invalid, Field::Height);
    CHECK_ERROR(lbc::compute_video(with_width(0)), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_width(-0.0)), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_width(-1920)), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_width(1920.5)), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_width(nan_value())), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_width(inf_value())), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_width(-inf_value())), ErrorCode::Invalid, Field::Width);
    CHECK_ERROR(lbc::compute_video(with_height(0)), ErrorCode::Invalid, Field::Height);
    CHECK_ERROR(lbc::compute_video(with_height(nan_value())), ErrorCode::Invalid, Field::Height);
    CHECK_ERROR(lbc::compute_video(with_height(1e300)), ErrorCode::Invalid, Field::Height);
}

LBC_TEST(error_value_is_reported) {
    const auto r = lbc::compute_video(with_width(32769));
    REQUIRE(!r.ok());
    CHECK(r.error().value == 32769.0);
}

LBC_TEST(fps_bounds_and_fraction) {
    CHECK(lbc::compute_video(with_fps(1, 1)).ok());
    CHECK(lbc::compute_video(with_fps(1000, 1)).ok());
    CHECK(lbc::compute_video(with_fps(1, 1001)).ok());

    const auto max_ratio = lbc::compute_video(with_fps(1001000, 1001));  // ちょうど1000fps
    REQUIRE(max_ratio.ok());
    CHECK_RATIONAL(max_ratio.value().fps, 1000, 1);

    const auto near_max = lbc::compute_video(with_fps(1000999, 1001));
    REQUIRE(near_max.ok());
    CHECK_RATIONAL(near_max.value().fps, 1000999, 1001);

    CHECK_ERROR(lbc::compute_video(with_fps(1001, 1)), ErrorCode::Invalid, Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(2001, 2)), ErrorCode::Invalid, Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(1001001, 1001)), ErrorCode::Invalid,
                Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(0, 1)), ErrorCode::Invalid, Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(-30, 1)), ErrorCode::Invalid, Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(29.97, 1)), ErrorCode::Invalid, Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(nan_value(), 1)), ErrorCode::Invalid,
                Field::FpsNumerator);
    CHECK_ERROR(lbc::compute_video(with_fps(30, 0)), ErrorCode::Invalid, Field::FpsDenominator);
    CHECK_ERROR(lbc::compute_video(with_fps(30, 1002)), ErrorCode::Invalid, Field::FpsDenominator);
    CHECK_ERROR(lbc::compute_video(with_fps(30, inf_value())), ErrorCode::Invalid,
                Field::FpsDenominator);
}

LBC_TEST(bit_depth_invalid_vs_unsupported) {
    CHECK_ERROR(lbc::compute_video(with_bits(9)), ErrorCode::Unsupported, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(14)), ErrorCode::Unsupported, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(32)), ErrorCode::Unsupported, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(0)), ErrorCode::Invalid, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(-8)), ErrorCode::Invalid, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(8.5)), ErrorCode::Invalid, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(nan_value())), ErrorCode::Invalid, Field::BitDepth);
    CHECK_ERROR(lbc::compute_video(with_bits(inf_value())), ErrorCode::Invalid, Field::BitDepth);
}

LBC_TEST(unknown_color_format_is_unsupported) {
    CHECK_ERROR(lbc::compute_video(with_format(static_cast<ColorFormat>(0))),
                ErrorCode::Unsupported, Field::ColorFormat);
    CHECK_ERROR(lbc::compute_video(with_format(static_cast<ColorFormat>(4))),
                ErrorCode::Unsupported, Field::ColorFormat);
}

LBC_TEST(stream_bounds) {
    const auto one = lbc::compute_video(with_streams(1));
    REQUIRE(one.ok());
    const auto max = lbc::compute_video(with_streams(1024));
    REQUIRE(max.ok());
    CHECK_RATIONAL(max.value().required_bytes_per_second, 186624000ULL * 1024ULL, 1);
    CHECK_ERROR(lbc::compute_video(with_streams(0)), ErrorCode::Invalid, Field::Streams);
    CHECK_ERROR(lbc::compute_video(with_streams(1025)), ErrorCode::Invalid, Field::Streams);
    CHECK_ERROR(lbc::compute_video(with_streams(2.5)), ErrorCode::Invalid, Field::Streams);
    CHECK_ERROR(lbc::compute_video(with_streams(nan_value())), ErrorCode::Invalid, Field::Streams);
}

LBC_TEST(actual_bytes_bounds) {
    // 1920x1080 8bit RGB：最小 6,220,800 B/frame
    const auto at_min = lbc::compute_video(with_actual(base(), 6220800));
    REQUIRE(at_min.ok());
    CHECK_RATIONAL(at_min.value().comparison_minus_ideal_bytes_per_frame, 0, 1);
    const auto at_max = lbc::compute_video(with_actual(base(), 8589934592.0));  // 2^33
    REQUIRE(at_max.ok());
    CHECK_EQ(at_max.value().comparison_bytes_per_frame, 8589934592ULL);

    CHECK_ERROR(lbc::compute_video(with_actual(base(), 6220799)), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(with_actual(base(), 8589934593.0)), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(with_actual(base(), 0)), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(with_actual(base(), -1)), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(with_actual(base(), 6220800.5)), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(with_actual(base(), nan_value())), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
    CHECK_ERROR(lbc::compute_video(with_actual(base(), inf_value())), ErrorCode::Invalid,
                Field::ActualBytesPerFrame);
}

LBC_TEST(actual_bytes_ignored_unless_flagged) {
    lbc::VideoInput in = base();
    in.actual_bytes_per_frame = -1;  // has_actual が false なら検査も使用もしない
    const auto r = lbc::compute_video(in);
    REQUIRE(r.ok());
    CHECK(!r.value().has_actual_bytes_per_frame);
    CHECK_EQ(r.value().comparison_bytes_per_frame, 6220800ULL);
}

LBC_TEST(first_error_stops) {
    lbc::VideoInput in = base();
    in.width = 0;
    in.bit_depth = 9;
    in.streams = 0;
    CHECK_ERROR(lbc::compute_video(in), ErrorCode::Invalid, Field::Width);
    in.width = 1920;
    CHECK_ERROR(lbc::compute_video(in), ErrorCode::Unsupported, Field::BitDepth);
    in.bit_depth = 8;
    CHECK_ERROR(lbc::compute_video(in), ErrorCode::Invalid, Field::Streams);
}

LBC_TEST(upper_bound_composite_integer_fps) {
    const auto r = lbc::compute_video(video(32768, 32768, 1000, 1, 16, ColorFormat::Rgb444, 1024));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().ideal_bits_per_frame, 51539607552ULL);
    CHECK_RATIONAL(r.value().ideal_bytes_per_frame, 6442450944ULL, 1);
    CHECK_RATIONAL(r.value().required_bytes_per_second, 6597069766656000ULL, 1);
}

LBC_TEST(upper_bound_composite_fractional_fps_with_actual) {
    // 2^33 B/frame × 1000999/1001 fps × 1024 streams：64bitに収まり、overflowにならない。
    const auto r = lbc::compute_video(
        with_actual(video(32768, 32768, 1000999, 1001, 16, ColorFormat::Rgb444, 1024),
                    8589934592.0));
    REQUIRE(r.ok());
    CHECK_RATIONAL(r.value().required_bytes_per_second, 8804880319137185792ULL, 1001);
    CHECK_RATIONAL(r.value().ideal_bytes_per_second, 6603660239352889344ULL, 1001);
    CHECK_RATIONAL(r.value().comparison_minus_ideal_bytes_per_frame, 2147483648ULL, 1);
}

LBC_TEST(upper_bound_yuv420) {
    const auto r = lbc::compute_video(video(32768, 32768, 1000, 1, 16, ColorFormat::Yuv420, 1024));
    REQUIRE(r.ok());
    CHECK_EQ(r.value().samples_per_frame, 1610612736ULL);
    CHECK_EQ(r.value().ideal_bits_per_frame, 25769803776ULL);
    CHECK_EQ(r.value().minimum_bytes_per_frame, 3221225472ULL);
}
