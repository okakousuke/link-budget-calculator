// 外部依存のない最小テスト基盤と共通ヘルパ。
#ifndef LBC_TEST_SUPPORT_HPP
#define LBC_TEST_SUPPORT_HPP

#include <cstdint>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "lbc/compare.hpp"
#include "lbc/display.hpp"
#include "lbc/link.hpp"
#include "lbc/rational.hpp"
#include "lbc/types.hpp"
#include "lbc/video.hpp"

namespace lbct {

using TestFn = void (*)();

struct TestCase {
    const char* name;
    TestFn fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

inline int& failure_count() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char* name, TestFn fn) { registry().push_back(TestCase{name, fn}); }
};

template <typename T>
std::string show(const T& value) {
    std::ostringstream os;
    if constexpr (std::is_enum_v<T>) {
        os << static_cast<long long>(static_cast<std::underlying_type_t<T>>(value));
    } else if constexpr (std::is_floating_point_v<T>) {
        os.precision(17);
        os << value;
    } else {
        os << value;
    }
    return os.str();
}

// 符号の異なる整数同士でも -Wsign-compare を出さずに比較する。
template <typename A, typename B>
bool equal(const A& a, const B& b) {
    if constexpr (std::is_integral_v<A> && std::is_integral_v<B> &&
                  std::is_signed_v<A> != std::is_signed_v<B>) {
        if constexpr (std::is_signed_v<A>) {
            return a >= 0 && static_cast<std::make_unsigned_t<A>>(a) == b;
        } else {
            return b >= 0 && a == static_cast<std::make_unsigned_t<B>>(b);
        }
    } else {
        return a == b;
    }
}

inline void report(const char* file, int line, const std::string& message) {
    ++failure_count();
    std::cerr << file << ":" << line << ": FAIL: " << message << "\n";
}

inline double nan_value() { return std::numeric_limits<double>::quiet_NaN(); }
inline double inf_value() { return std::numeric_limits<double>::infinity(); }

inline lbc::Rational rat(std::uint64_t numerator, std::uint64_t denominator) {
    return lbc::Rational::make(numerator, denominator).value();
}

inline lbc::VideoInput video(double width, double height, double fps_numerator,
                             double fps_denominator, double bit_depth, lbc::ColorFormat format,
                             double streams = 1.0) {
    lbc::VideoInput in;
    in.width = width;
    in.height = height;
    in.fps_numerator = fps_numerator;
    in.fps_denominator = fps_denominator;
    in.bit_depth = bit_depth;
    in.color_format = format;
    in.streams = streams;
    return in;
}

inline lbc::VideoInput with_actual(lbc::VideoInput in, double actual_bytes_per_frame) {
    in.has_actual_bytes_per_frame = true;
    in.actual_bytes_per_frame = actual_bytes_per_frame;
    return in;
}

inline lbc::PcieInput pcie(double generation, double lanes) {
    lbc::PcieInput in;
    in.generation = generation;
    in.lanes = lanes;
    return in;
}

inline lbc::EthernetInput ethernet(double mac_rate_bits_per_second) {
    lbc::EthernetInput in;
    in.mac_rate_bits_per_second = mac_rate_bits_per_second;
    return in;
}

inline lbc::UartInput uart(double baud, lbc::UartParity parity = lbc::UartParity::None,
                           double stop_bits = 1.0, double data_bits = 8.0) {
    lbc::UartInput in;
    in.baud = baud;
    in.parity = parity;
    in.stop_bits = stop_bits;
    in.data_bits = data_bits;
    return in;
}

inline lbc::LinkInput pcie_link(double generation, double lanes) {
    lbc::LinkInput in;
    in.kind = lbc::LinkKind::Pcie;
    in.pcie = pcie(generation, lanes);
    return in;
}

inline lbc::LinkInput ethernet_link(double mac_rate_bits_per_second) {
    lbc::LinkInput in;
    in.kind = lbc::LinkKind::Ethernet;
    in.ethernet = ethernet(mac_rate_bits_per_second);
    return in;
}

inline lbc::LinkInput uart_link(const lbc::UartInput& config) {
    lbc::LinkInput in;
    in.kind = lbc::LinkKind::Uart;
    in.uart = config;
    return in;
}

}  // namespace lbct

#define LBC_TEST(name)                                                   \
    static void name();                                                  \
    static const ::lbct::Registrar name##_registrar(#name, &name);       \
    static void name()

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            ::lbct::report(__FILE__, __LINE__, "CHECK(" #cond ")");      \
        }                                                                \
    } while (0)

#define REQUIRE(cond)                                                    \
    do {                                                                 \
        if (!(cond)) {                                                   \
            ::lbct::report(__FILE__, __LINE__, "REQUIRE(" #cond ")");    \
            return;                                                      \
        }                                                                \
    } while (0)

#define CHECK_EQ(a, b)                                                                     \
    do {                                                                                   \
        const auto& lbct_a = (a);                                                          \
        const auto& lbct_b = (b);                                                          \
        if (!::lbct::equal(lbct_a, lbct_b)) {                                              \
            ::lbct::report(__FILE__, __LINE__,                                             \
                           std::string("CHECK_EQ(" #a ", " #b "): ") +                     \
                               ::lbct::show(lbct_a) + " != " + ::lbct::show(lbct_b));      \
        }                                                                                  \
    } while (0)

#define CHECK_RATIONAL(actual, num, den)                                                   \
    do {                                                                                   \
        const ::lbc::Rational lbct_q = (actual);                                           \
        CHECK_EQ(lbct_q.numerator(), static_cast<std::uint64_t>(num));                     \
        CHECK_EQ(lbct_q.denominator(), static_cast<std::uint64_t>(den));                   \
    } while (0)

#define CHECK_NEAR(actual, expected)                                                       \
    do {                                                                                   \
        const double lbct_x = (actual);                                                    \
        const double lbct_y = (expected);                                                  \
        if (!::lbc::display::nearly_equal(lbct_x, lbct_y)) {                               \
            ::lbct::report(__FILE__, __LINE__,                                             \
                           std::string("CHECK_NEAR(" #actual ", " #expected "): ") +       \
                               ::lbct::show(lbct_x) + " vs " + ::lbct::show(lbct_y));      \
        }                                                                                  \
    } while (0)

#define CHECK_ERROR(expr, expected_code, expected_field)                                   \
    do {                                                                                   \
        const auto lbct_r = (expr);                                                        \
        CHECK(!lbct_r.ok());                                                               \
        CHECK_EQ(lbct_r.error().code, expected_code);                                      \
        CHECK_EQ(lbct_r.error().field, expected_field);                                    \
    } while (0)

#endif  // LBC_TEST_SUPPORT_HPP
