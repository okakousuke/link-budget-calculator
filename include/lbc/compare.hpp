// 仮定付き効率η、利用可能帯域、必要帯域との厳密比較。
// 判定は丸め前の有理数比較のみで決まり、表示用 double は判定に使わない。
#ifndef LBC_COMPARE_HPP
#define LBC_COMPARE_HPP

#include <cstdint>

#include "lbc/link.hpp"
#include "lbc/rational.hpp"
#include "lbc/types.hpp"
#include "lbc/video.hpp"

namespace lbc {

enum class Verdict : std::uint8_t {
    Fits = 1,     // 仮定上収まる（等値を含む、余裕0）
    Exceeds = 2,  // 仮定上超過
};

struct Comparison {
    Rational required_bytes_per_second;
    Rational usable_bytes_per_second;
    int ordering = 0;  // 必要<利用可能で -1、等値 0、必要>利用可能で 1
    Verdict verdict = Verdict::Fits;
    // 表示専用。分母は usable。等値では利用率 100.0、余裕率 0.0 ちょうど。
    double utilization_percent = 0.0;
    double headroom_percent = 0.0;  // 超過時は負
};

// η は basis point 1〜10000（0.01〜100%）の整数。未知の効率を推測しない。
Result<std::uint64_t> validate_efficiency_basis_points(double basis_points);
Result<Rational> efficiency_fraction(double basis_points);
Result<Rational> apply_efficiency(const Rational& theoretical_bytes_per_second,
                                  double efficiency_basis_points);

// usable が 0 なら invalid(arithmetic)。ゼロ除算はしない。
Result<Comparison> compare_rates(const Rational& required_bytes_per_second,
                                 const Rational& usable_bytes_per_second);

struct Assessment {
    VideoResult video;
    LinkCapacity link;
    std::uint64_t efficiency_basis_points = 0;
    Comparison comparison;
};

// 映像 → 転送路 → η → 比較の順に検査し、最初のエラーで停止する。
Result<Assessment> assess(const VideoInput& video, const LinkInput& link,
                          double efficiency_basis_points);

}  // namespace lbc

#endif  // LBC_COMPARE_HPP
