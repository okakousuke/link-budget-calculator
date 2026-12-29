#include "lbc/types.hpp"

namespace lbc {

const char* to_string(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::None: return "none";
        case ErrorCode::Invalid: return "invalid";
        case ErrorCode::Unsupported: return "unsupported";
        case ErrorCode::Overflow: return "overflow";
    }
    return "unknown";
}

const char* to_string(Field field) noexcept {
    switch (field) {
        case Field::None: return "none";
        case Field::Width: return "width";
        case Field::Height: return "height";
        case Field::FpsNumerator: return "fps_numerator";
        case Field::FpsDenominator: return "fps_denominator";
        case Field::BitDepth: return "bit_depth";
        case Field::ColorFormat: return "color_format";
        case Field::Streams: return "streams";
        case Field::ActualBytesPerFrame: return "actual_bytes_per_frame";
        case Field::LinkKind: return "link_kind";
        case Field::PcieGeneration: return "pcie_generation";
        case Field::PcieLanes: return "pcie_lanes";
        case Field::EthernetMacRate: return "ethernet_mac_rate";
        case Field::UartBaud: return "uart_baud";
        case Field::UartDataBits: return "uart_data_bits";
        case Field::UartParity: return "uart_parity";
        case Field::UartStopBits: return "uart_stop_bits";
        case Field::Efficiency: return "efficiency";
        case Field::ByteCount: return "byte_count";
        case Field::Arithmetic: return "arithmetic";
    }
    return "unknown";
}

}  // namespace lbc
