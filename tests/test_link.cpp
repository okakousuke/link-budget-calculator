// 転送路：PCIe Gen1–3、Ethernet MACレート、UARTフレームと所要時間。
#include "lbc/display.hpp"
#include "lbc/link.hpp"
#include "test_support.hpp"

using lbc::ErrorCode;
using lbc::Field;
using lbc::LinkKind;
using lbc::UartParity;
using lbct::ethernet;
using lbct::inf_value;
using lbct::nan_value;
using lbct::pcie;
using lbct::rat;
using lbct::uart;

LBC_TEST(pcie_all_generations_and_lanes) {
    const std::uint64_t lanes[] = {1, 2, 4, 8, 16};
    for (std::uint64_t n : lanes) {
        const double lane_count = static_cast<double>(n);
        const auto g1 = lbc::compute_pcie(pcie(1, lane_count));
        const auto g2 = lbc::compute_pcie(pcie(2, lane_count));
        const auto g3 = lbc::compute_pcie(pcie(3, lane_count));
        REQUIRE(g1.ok());
        REQUIRE(g2.ok());
        REQUIRE(g3.ok());
        CHECK_RATIONAL(g1.value().theoretical_bytes_per_second, 250000000ULL * n, 1);
        CHECK_RATIONAL(g2.value().theoretical_bytes_per_second, 500000000ULL * n, 1);
        // 8e9 × 128/130 × n / 8 = 12.8e9 × n / 13（独立式と厳密一致）
        CHECK(g3.value().theoretical_bytes_per_second == rat(8000000000ULL * 128ULL * n, 130ULL * 8ULL));
        CHECK(g3.value().theoretical_bytes_per_second == rat(12800000000ULL * n, 13));
        CHECK_EQ(g3.value().pcie_lanes, n);
    }
}

LBC_TEST(pcie_metadata) {
    const auto g1 = lbc::compute_pcie(pcie(1, 4));
    REQUIRE(g1.ok());
    CHECK_EQ(g1.value().kind, LinkKind::Pcie);
    CHECK_EQ(g1.value().pcie_generation, 1ULL);
    CHECK_EQ(g1.value().pcie_transfers_per_second_per_lane, 2500000000ULL);
    CHECK_RATIONAL(g1.value().pcie_encoding_efficiency, 4, 5);
    const auto g3 = lbc::compute_pcie(pcie(3, 1));
    REQUIRE(g3.ok());
    CHECK_EQ(g3.value().pcie_transfers_per_second_per_lane, 8000000000ULL);
    CHECK_RATIONAL(g3.value().pcie_encoding_efficiency, 64, 65);
}

LBC_TEST(pcie_invalid_and_unsupported) {
    CHECK_ERROR(lbc::compute_pcie(pcie(4, 1)), ErrorCode::Unsupported, Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_pcie(pcie(5, 1)), ErrorCode::Unsupported, Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_pcie(pcie(0, 1)), ErrorCode::Invalid, Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_pcie(pcie(-3, 1)), ErrorCode::Invalid, Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_pcie(pcie(2.5, 1)), ErrorCode::Invalid, Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_pcie(pcie(nan_value(), 1)), ErrorCode::Invalid, Field::PcieGeneration);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, 3)), ErrorCode::Unsupported, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, 12)), ErrorCode::Unsupported, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, 32)), ErrorCode::Unsupported, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, 0)), ErrorCode::Invalid, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, 1.5)), ErrorCode::Invalid, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, inf_value())), ErrorCode::Invalid, Field::PcieLanes);
    CHECK_ERROR(lbc::compute_pcie(pcie(3, 1e30)), ErrorCode::Unsupported, Field::PcieLanes);
}

LBC_TEST(ethernet_mac_rate_bounds) {
    const auto one = lbc::compute_ethernet(ethernet(1));
    REQUIRE(one.ok());
    CHECK_RATIONAL(one.value().theoretical_bytes_per_second, 1, 8);
    const auto gbe = lbc::compute_ethernet(ethernet(1e9));
    REQUIRE(gbe.ok());
    CHECK_RATIONAL(gbe.value().theoretical_bytes_per_second, 125000000, 1);
    CHECK_EQ(gbe.value().ethernet_mac_rate_bits_per_second, 1000000000ULL);
    const auto mgbe = lbc::compute_ethernet(ethernet(2.5e9));
    REQUIRE(mgbe.ok());
    CHECK_RATIONAL(mgbe.value().theoretical_bytes_per_second, 312500000, 1);
    const auto max = lbc::compute_ethernet(ethernet(1.6e12));
    REQUIRE(max.ok());
    CHECK_RATIONAL(max.value().theoretical_bytes_per_second, 200000000000ULL, 1);

    CHECK_ERROR(lbc::compute_ethernet(ethernet(1600000000001.0)), ErrorCode::Invalid,
                Field::EthernetMacRate);
    CHECK_ERROR(lbc::compute_ethernet(ethernet(0)), ErrorCode::Invalid, Field::EthernetMacRate);
    CHECK_ERROR(lbc::compute_ethernet(ethernet(-1e9)), ErrorCode::Invalid, Field::EthernetMacRate);
    CHECK_ERROR(lbc::compute_ethernet(ethernet(10.5)), ErrorCode::Invalid, Field::EthernetMacRate);
    CHECK_ERROR(lbc::compute_ethernet(ethernet(nan_value())), ErrorCode::Invalid,
                Field::EthernetMacRate);
    CHECK_ERROR(lbc::compute_ethernet(ethernet(inf_value())), ErrorCode::Invalid,
                Field::EthernetMacRate);
}

LBC_TEST(uart_frame_bits_for_all_supported_configs) {
    struct Case {
        UartParity parity;
        double stop;
        std::uint64_t bits;
    };
    const Case cases[] = {
        {UartParity::None, 1, 10}, {UartParity::Even, 1, 11}, {UartParity::Odd, 1, 11},
        {UartParity::None, 2, 11}, {UartParity::Even, 2, 12}, {UartParity::Odd, 2, 12},
    };
    for (const Case& c : cases) {
        const auto r = lbc::compute_uart(uart(9600, c.parity, c.stop));
        REQUIRE(r.ok());
        CHECK_EQ(r.value().uart_frame_bits, c.bits);
        CHECK(r.value().theoretical_bytes_per_second == rat(9600, c.bits));
    }
    const auto n81 = lbc::compute_uart(uart(9600));
    REQUIRE(n81.ok());
    CHECK_RATIONAL(n81.value().theoretical_bytes_per_second, 960, 1);
    CHECK_EQ(n81.value().kind, LinkKind::Uart);
}

LBC_TEST(uart_baud_bounds) {
    const auto low = lbc::compute_uart(uart(1));
    REQUIRE(low.ok());
    CHECK_RATIONAL(low.value().theoretical_bytes_per_second, 1, 10);
    const auto high = lbc::compute_uart(uart(1e8));
    REQUIRE(high.ok());
    CHECK_RATIONAL(high.value().theoretical_bytes_per_second, 10000000, 1);
    CHECK_ERROR(lbc::compute_uart(uart(100000001)), ErrorCode::Invalid, Field::UartBaud);
    CHECK_ERROR(lbc::compute_uart(uart(0)), ErrorCode::Invalid, Field::UartBaud);
    CHECK_ERROR(lbc::compute_uart(uart(-9600)), ErrorCode::Invalid, Field::UartBaud);
    CHECK_ERROR(lbc::compute_uart(uart(9600.5)), ErrorCode::Invalid, Field::UartBaud);
    CHECK_ERROR(lbc::compute_uart(uart(nan_value())), ErrorCode::Invalid, Field::UartBaud);
}

LBC_TEST(uart_invalid_and_unsupported_frame) {
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 1, 7)), ErrorCode::Unsupported,
                Field::UartDataBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 1, 9)), ErrorCode::Unsupported,
                Field::UartDataBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 1, 0)), ErrorCode::Invalid,
                Field::UartDataBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 1, nan_value())),
                ErrorCode::Invalid, Field::UartDataBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, static_cast<UartParity>(3))), ErrorCode::Unsupported,
                Field::UartParity);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 1.5)), ErrorCode::Unsupported,
                Field::UartStopBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 3)), ErrorCode::Unsupported,
                Field::UartStopBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, 0)), ErrorCode::Invalid,
                Field::UartStopBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, -1)), ErrorCode::Invalid,
                Field::UartStopBits);
    CHECK_ERROR(lbc::compute_uart(uart(9600, UartParity::None, nan_value())), ErrorCode::Invalid,
                Field::UartStopBits);
}

LBC_TEST(link_dispatch_and_unknown_kind) {
    const auto p = lbc::compute_link(lbct::pcie_link(2, 1));
    REQUIRE(p.ok());
    CHECK_RATIONAL(p.value().theoretical_bytes_per_second, 500000000, 1);
    const auto e = lbc::compute_link(lbct::ethernet_link(1e9));
    REQUIRE(e.ok());
    CHECK_EQ(e.value().kind, LinkKind::Ethernet);
    const auto u = lbc::compute_link(lbct::uart_link(uart(9600)));
    REQUIRE(u.ok());
    CHECK_EQ(u.value().kind, LinkKind::Uart);

    lbc::LinkInput unknown = lbct::pcie_link(2, 1);
    unknown.kind = static_cast<LinkKind>(0);
    CHECK_ERROR(lbc::compute_link(unknown), ErrorCode::Unsupported, Field::LinkKind);
    unknown.kind = static_cast<LinkKind>(4);
    CHECK_ERROR(lbc::compute_link(unknown), ErrorCode::Unsupported, Field::LinkKind);
}

LBC_TEST(uart_transfer_time_theoretical_and_estimated) {
    const auto one = lbc::uart_transfer_time(uart(9600), 1, 10000);
    REQUIRE(one.ok());
    CHECK_RATIONAL(one.value().theoretical_seconds, 1, 960);
    CHECK_RATIONAL(one.value().estimated_seconds, 1, 960);  // η=100% では一致
    CHECK_NEAR(lbc::display::milliseconds(one.value().theoretical_seconds), 1.0416666666666667);

    const auto half = lbc::uart_transfer_time(uart(9600), 100, 5000);
    REQUIRE(half.ok());
    CHECK_RATIONAL(half.value().theoretical_seconds, 5, 48);
    CHECK_RATIONAL(half.value().estimated_seconds, 5, 24);
    CHECK_EQ(half.value().efficiency_basis_points, 5000ULL);

    const auto eighty = lbc::uart_transfer_time(uart(9600), 100, 8000);
    REQUIRE(eighty.ok());
    CHECK_RATIONAL(eighty.value().estimated_seconds, 25, 192);

    const auto e82 = lbc::uart_transfer_time(uart(115200, UartParity::Even, 2), 1, 10000);
    REQUIRE(e82.ok());
    CHECK_EQ(e82.value().frame_bits, 12ULL);
    CHECK_RATIONAL(e82.value().theoretical_seconds, 1, 9600);
}

LBC_TEST(uart_transfer_time_bounds_and_errors) {
    // 上限複合：2^33 byte、8O2、baud 1、η 1bp
    const auto worst = lbc::uart_transfer_time(uart(1, UartParity::Odd, 2), 8589934592.0, 1);
    REQUIRE(worst.ok());
    CHECK_RATIONAL(worst.value().theoretical_seconds, 103079215104ULL, 1);
    CHECK_RATIONAL(worst.value().estimated_seconds, 1030792151040000ULL, 1);

    CHECK_ERROR(lbc::uart_transfer_time(uart(9600), 0, 10000), ErrorCode::Invalid,
                Field::ByteCount);
    CHECK_ERROR(lbc::uart_transfer_time(uart(9600), 8589934593.0, 10000), ErrorCode::Invalid,
                Field::ByteCount);
    CHECK_ERROR(lbc::uart_transfer_time(uart(9600), 1.5, 10000), ErrorCode::Invalid,
                Field::ByteCount);
    CHECK_ERROR(lbc::uart_transfer_time(uart(9600), nan_value(), 10000), ErrorCode::Invalid,
                Field::ByteCount);
    CHECK_ERROR(lbc::uart_transfer_time(uart(9600), 1, 0), ErrorCode::Invalid, Field::Efficiency);
    CHECK_ERROR(lbc::uart_transfer_time(uart(9600), 1, 10001), ErrorCode::Invalid,
                Field::Efficiency);
    // 設定エラーが先に報告される
    CHECK_ERROR(lbc::uart_transfer_time(uart(0), 0, 0), ErrorCode::Invalid, Field::UartBaud);
}
