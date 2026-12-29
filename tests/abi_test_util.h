/* ABI試験用（C / C++ 共用）：バイト配列の little endian 読み書き。アダプター実装とは独立に持つ。 */
#ifndef LBC_ABI_TEST_UTIL_H
#define LBC_ABI_TEST_UTIL_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline uint32_t abi_u32(const unsigned char* p, size_t at) {
    return (uint32_t)p[at] | ((uint32_t)p[at + 1] << 8) | ((uint32_t)p[at + 2] << 16) |
           ((uint32_t)p[at + 3] << 24);
}

static inline uint64_t abi_u64(const unsigned char* p, size_t at) {
    return (uint64_t)abi_u32(p, at) | ((uint64_t)abi_u32(p, at + 4) << 32);
}

static inline double abi_f64(const unsigned char* p, size_t at) {
    const uint64_t bits = abi_u64(p, at);
    double v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

static inline uint64_t abi_bits(double v) {
    uint64_t bits;
    memcpy(&bits, &v, sizeof bits);
    return bits;
}

static inline void abi_set_u32(unsigned char* p, size_t at, uint32_t v) {
    int i;
    for (i = 0; i < 4; ++i) {
        p[at + (size_t)i] = (unsigned char)(v >> (8 * i));
    }
}

static inline void abi_set_f64(unsigned char* p, size_t at, double v) {
    const uint64_t bits = abi_bits(v);
    abi_set_u32(p, at, (uint32_t)bits);
    abi_set_u32(p, at + 4, (uint32_t)(bits >> 32));
}

/* [from, to) がすべて value か。 */
static inline int abi_all(const unsigned char* p, size_t from, size_t to, unsigned char value) {
    size_t i;
    for (i = from; i < to; ++i) {
        if (p[i] != value) {
            return 0;
        }
    }
    return 1;
}

#endif /* LBC_ABI_TEST_UTIL_H */
