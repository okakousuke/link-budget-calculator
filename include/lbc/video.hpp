// 非圧縮映像の理想payload・最小バイト境界・実格納サイズと必要帯域。
#ifndef LBC_VIDEO_HPP
#define LBC_VIDEO_HPP

#include <cstdint>

#include "lbc/rational.hpp"
#include "lbc/types.hpp"

namespace lbc {

// 理想サンプル数の係数。実際の格納形式（plane配置・stride・packing）は表さない。
enum class ColorFormat : std::uint32_t {
    Rgb444 = 1,  // RGB / YCbCr 4:4:4：画素数×3
    Yuv422 = 2,  // 画素数×2、幅は偶数
    Yuv420 = 3,  // 画素数×3/2、幅・高さは偶数
};

// 数値は double で受け、計算核内で検査してから整数化する。
struct VideoInput {
    double width = 0.0;
    double height = 0.0;
    double fps_numerator = 0.0;    // fps = 分子/分母（29.97 と 30000/1001 は別入力）
    double fps_denominator = 1.0;
    double bit_depth = 0.0;        // 8/10/12/16
    ColorFormat color_format = ColorFormat::Rgb444;
    double streams = 1.0;          // 同一仕様の独立映像ストリーム数
    bool has_actual_bytes_per_frame = false;
    double actual_bytes_per_frame = 0.0;  // 1ストリーム1フレームの実格納バイト数
};

struct VideoResult {
    std::uint64_t width = 0;
    std::uint64_t height = 0;
    std::uint64_t bit_depth = 0;
    std::uint64_t streams = 0;
    ColorFormat color_format = ColorFormat::Rgb444;
    Rational fps;

    std::uint64_t samples_per_frame = 0;
    std::uint64_t ideal_bits_per_frame = 0;
    Rational ideal_bytes_per_frame;            // bits/8（有理数）
    std::uint64_t minimum_bytes_per_frame = 0; // ceil(bits/8)
    bool has_actual_bytes_per_frame = false;
    std::uint64_t actual_bytes_per_frame = 0;
    // 容量比較に使うB/frame：実格納が指定されればその値、なければ最小バイト境界。
    std::uint64_t comparison_bytes_per_frame = 0;
    // 比較用B/frame − 理想B/frame（パディング・格納差）。
    Rational comparison_minus_ideal_bytes_per_frame;

    Rational ideal_bytes_per_second;     // 理想B/frame × fps × streams
    Rational required_bytes_per_second;  // 比較用B/frame × fps × streams
};

Result<VideoResult> compute_video(const VideoInput& input);

}  // namespace lbc

#endif  // LBC_VIDEO_HPP
