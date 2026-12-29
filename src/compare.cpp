#include "lbc/compare.hpp"

#include "validate.hpp"

namespace lbc {

Result<std::uint64_t> validate_efficiency_basis_points(double basis_points) {
    return detail::to_bounded_integer(basis_points, limits::kMinEfficiencyBasisPoints,
                                      limits::kMaxEfficiencyBasisPoints, Field::Efficiency);
}

Result<Rational> efficiency_fraction(double basis_points) {
    const auto bp = validate_efficiency_basis_points(basis_points);
    if (!bp.ok()) {
        return Result<Rational>::failure(bp.error());
    }
    return Rational::make(bp.value(), limits::kMaxEfficiencyBasisPoints);
}

Result<Rational> apply_efficiency(const Rational& theoretical_bytes_per_second,
                                  double efficiency_basis_points) {
    const Result<Rational> eta = efficiency_fraction(efficiency_basis_points);
    if (!eta.ok()) {
        return eta;
    }
    return multiply(theoretical_bytes_per_second, eta.value());
}

Result<Comparison> compare_rates(const Rational& required, const Rational& usable) {
    if (usable.is_zero()) {
        return Result<Comparison>::failure(Error{ErrorCode::Invalid, Field::Arithmetic, 0.0});
    }
    // 共通分母 (required.den × usable.den) を掛けた整数同士を128bitで比較する。
    const U128 required_scaled = mul_wide(required.numerator(), usable.denominator());
    const U128 usable_scaled = mul_wide(usable.numerator(), required.denominator());
    const int ordering = compare_wide(required_scaled, usable_scaled);

    Comparison c;
    c.required_bytes_per_second = required;
    c.usable_bytes_per_second = usable;
    c.ordering = ordering;
    c.verdict = ordering <= 0 ? Verdict::Fits : Verdict::Exceeds;

    const double usable_d = wide_to_double(usable_scaled);
    c.utilization_percent = wide_to_double(required_scaled) / usable_d * 100.0;
    if (ordering <= 0) {
        c.headroom_percent =
            wide_to_double(sub_wide(usable_scaled, required_scaled)) / usable_d * 100.0;
    } else {
        c.headroom_percent =
            -(wide_to_double(sub_wide(required_scaled, usable_scaled)) / usable_d * 100.0);
    }
    return Result<Comparison>::success(c);
}

Result<Assessment> assess(const VideoInput& video_input, const LinkInput& link_input,
                          double efficiency_basis_points) {
    const Result<VideoResult> video = compute_video(video_input);
    if (!video.ok()) {
        return Result<Assessment>::failure(video.error());
    }
    const Result<LinkCapacity> link = compute_link(link_input);
    if (!link.ok()) {
        return Result<Assessment>::failure(link.error());
    }
    const auto basis_points = validate_efficiency_basis_points(efficiency_basis_points);
    if (!basis_points.ok()) {
        return Result<Assessment>::failure(basis_points.error());
    }
    const Result<Rational> usable =
        apply_efficiency(link.value().theoretical_bytes_per_second, efficiency_basis_points);
    if (!usable.ok()) {
        return Result<Assessment>::failure(usable.error());
    }
    const Result<Comparison> comparison =
        compare_rates(video.value().required_bytes_per_second, usable.value());
    if (!comparison.ok()) {
        return Result<Assessment>::failure(comparison.error());
    }

    Assessment a;
    a.video = video.value();
    a.link = link.value();
    a.efficiency_basis_points = basis_points.value();
    a.comparison = comparison.value();
    return Result<Assessment>::success(a);
}

}  // namespace lbc
