#include "lbc/video.hpp"

#include "validate.hpp"

namespace lbc {

namespace {

Result<VideoResult> fail(const Error& error) {
    return Result<VideoResult>::failure(error);
}

Result<VideoResult> fail(ErrorCode code, Field field, double value) {
    return fail(Error{code, field, value});
}

Result<VideoResult> overflow() {
    return fail(ErrorCode::Overflow, Field::Arithmetic, 0.0);
}

// bytes_per_frame × fps × streams
Result<Rational> per_second(const Rational& bytes_per_frame, const Rational& fps,
                            std::uint64_t streams) {
    const Result<Rational> per_stream = multiply(bytes_per_frame, fps);
    if (!per_stream.ok()) {
        return per_stream;
    }
    return multiply(per_stream.value(), Rational::from_integer(streams));
}

}  // namespace

Result<VideoResult> compute_video(const VideoInput& in) {
    using detail::to_bounded_integer;
    using detail::to_positive_choice;

    const auto width = to_bounded_integer(in.width, 1, limits::kMaxDimension, Field::Width);
    if (!width.ok()) {
        return fail(width.error());
    }
    const auto height = to_bounded_integer(in.height, 1, limits::kMaxDimension, Field::Height);
    if (!height.ok()) {
        return fail(height.error());
    }

    const auto fps_num =
        to_bounded_integer(in.fps_numerator, 1, limits::kMaxFpsNumerator, Field::FpsNumerator);
    if (!fps_num.ok()) {
        return fail(fps_num.error());
    }
    const auto fps_den = to_bounded_integer(in.fps_denominator, 1, limits::kMaxFpsDenominator,
                                            Field::FpsDenominator);
    if (!fps_den.ok()) {
        return fail(fps_den.error());
    }
    if (fps_num.value() > limits::kMaxFps * fps_den.value()) {
        return fail(ErrorCode::Invalid, Field::FpsNumerator, in.fps_numerator);
    }

    const auto bit_depth = to_positive_choice(in.bit_depth, Field::BitDepth);
    if (!bit_depth.ok()) {
        return fail(bit_depth.error());
    }
    switch (bit_depth.value()) {
        case 8:
        case 10:
        case 12:
        case 16:
            break;
        default:
            return fail(ErrorCode::Unsupported, Field::BitDepth, in.bit_depth);
    }

    std::uint64_t sample_num = 0;
    std::uint64_t sample_den = 1;
    switch (in.color_format) {
        case ColorFormat::Rgb444:
            sample_num = 3;
            break;
        case ColorFormat::Yuv422:
            sample_num = 2;
            break;
        case ColorFormat::Yuv420:
            sample_num = 3;
            sample_den = 2;
            break;
        default:
            return fail(ErrorCode::Unsupported, Field::ColorFormat,
                        static_cast<double>(static_cast<std::uint32_t>(in.color_format)));
    }

    const auto streams = to_bounded_integer(in.streams, 1, limits::kMaxStreams, Field::Streams);
    if (!streams.ok()) {
        return fail(streams.error());
    }

    const bool needs_even_width =
        in.color_format == ColorFormat::Yuv422 || in.color_format == ColorFormat::Yuv420;
    const bool needs_even_height = in.color_format == ColorFormat::Yuv420;
    if (needs_even_width && width.value() % 2 != 0) {
        return fail(ErrorCode::Invalid, Field::Width, in.width);
    }
    if (needs_even_height && height.value() % 2 != 0) {
        return fail(ErrorCode::Invalid, Field::Height, in.height);
    }

    std::uint64_t pixels = 0;
    std::uint64_t scaled_samples = 0;
    std::uint64_t bits = 0;
    if (!checked_mul(width.value(), height.value(), pixels) ||
        !checked_mul(pixels, sample_num, scaled_samples)) {
        return overflow();
    }
    // 4:2:0 は幅・高さが偶数なので画素数は4の倍数で、×3/2 は厳密な整数になる。
    if (scaled_samples % sample_den != 0) {
        return fail(ErrorCode::Invalid, Field::Arithmetic, 0.0);
    }
    const std::uint64_t samples = scaled_samples / sample_den;
    if (!checked_mul(samples, bit_depth.value(), bits)) {
        return overflow();
    }

    const Result<Rational> ideal_bytes = Rational::make(bits, 8);
    if (!ideal_bytes.ok()) {
        return fail(ideal_bytes.error());
    }
    const std::uint64_t minimum_bytes = ceil_to_integer(ideal_bytes.value());

    std::uint64_t actual_bytes = 0;
    if (in.has_actual_bytes_per_frame) {
        const auto actual = to_bounded_integer(in.actual_bytes_per_frame, 1,
                                               limits::kMaxActualBytesPerFrame,
                                               Field::ActualBytesPerFrame);
        if (!actual.ok()) {
            return fail(actual.error());
        }
        if (actual.value() < minimum_bytes) {
            return fail(ErrorCode::Invalid, Field::ActualBytesPerFrame, in.actual_bytes_per_frame);
        }
        actual_bytes = actual.value();
    }
    const std::uint64_t comparison_bytes =
        in.has_actual_bytes_per_frame ? actual_bytes : minimum_bytes;

    const Result<Rational> fps = Rational::make(fps_num.value(), fps_den.value());
    if (!fps.ok()) {
        return fail(fps.error());
    }

    const Result<Rational> ideal_bps = per_second(ideal_bytes.value(), fps.value(), streams.value());
    if (!ideal_bps.ok()) {
        return fail(ideal_bps.error());
    }
    const Result<Rational> required_bps =
        per_second(Rational::from_integer(comparison_bytes), fps.value(), streams.value());
    if (!required_bps.ok()) {
        return fail(required_bps.error());
    }
    const Result<Rational> excess =
        subtract(Rational::from_integer(comparison_bytes), ideal_bytes.value());
    if (!excess.ok()) {
        return fail(excess.error());
    }

    VideoResult r;
    r.width = width.value();
    r.height = height.value();
    r.bit_depth = bit_depth.value();
    r.streams = streams.value();
    r.color_format = in.color_format;
    r.fps = fps.value();
    r.samples_per_frame = samples;
    r.ideal_bits_per_frame = bits;
    r.ideal_bytes_per_frame = ideal_bytes.value();
    r.minimum_bytes_per_frame = minimum_bytes;
    r.has_actual_bytes_per_frame = in.has_actual_bytes_per_frame;
    r.actual_bytes_per_frame = actual_bytes;
    r.comparison_bytes_per_frame = comparison_bytes;
    r.comparison_minus_ideal_bytes_per_frame = excess.value();
    r.ideal_bytes_per_second = ideal_bps.value();
    r.required_bytes_per_second = required_bps.value();
    return Result<VideoResult>::success(r);
}

}  // namespace lbc
