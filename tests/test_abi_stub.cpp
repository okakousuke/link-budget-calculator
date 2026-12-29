// アダプターのエラー変換だけの試験。計算核の assess / uart_transfer_time をこのファイルの代役に差し替え、
// 通常入力では到達しない Overflow・Arithmetic を含む全 code×field を C ABI 入口から確認する。
// 代役の結果であり、「実際の計算核からABI経由で到達できる」ことの証拠にはしない。
#include <array>
#include <cstdint>

#include "abi_test_util.h"
#include "lbc/c_abi.h"
#include "test_support.hpp"

namespace {
lbc::Error g_error;
int g_calls = 0;
}  // namespace

namespace lbc {
Result<Assessment> assess(const VideoInput&, const LinkInput&, double) {
    ++g_calls;
    return Result<Assessment>::failure(g_error);
}
Result<UartTransferTime> uart_transfer_time(const UartInput&, double, double) {
    ++g_calls;
    return Result<UartTransferTime>::failure(g_error);
}
}  // namespace lbc

LBC_TEST(abi24_27_stub_every_code_and_field_is_mapped) {
    std::array<unsigned char, 144> in{};
    abi_set_u32(in.data(), 0, 1);
    abi_set_u32(in.data(), 4, 144);
    std::array<unsigned char, 56> uart_in{};
    abi_set_u32(uart_in.data(), 0, 1);
    abi_set_u32(uart_in.data(), 4, 56);

    for (std::uint32_t code = 1; code <= 3; ++code) {
        for (std::uint32_t field = 0; field <= 19; ++field) {
            const double value = field == 19 ? 0.0 : -0.0;
            g_error = lbc::Error{static_cast<lbc::ErrorCode>(code), static_cast<lbc::Field>(field),
                                 value};
            std::array<unsigned char, 456> out;
            out.fill(0xAB);
            CHECK_EQ(lbc_assess(in.data(), in.size(), out.data(), out.size()), code);
            CHECK_EQ(abi_u32(out.data(), 4), 456U);
            CHECK_EQ(abi_u32(out.data(), 8), code);
            CHECK_EQ(abi_u32(out.data(), 12), field);
            CHECK_EQ(abi_u64(out.data(), 24), abi_bits(value));
            CHECK(abi_all(out.data(), 16, 24, 0) != 0);
            CHECK(abi_all(out.data(), 32, 456, 0) != 0);

            std::array<unsigned char, 104> uart_out;
            uart_out.fill(0xAB);
            CHECK_EQ(lbc_uart_time(uart_in.data(), uart_in.size(), uart_out.data(),
                                   uart_out.size()),
                     code);
            CHECK_EQ(abi_u32(uart_out.data(), 4), 104U);
            CHECK_EQ(abi_u32(uart_out.data(), 8), code);
            CHECK_EQ(abi_u32(uart_out.data(), 12), field);
            CHECK_EQ(abi_u64(uart_out.data(), 24), abi_bits(value));
            CHECK(abi_all(uart_out.data(), 32, 104, 0) != 0);
        }
    }
    CHECK_EQ(g_calls, 120);
}

LBC_TEST(abi13_stub_core_is_not_called_on_boundary_errors) {
    g_calls = 0;
    std::array<unsigned char, 144> in{};
    std::array<unsigned char, 456> out{};
    abi_set_u32(in.data(), 0, 1);
    abi_set_u32(in.data(), 4, 144);
    abi_set_u32(in.data(), 16, 2);
    CHECK_EQ(lbc_assess(in.data(), in.size(), out.data(), out.size()), 105U);
    abi_set_u32(in.data(), 28, 1);
    CHECK_EQ(lbc_assess(in.data(), in.size(), out.data(), out.size()), 103U);
    CHECK_EQ(lbc_assess(in.data(), 143, out.data(), out.size()), 101U);
    CHECK_EQ(lbc_assess(nullptr, 0, out.data(), out.size()), 100U);
    CHECK_EQ(g_calls, 0);
}
