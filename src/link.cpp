#include "lbc/link.hpp"

#include <cmath>

#include "lbc/compare.hpp"
#include "validate.hpp"

namespace lbc {

namespace {

Result<LinkCapacity> fail(const Error& error) {
    return Result<LinkCapacity>::failure(error);
}

Result<LinkCapacity> fail(ErrorCode code, Field field, double value) {
    return fail(Error{code, field, value});
}

Result<UartTransferTime> fail_time(const Error& error) {
    return Result<UartTransferTime>::failure(error);
}

}  // namespace

Result<LinkCapacity> compute_pcie(const PcieInput& in) {
    const auto generation = detail::to_positive_choice(in.generation, Field::PcieGeneration);
    if (!generation.ok()) {
        return fail(generation.error());
    }
    std::uint64_t transfers_per_second = 0;
    std::uint64_t encoding_num = 0;
    std::uint64_t encoding_den = 0;
    switch (generation.value()) {
        case 1:  // 2.5 GT/s, 8b/10b
            transfers_per_second = 2'500'000'000ULL;
            encoding_num = 8;
            encoding_den = 10;
            break;
        case 2:  // 5 GT/s, 8b/10b
            transfers_per_second = 5'000'000'000ULL;
            encoding_num = 8;
            encoding_den = 10;
            break;
        case 3:  // 8 GT/s, 128b/130b
            transfers_per_second = 8'000'000'000ULL;
            encoding_num = 128;
            encoding_den = 130;
            break;
        default:
            return fail(ErrorCode::Unsupported, Field::PcieGeneration, in.generation);
    }

    const auto lanes = detail::to_positive_choice(in.lanes, Field::PcieLanes);
    if (!lanes.ok()) {
        return fail(lanes.error());
    }
    switch (lanes.value()) {
        case 1:
        case 2:
        case 4:
        case 8:
        case 16:
            break;
        default:
            return fail(ErrorCode::Unsupported, Field::PcieLanes, in.lanes);
    }

    const Result<Rational> encoding = Rational::make(encoding_num, encoding_den);
    if (!encoding.ok()) {
        return fail(encoding.error());
    }
    std::uint64_t raw_bits_per_second = 0;
    if (!checked_mul(transfers_per_second, lanes.value(), raw_bits_per_second)) {
        return fail(ErrorCode::Overflow, Field::Arithmetic, 0.0);
    }
    const Result<Rational> raw_bytes = Rational::make(raw_bits_per_second, 8);
    if (!raw_bytes.ok()) {
        return fail(raw_bytes.error());
    }
    const Result<Rational> theoretical = multiply(raw_bytes.value(), encoding.value());
    if (!theoretical.ok()) {
        return fail(theoretical.error());
    }

    LinkCapacity cap;
    cap.kind = LinkKind::Pcie;
    cap.theoretical_bytes_per_second = theoretical.value();
    cap.pcie_generation = generation.value();
    cap.pcie_lanes = lanes.value();
    cap.pcie_transfers_per_second_per_lane = transfers_per_second;
    cap.pcie_encoding_efficiency = encoding.value();
    return Result<LinkCapacity>::success(cap);
}

Result<LinkCapacity> compute_ethernet(const EthernetInput& in) {
    const auto rate = detail::to_bounded_integer(in.mac_rate_bits_per_second, 1,
                                                 limits::kMaxEthernetMacRate,
                                                 Field::EthernetMacRate);
    if (!rate.ok()) {
        return fail(rate.error());
    }
    const Result<Rational> theoretical = Rational::make(rate.value(), 8);
    if (!theoretical.ok()) {
        return fail(theoretical.error());
    }

    LinkCapacity cap;
    cap.kind = LinkKind::Ethernet;
    cap.theoretical_bytes_per_second = theoretical.value();
    cap.ethernet_mac_rate_bits_per_second = rate.value();
    return Result<LinkCapacity>::success(cap);
}

Result<LinkCapacity> compute_uart(const UartInput& in) {
    const auto baud = detail::to_bounded_integer(in.baud, 1, limits::kMaxUartBaud, Field::UartBaud);
    if (!baud.ok()) {
        return fail(baud.error());
    }

    const auto data_bits = detail::to_positive_choice(in.data_bits, Field::UartDataBits);
    if (!data_bits.ok()) {
        return fail(data_bits.error());
    }
    if (data_bits.value() != 8) {
        return fail(ErrorCode::Unsupported, Field::UartDataBits, in.data_bits);
    }

    std::uint64_t parity_bits = 0;
    switch (in.parity) {
        case UartParity::None:
            parity_bits = 0;
            break;
        case UartParity::Even:
        case UartParity::Odd:
            parity_bits = 1;
            break;
        default:
            return fail(ErrorCode::Unsupported, Field::UartParity,
                        static_cast<double>(static_cast<std::uint32_t>(in.parity)));
    }

    // 1.5 stop bit は実在する設定なので invalid ではなく unsupported とする。
    if (!std::isfinite(in.stop_bits) || in.stop_bits <= 0.0) {
        return fail(ErrorCode::Invalid, Field::UartStopBits, in.stop_bits);
    }
    std::uint64_t stop_bits = 0;
    if (in.stop_bits == 1.0) {
        stop_bits = 1;
    } else if (in.stop_bits == 2.0) {
        stop_bits = 2;
    } else {
        return fail(ErrorCode::Unsupported, Field::UartStopBits, in.stop_bits);
    }

    const std::uint64_t frame_bits = 1 + data_bits.value() + parity_bits + stop_bits;
    const Result<Rational> theoretical = Rational::make(baud.value(), frame_bits);
    if (!theoretical.ok()) {
        return fail(theoretical.error());
    }

    LinkCapacity cap;
    cap.kind = LinkKind::Uart;
    cap.theoretical_bytes_per_second = theoretical.value();
    cap.uart_baud = baud.value();
    cap.uart_frame_bits = frame_bits;
    cap.uart_parity = in.parity;
    cap.uart_stop_bits = stop_bits;
    return Result<LinkCapacity>::success(cap);
}

Result<LinkCapacity> compute_link(const LinkInput& in) {
    switch (in.kind) {
        case LinkKind::Pcie:
            return compute_pcie(in.pcie);
        case LinkKind::Ethernet:
            return compute_ethernet(in.ethernet);
        case LinkKind::Uart:
            return compute_uart(in.uart);
        default:
            return fail(ErrorCode::Unsupported, Field::LinkKind,
                        static_cast<double>(static_cast<std::uint32_t>(in.kind)));
    }
}

Result<UartTransferTime> uart_transfer_time(const UartInput& in, double byte_count,
                                            double efficiency_basis_points) {
    const Result<LinkCapacity> link = compute_uart(in);
    if (!link.ok()) {
        return fail_time(link.error());
    }
    const auto count = detail::to_bounded_integer(byte_count, 1, limits::kMaxUartByteCount,
                                                  Field::ByteCount);
    if (!count.ok()) {
        return fail_time(count.error());
    }
    const auto basis_points = validate_efficiency_basis_points(efficiency_basis_points);
    if (!basis_points.ok()) {
        return fail_time(basis_points.error());
    }
    const Result<Rational> eta = efficiency_fraction(efficiency_basis_points);
    if (!eta.ok()) {
        return fail_time(eta.error());
    }

    std::uint64_t total_bits = 0;
    if (!checked_mul(count.value(), link.value().uart_frame_bits, total_bits)) {
        return fail_time(Error{ErrorCode::Overflow, Field::Arithmetic, 0.0});
    }
    const Result<Rational> theoretical = Rational::make(total_bits, link.value().uart_baud);
    if (!theoretical.ok()) {
        return fail_time(theoretical.error());
    }
    const Result<Rational> estimated = divide(theoretical.value(), eta.value());
    if (!estimated.ok()) {
        return fail_time(estimated.error());
    }

    UartTransferTime t;
    t.byte_count = count.value();
    t.frame_bits = link.value().uart_frame_bits;
    t.efficiency_basis_points = basis_points.value();
    t.theoretical_seconds = theoretical.value();
    t.estimated_seconds = estimated.value();
    return Result<UartTransferTime>::success(t);
}

}  // namespace lbc
