// 転送路の理論上限（片方向、SI単位のB/s）。
// PCIe：符号化後の理論値。Ethernet：公称MACデータレート÷8（物理符号化を再控除しない）。
// UART：8データbitのフレーム構成によるpayload B/s。いずれもユーザー効率ηは別途適用する。
#ifndef LBC_LINK_HPP
#define LBC_LINK_HPP

#include <cstdint>

#include "lbc/rational.hpp"
#include "lbc/types.hpp"

namespace lbc {

enum class LinkKind : std::uint32_t {
    Pcie = 1,
    Ethernet = 2,
    Uart = 3,
};

enum class UartParity : std::uint32_t {
    None = 0,
    Even = 1,
    Odd = 2,
};

struct PcieInput {
    double generation = 0.0;  // 1〜3
    double lanes = 0.0;       // 1/2/4/8/16
};

struct EthernetInput {
    double mac_rate_bits_per_second = 0.0;  // 公称MACデータレート（PHYボーレートではない）
};

struct UartInput {
    double baud = 0.0;
    double data_bits = 8.0;  // 8のみ対応
    UartParity parity = UartParity::None;
    double stop_bits = 1.0;  // 1/2のみ対応
};

struct LinkInput {
    LinkKind kind = LinkKind::Pcie;
    PcieInput pcie{};
    EthernetInput ethernet{};
    UartInput uart{};
};

struct LinkCapacity {
    LinkKind kind = LinkKind::Pcie;
    Rational theoretical_bytes_per_second;

    std::uint64_t pcie_generation = 0;
    std::uint64_t pcie_lanes = 0;
    std::uint64_t pcie_transfers_per_second_per_lane = 0;
    Rational pcie_encoding_efficiency;

    std::uint64_t ethernet_mac_rate_bits_per_second = 0;

    std::uint64_t uart_baud = 0;
    std::uint64_t uart_frame_bits = 0;  // start1 + data8 + parity(0/1) + stop(1/2)
    UartParity uart_parity = UartParity::None;
    std::uint64_t uart_stop_bits = 0;
};

Result<LinkCapacity> compute_pcie(const PcieInput& input);
Result<LinkCapacity> compute_ethernet(const EthernetInput& input);
Result<LinkCapacity> compute_uart(const UartInput& input);
Result<LinkCapacity> compute_link(const LinkInput& input);

// UART所要時間。理論時間＝byte数×フレームbit/baud、推定時間＝理論時間/η。
// 同期・待ち・フロー制御は含まず、ハードウェアの保証ではない。
struct UartTransferTime {
    std::uint64_t byte_count = 0;
    std::uint64_t frame_bits = 0;
    std::uint64_t efficiency_basis_points = 0;
    Rational theoretical_seconds;
    Rational estimated_seconds;
};

Result<UartTransferTime> uart_transfer_time(const UartInput& input, double byte_count,
                                            double efficiency_basis_points);

}  // namespace lbc

#endif  // LBC_LINK_HPP
