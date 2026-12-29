// ABI15：アクセス禁止ページで挟んだバッファで1000回呼び、範囲外の読み書きがあれば即座に異常終了させる。
// 併せて operator new の未解放数が増えないことを確認する。Windows 専用。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

#include "abi_test_util.h"
#include "lbc/c_abi.h"
#include "test_support.hpp"

namespace {
long long g_live = 0;
long long g_allocations = 0;
}  // namespace

void* operator new(std::size_t size) {
    void* p = std::malloc(size == 0 ? 1 : size);
    if (p == nullptr) {
        throw std::bad_alloc();
    }
    ++g_live;
    ++g_allocations;
    return p;
}
void operator delete(void* p) noexcept {
    if (p != nullptr) {
        --g_live;
        std::free(p);
    }
}
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }

namespace {

// [禁止][読み書き][禁止] の3ページ。
class GuardedPage {
public:
    GuardedPage() {
        SYSTEM_INFO info;
        GetSystemInfo(&info);
        size_ = info.dwPageSize;
        base_ = static_cast<unsigned char*>(
            VirtualAlloc(nullptr, size_ * 3, MEM_RESERVE, PAGE_NOACCESS));
        if (base_ != nullptr) {
            page_ = static_cast<unsigned char*>(
                VirtualAlloc(base_ + size_, size_, MEM_COMMIT, PAGE_READWRITE));
        }
    }
    ~GuardedPage() {
        if (base_ != nullptr) {
            VirtualFree(base_, 0, MEM_RELEASE);
        }
    }
    GuardedPage(const GuardedPage&) = delete;
    GuardedPage& operator=(const GuardedPage&) = delete;

    bool ok() const { return page_ != nullptr; }
    unsigned char* at_start() const { return page_; }
    unsigned char* at_end(std::size_t size) const { return page_ + size_ - size; }

private:
    std::size_t size_ = 0;
    unsigned char* base_ = nullptr;
    unsigned char* page_ = nullptr;
};

void make_assess(unsigned char* in) {
    std::memset(in, 0, 144);
    abi_set_u32(in, 0, 1);
    abi_set_u32(in, 4, 144);
    abi_set_u32(in, 8, 1);
    abi_set_u32(in, 12, 1);
    const double values[14] = {1920, 1080, 30, 1, 8, 1, 0, 2, 1, 0, 0, 0, 0, 8000};
    for (std::size_t i = 0; i < 14; ++i) {
        abi_set_f64(in, 32 + 8 * i, values[i]);
    }
}

void make_uart(unsigned char* in) {
    std::memset(in, 0, 56);
    abi_set_u32(in, 0, 1);
    abi_set_u32(in, 4, 56);
    const double values[5] = {9600, 8, 1, 100, 10000};
    for (std::size_t i = 0; i < 5; ++i) {
        abi_set_f64(in, 16 + 8 * i, values[i]);
    }
}

}  // namespace

LBC_TEST(abi15_1000_calls_inside_guard_pages) {
    GuardedPage in_page;
    GuardedPage out_page;
    REQUIRE(in_page.ok() && out_page.ok());
    unsigned char assess_ref[456];
    unsigned char uart_ref[104];
    unsigned char seed[144];
    make_assess(seed);
    REQUIRE(lbc_assess(seed, 144, assess_ref, 456) == 0);
    make_uart(seed);
    REQUIRE(lbc_uart_time(seed, 56, uart_ref, 104) == 0);

    const long long live = g_live;
    const long long allocations = g_allocations;
    int bad = 0;
    for (int i = 0; i < 1000; ++i) {
        const bool end = i % 2 == 0;
        unsigned char* in = end ? in_page.at_end(144) : in_page.at_start();
        unsigned char* out = end ? out_page.at_end(456) : out_page.at_start();
        make_assess(in);
        bad += lbc_assess(in, 144, out, 456) != 0 || std::memcmp(out, assess_ref, 456) != 0;
        abi_set_f64(in, 32, 0);
        bad += lbc_assess(in, 144, out, 456) != 1 || !abi_all(out, 32, 456, 0);

        in = end ? in_page.at_end(56) : in_page.at_start();
        out = end ? out_page.at_end(104) : out_page.at_start();
        make_uart(in);
        bad += lbc_uart_time(in, 56, out, 104) != 0 || std::memcmp(out, uart_ref, 104) != 0;
        abi_set_u32(in, 12, 1);
        bad += lbc_uart_time(in, 56, out, 104) != 103 || !abi_all(out, 32, 104, 0);
    }
    CHECK_EQ(bad, 0);
    CHECK_EQ(g_live, live);
    CHECK_EQ(g_allocations, allocations);
}

// ABI12：短い領域を宣言どおりの長さだけ確保し、不足分に触れない
LBC_TEST(abi12_short_buffers_are_not_touched_past_the_end) {
    GuardedPage in_page;
    GuardedPage out_page;
    REQUIRE(in_page.ok() && out_page.ok());
    for (std::size_t n = 0; n < 144; ++n) {
        CHECK_EQ(lbc_assess(in_page.at_end(n), n, out_page.at_end(456), 456), 101U);
    }
    unsigned char in[144];
    make_assess(in);
    for (std::size_t n = 0; n < 456; ++n) {
        CHECK_EQ(lbc_assess(in, 144, out_page.at_end(n), n), 101U);
    }
}
