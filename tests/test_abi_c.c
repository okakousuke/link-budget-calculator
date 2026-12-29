/* C言語からの C ABI 試験。期待値とオフセットは設計 v0.4〜v0.6 の数値を直接書く。 */
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "abi_test_util.h"
#include "lbc/c_abi.h"

static int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            ++failures;                                                    \
            fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                  \
    } while (0)

#define CHECK_RATIO(p, at, num, den)               \
    do {                                           \
        CHECK(abi_u64((p), (at)) == (num));        \
        CHECK(abi_u64((p), (at) + 8) == (den));    \
    } while (0)

enum { IN = 144, OUT = 456, UIN = 56, UOUT = 104, GUARD = 32 };

typedef struct {
    unsigned char before[GUARD];
    unsigned char data[OUT];
    unsigned char after[GUARD];
} Buffer;

static void fill(Buffer* b, unsigned char v) { memset(b, v, sizeof *b); }

static int guards_ok(const Buffer* b, size_t used, unsigned char v) {
    return abi_all(b->before, 0, GUARD, v) && abi_all(b->data, used, OUT, v) &&
           abi_all(b->after, 0, GUARD, v);
}

/* 1080p30 8bit RGB / PCIe Gen2 x1 / 80% */
static void base_input(unsigned char* in) {
    memset(in, 0, IN);
    abi_set_u32(in, 0, 1);
    abi_set_u32(in, 4, 144);
    abi_set_u32(in, 8, 1);
    abi_set_u32(in, 12, 1);
    abi_set_f64(in, 32, 1920);
    abi_set_f64(in, 40, 1080);
    abi_set_f64(in, 48, 30);
    abi_set_f64(in, 56, 1);
    abi_set_f64(in, 64, 8);
    abi_set_f64(in, 72, 1);
    abi_set_f64(in, 88, 2);
    abi_set_f64(in, 96, 1);
    abi_set_f64(in, 136, 8000);
}

/* 9600 8N1、100 byte、100% */
static void base_uart(unsigned char* in) {
    memset(in, 0, UIN);
    abi_set_u32(in, 0, 1);
    abi_set_u32(in, 4, 56);
    abi_set_f64(in, 16, 9600);
    abi_set_f64(in, 24, 8);
    abi_set_f64(in, 32, 1);
    abi_set_f64(in, 40, 100);
    abi_set_f64(in, 48, 10000);
}

/* 失敗：ヘッダは版・長・code・field・value、成功部は全バイト0（ABI22）。 */
static int failed_with(const unsigned char* out, uint32_t size, uint32_t code, uint32_t field,
                       double value) {
    return abi_u32(out, 0) == 1 && abi_u32(out, 4) == size && abi_u32(out, 8) == code &&
           abi_u32(out, 12) == field && abi_all(out, 16, 24, 0) &&
           (isnan(value) ? isnan(abi_f64(out, 24)) : abi_u64(out, 24) == abi_bits(value)) &&
           abi_all(out, 32, size, 0);
}

static void expect_assess_error(const unsigned char* in, uint32_t code, uint32_t field,
                                double value, int line) {
    Buffer b;
    uint32_t rc;
    fill(&b, 0xA5);
    rc = lbc_assess(in, IN, b.data, OUT);
    if (rc != code || !failed_with(b.data, OUT, code, field, value) || !guards_ok(&b, OUT, 0xA5)) {
        ++failures;
        fprintf(stderr, "line %d: FAIL: assess rc=%u code=%u field=%u value=%.17g\n", line,
                (unsigned)rc, (unsigned)abi_u32(b.data, 8), (unsigned)abi_u32(b.data, 12),
                abi_f64(b.data, 24));
    }
}

static void expect_uart_error(const unsigned char* in, uint32_t code, uint32_t field, double value,
                              int line) {
    Buffer b;
    uint32_t rc;
    fill(&b, 0x5A);
    rc = lbc_uart_time(in, UIN, b.data, UOUT);
    if (rc != code || !failed_with(b.data, UOUT, code, field, value) ||
        !guards_ok(&b, UOUT, 0x5A)) {
        ++failures;
        fprintf(stderr, "line %d: FAIL: uart rc=%u code=%u field=%u value=%.17g\n", line,
                (unsigned)rc, (unsigned)abi_u32(b.data, 8), (unsigned)abi_u32(b.data, 12),
                abi_f64(b.data, 24));
    }
}

/* 入力の1項目だけを変えてエラーを確認する。 */
static void assess_f64_error(size_t at, double v, uint32_t code, uint32_t field, int line) {
    unsigned char in[IN];
    base_input(in);
    abi_set_f64(in, at, v);
    expect_assess_error(in, code, field, v, line);
}
static void uart_f64_error(size_t at, double v, uint32_t code, uint32_t field, int line) {
    unsigned char in[UIN];
    base_uart(in);
    abi_set_f64(in, at, v);
    expect_uart_error(in, code, field, v, line);
}

/* ABI01 */
static void test_version_and_sizes(void) {
    CHECK(lbc_abi_version() == 1);
    CHECK(lbc_sizeof_assess_input() == 144);
    CHECK(lbc_sizeof_assess_output() == 456);
    CHECK(lbc_sizeof_uart_input() == 56);
    CHECK(lbc_sizeof_uart_output() == 104);
}

/* ABI04/11/17：既知値（AC01/AC03相当）と未選択項目 */
static void test_known_values(void) {
    unsigned char in[IN];
    Buffer b;
    base_input(in);
    fill(&b, 0xEE);
    CHECK(lbc_assess(in, IN, b.data, OUT) == 0);
    CHECK(guards_ok(&b, OUT, 0xEE));
    CHECK(abi_u32(b.data, 0) == 1);
    CHECK(abi_u32(b.data, 4) == 456);
    CHECK(abi_all(b.data, 8, 16, 0));
    CHECK(abi_u32(b.data, 16) == 1);
    CHECK(abi_u32(b.data, 20) == 0xFFFFFFFFu); /* ordering = -1 */
    CHECK(abi_u64(b.data, 24) == 0);
    CHECK(abi_u64(b.data, 32) == 1920);
    CHECK(abi_u64(b.data, 40) == 1080);
    CHECK(abi_u64(b.data, 48) == 8);
    CHECK(abi_u64(b.data, 56) == 1);
    CHECK(abi_u32(b.data, 64) == 1);
    CHECK(abi_u32(b.data, 68) == 0);
    CHECK_RATIO(b.data, 72, 30u, 1u);
    CHECK(abi_u64(b.data, 88) == 6220800);
    CHECK(abi_u64(b.data, 96) == 49766400);
    CHECK_RATIO(b.data, 104, 6220800u, 1u);
    CHECK(abi_u64(b.data, 120) == 6220800);
    CHECK(abi_u64(b.data, 128) == 0);
    CHECK(abi_u64(b.data, 136) == 6220800);
    CHECK_RATIO(b.data, 144, 0u, 1u);
    CHECK_RATIO(b.data, 160, 186624000u, 1u);
    CHECK_RATIO(b.data, 176, 186624000u, 1u);
    CHECK(abi_u32(b.data, 192) == 1);
    CHECK(abi_u32(b.data, 196) == 0);
    CHECK(abi_u64(b.data, 200) == 2);
    CHECK(abi_u64(b.data, 208) == 1);
    CHECK(abi_u64(b.data, 216) == UINT64_C(5000000000)); /* T/s、GT/sではない */
    CHECK_RATIO(b.data, 224, 4u, 5u);
    CHECK(abi_all(b.data, 240, 272, 0)); /* Ethernet・UART は未選択 */
    CHECK_RATIO(b.data, 272, 500000000u, 1u);
    CHECK(abi_u64(b.data, 288) == 8000);
    CHECK_RATIO(b.data, 296, 400000000u, 1u);
    CHECK(fabs(abi_f64(b.data, 312) - 46.656) <= 1e-12 * 46.656);
    CHECK(fabs(abi_f64(b.data, 320) - 53.344) <= 1e-12 * 53.344);
    CHECK(fabs(abi_f64(b.data, 328) - 1492992000.0) <= 1e-12 * 1492992000.0);
    CHECK(fabs(abi_f64(b.data, 336) - 186.624) <= 1e-12 * 186.624);
    CHECK(fabs(abi_f64(b.data, 344) - 0.186624) <= 1e-12);
    CHECK(fabs(abi_f64(b.data, 352) - 177.978515625) <= 1e-12 * 177.978515625);
    CHECK(fabs(abi_f64(b.data, 400) - 500.0) <= 1e-12 * 500.0);
    CHECK(fabs(abi_f64(b.data, 432) - 400.0) <= 1e-12 * 400.0);

    /* has_actual=0 なら actual 欄は NaN でも無視。has_actual=1 の 0 は Invalid。 */
    abi_set_f64(in, 80, (double)NAN);
    CHECK(lbc_assess(in, IN, b.data, OUT) == 0);
    CHECK(abi_u32(b.data, 68) == 0 && abi_u64(b.data, 128) == 0);
    abi_set_u32(in, 16, 1);
    abi_set_f64(in, 80, 0.0);
    expect_assess_error(in, 1, 8, 0.0, __LINE__);
    abi_set_f64(in, 80, 6220800);
    CHECK(lbc_assess(in, IN, b.data, OUT) == 0);
    CHECK(abi_u32(b.data, 68) == 1 && abi_u64(b.data, 128) == 6220800);
}

/* ABI05：1080p60 10bit 4:2:2、325 MB/s。理想 311.04 は収まり、実格納 331.776 は超過 */
static void test_storage_padding_flips_verdict(void) {
    unsigned char in[IN];
    unsigned char out[OUT];
    base_input(in);
    abi_set_u32(in, 8, 2);
    abi_set_u32(in, 12, 2);
    abi_set_f64(in, 48, 60);
    abi_set_f64(in, 64, 10);
    abi_set_f64(in, 104, 2600000000.0);
    abi_set_f64(in, 136, 10000);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK_RATIO(out, 176, 311040000u, 1u);
    CHECK_RATIO(out, 296, 325000000u, 1u);
    CHECK(abi_u32(out, 16) == 1 && abi_u32(out, 20) == 0xFFFFFFFFu);

    abi_set_u32(in, 16, 1);
    abi_set_f64(in, 80, 5529600);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK_RATIO(out, 160, 311040000u, 1u);
    CHECK_RATIO(out, 176, 331776000u, 1u);
    CHECK_RATIO(out, 144, 345600u, 1u);
    CHECK(abi_u32(out, 16) == 2 && abi_u32(out, 20) == 1);
}

/* ABI06：29.97 と 30000/1001 は表示が同じ 100.000% でも判定が異なる */
static void test_fractional_fps(void) {
    unsigned char in[IN];
    unsigned char out[OUT];
    char a[32];
    char b[32];
    base_input(in);
    abi_set_u32(in, 12, 2);
    abi_set_f64(in, 104, 1491499008.0); /* 6220800 × 29.97 × 8 */
    abi_set_f64(in, 136, 10000);
    abi_set_f64(in, 48, 2997);
    abi_set_f64(in, 56, 100);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK_RATIO(out, 72, 2997u, 100u);
    CHECK(abi_u32(out, 16) == 1 && abi_u32(out, 20) == 0);
    snprintf(a, sizeof a, "%.3f", abi_f64(out, 312));

    abi_set_f64(in, 48, 30000);
    abi_set_f64(in, 56, 1001);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK_RATIO(out, 72, 30000u, 1001u);
    CHECK(abi_u32(out, 16) == 2 && abi_u32(out, 20) == 1);
    snprintf(b, sizeof b, "%.3f", abi_f64(out, 312));
    CHECK(strcmp(a, "100.000") == 0 && strcmp(b, "100.000") == 0);
}

/* ABI07：等値と ±1 B/frame */
static void test_threshold(void) {
    static const double actual[3] = {3999999, 4000000, 4000001};
    static const uint32_t verdict[3] = {1, 1, 2};
    static const uint32_t ordering[3] = {0xFFFFFFFFu, 0, 1};
    static const uint32_t required[3] = {399999900u, 400000000u, 400000100u};
    unsigned char in[IN];
    unsigned char out[OUT];
    int i;
    base_input(in);
    abi_set_f64(in, 32, 1000);
    abi_set_f64(in, 40, 1000);
    abi_set_f64(in, 48, 100);
    abi_set_u32(in, 16, 1);
    for (i = 0; i < 3; ++i) {
        abi_set_f64(in, 80, actual[i]);
        CHECK(lbc_assess(in, IN, out, OUT) == 0);
        CHECK(abi_u32(out, 16) == verdict[i]);
        CHECK(abi_u32(out, 20) == ordering[i]);
        CHECK_RATIO(out, 176, required[i], 1u);
        if (i == 1) {
            CHECK(abi_f64(out, 312) == 100.0 && abi_u64(out, 320) == 0);
        }
    }
}

/* ABI08：2^53 を超える分子を丸めない */
static void test_beyond_2_53(void) {
    unsigned char in[IN];
    unsigned char out[OUT];
    base_input(in);
    abi_set_f64(in, 32, 32768);
    abi_set_f64(in, 40, 32768);
    abi_set_f64(in, 48, 1000999);
    abi_set_f64(in, 56, 1001);
    abi_set_f64(in, 64, 16);
    abi_set_f64(in, 72, 1024);
    abi_set_u32(in, 16, 1);
    abi_set_f64(in, 80, 8589934592.0);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK_RATIO(out, 160, UINT64_C(6603660239352889344), 1001u);
    CHECK_RATIO(out, 176, UINT64_C(8804880319137185792), 1001u);
    CHECK(abi_u32(out, 16) == 2);

    /* 奇数の分子（double では表せない値）：(2^33-3) × 1000999/1001 × 1021 */
    abi_set_f64(in, 72, 1021);
    abi_set_f64(in, 80, 8589934589.0);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    {
        const uint64_t required = UINT64_C(8589934589) * 1000999u * 1021u;
        CHECK(required > (UINT64_C(1) << 53));
        CHECK((uint64_t)(double)required != required);
        CHECK_RATIO(out, 176, required, 1001u);
    }
}
/* ABI09/10/25：数値クラスと列挙。value は入力のビットを保持（NaN はクラスのみ） */
static void test_core_errors(void) {
    static const uint32_t bad_enum[4] = {4u, 255u, 256u, 0xFFFFFFFFu};
    unsigned char in[IN];
    size_t i;

    assess_f64_error(32, (double)NAN, 1, 1, __LINE__);
    assess_f64_error(32, (double)INFINITY, 1, 1, __LINE__);
    assess_f64_error(32, -(double)INFINITY, 1, 1, __LINE__);
    assess_f64_error(32, -0.0, 1, 1, __LINE__);
    assess_f64_error(32, 0.0, 1, 1, __LINE__);
    assess_f64_error(32, 32769, 1, 1, __LINE__);
    assess_f64_error(40, -1, 1, 2, __LINE__);
    assess_f64_error(40, 1080.5, 1, 2, __LINE__);
    assess_f64_error(48, 1001, 1, 3, __LINE__);
    assess_f64_error(56, 1002, 1, 4, __LINE__);
    assess_f64_error(64, 9, 2, 5, __LINE__);
    assess_f64_error(64, 4294967296.0, 2, 5, __LINE__);
    assess_f64_error(64, 8.5, 1, 5, __LINE__);
    assess_f64_error(72, 1025, 1, 7, __LINE__);
    assess_f64_error(88, 4, 2, 10, __LINE__);
    assess_f64_error(88, (double)NAN, 1, 10, __LINE__);
    assess_f64_error(96, 3, 2, 11, __LINE__);
    assess_f64_error(136, 0, 1, 17, __LINE__);
    assess_f64_error(136, 10001, 1, 17, __LINE__);
    assess_f64_error(136, 80.5, 1, 17, __LINE__);
    assess_f64_error(136, DBL_MAX, 1, 17, __LINE__);

    base_input(in);
    abi_set_u32(in, 8, 0);
    expect_assess_error(in, 2, 6, 0.0, __LINE__);
    base_input(in);
    abi_set_u32(in, 12, 0);
    expect_assess_error(in, 2, 9, 0.0, __LINE__);
    for (i = 0; i < 4; ++i) {
        base_input(in);
        abi_set_u32(in, 8, bad_enum[i]);
        expect_assess_error(in, 2, 6, (double)bad_enum[i], __LINE__);
        base_input(in);
        abi_set_u32(in, 12, bad_enum[i]);
        expect_assess_error(in, 2, 9, (double)bad_enum[i], __LINE__);
        base_input(in);
        abi_set_u32(in, 12, 3);
        abi_set_f64(in, 112, 9600);
        abi_set_f64(in, 120, 8);
        abi_set_f64(in, 128, 1);
        abi_set_u32(in, 20, bad_enum[i]);
        expect_assess_error(in, 2, 15, (double)bad_enum[i], __LINE__);
    }

    /* Ethernet・UART 経路のフィールド */
    base_input(in);
    abi_set_u32(in, 12, 2);
    abi_set_f64(in, 104, 1.6e12 + 1);
    expect_assess_error(in, 1, 12, 1.6e12 + 1, __LINE__);
    base_input(in);
    abi_set_u32(in, 12, 3);
    abi_set_f64(in, 112, 100000001.0);
    expect_assess_error(in, 1, 13, 100000001.0, __LINE__);
}

/* ABI13/19/20：構造体サイズ・版・予約・フラグと検査順 */
static void test_abi_errors(void) {
    unsigned char in[IN];
    unsigned char uin[UIN];
    static const uint32_t sizes[5] = {0, 143, 145, 456, 0xFFFFFFFFu};
    static const uint32_t usizes[5] = {0, 55, 57, 144, 0xFFFFFFFFu};
    int i;
    for (i = 0; i < 5; ++i) {
        base_input(in);
        abi_set_u32(in, 4, sizes[i]);
        expect_assess_error(in, 101, 0, 0.0, __LINE__);
        base_uart(uin);
        abi_set_u32(uin, 4, usizes[i]);
        expect_uart_error(uin, 101, 0, 0.0, __LINE__);
    }
    base_input(in);
    abi_set_u32(in, 0, 0);
    expect_assess_error(in, 102, 0, 0.0, __LINE__);
    abi_set_u32(in, 0, 2);
    expect_assess_error(in, 102, 0, 0.0, __LINE__);
    base_uart(uin);
    abi_set_u32(uin, 0, 2);
    expect_uart_error(uin, 102, 0, 0.0, __LINE__);

    base_input(in);
    abi_set_u32(in, 24, 1);
    expect_assess_error(in, 103, 0, 0.0, __LINE__);
    base_input(in);
    abi_set_u32(in, 28, 0x80000000u);
    expect_assess_error(in, 103, 0, 0.0, __LINE__);
    base_uart(uin);
    abi_set_u32(uin, 12, 1);
    expect_uart_error(uin, 103, 0, 0.0, __LINE__);

    base_input(in);
    abi_set_u32(in, 16, 2);
    expect_assess_error(in, 105, 0, 0.0, __LINE__);
    abi_set_u32(in, 16, 0xFFFFFFFFu);
    expect_assess_error(in, 105, 0, 0.0, __LINE__);

    /* 複数の不正が重なったとき：struct_size → 版 → 予約 → フラグ → 計算核 */
    base_input(in);
    abi_set_f64(in, 32, 0);
    abi_set_u32(in, 16, 2);
    expect_assess_error(in, 105, 0, 0.0, __LINE__);
    abi_set_u32(in, 24, 1);
    expect_assess_error(in, 103, 0, 0.0, __LINE__);
    abi_set_u32(in, 0, 9);
    expect_assess_error(in, 102, 0, 0.0, __LINE__);
    abi_set_u32(in, 4, 9);
    expect_assess_error(in, 101, 0, 0.0, __LINE__);
}

/* ABI12/19：NULL・外側長・長いバッファ */
static void test_buffer_lengths(void) {
    unsigned char in[IN + 16];
    unsigned char uin[UIN + 16];
    Buffer b;
    size_t n;
    base_input(in);
    memset(in + IN, 0xFF, 16);
    base_uart(uin);
    memset(uin + UIN, 0xFF, 16);

    CHECK(lbc_assess(in, IN, NULL, OUT) == 100);
    CHECK(lbc_assess(NULL, 0, NULL, 0) == 100);
    CHECK(lbc_uart_time(uin, UIN, NULL, UOUT) == 100);

    /* 出力が短い：未書込 */
    fill(&b, 0xC3);
    CHECK(lbc_assess(in, IN, b.data, 0) == 101);
    CHECK(lbc_assess(in, IN, b.data, OUT - 1) == 101);
    CHECK(lbc_assess(NULL, IN, b.data, OUT - 1) == 101);
    CHECK(lbc_uart_time(uin, UIN, b.data, UOUT - 1) == 101);
    CHECK(guards_ok(&b, 0, 0xC3));

    /* 入力 NULL：出力は安全なのでヘッダを返す（宣言長は無関係） */
    fill(&b, 0xC3);
    CHECK(lbc_assess(NULL, SIZE_MAX, b.data, OUT) == 100);
    CHECK(failed_with(b.data, OUT, 100, 0, 0.0) && guards_ok(&b, OUT, 0xC3));
    fill(&b, 0xC3);
    CHECK(lbc_uart_time(NULL, 0, b.data, UOUT) == 100);
    CHECK(failed_with(b.data, UOUT, 100, 0, 0.0) && guards_ok(&b, UOUT, 0xC3));

    /* 入力が短い：ヘッダを返す */
    for (n = 0; n < IN; ++n) {
        fill(&b, 0xC3);
        CHECK(lbc_assess(in, n, b.data, OUT) == 101);
        CHECK(failed_with(b.data, OUT, 101, 0, 0.0) && guards_ok(&b, OUT, 0xC3));
    }
    for (n = 0; n < UIN; ++n) {
        fill(&b, 0xC3);
        CHECK(lbc_uart_time(uin, n, b.data, UOUT) == 101);
        CHECK(failed_with(b.data, UOUT, 101, 0, 0.0) && guards_ok(&b, UOUT, 0xC3));
    }

    /* 規定より長い：成功し、末尾は読み書きしない */
    fill(&b, 0xC3);
    CHECK(lbc_assess(in, IN + 16, b.data, OUT + GUARD) == 0);
    CHECK(abi_u32(b.data, 4) == 456 && guards_ok(&b, OUT, 0xC3));
    fill(&b, 0xC3);
    CHECK(lbc_uart_time(uin, UIN + 16, b.data, OUT) == 0);
    CHECK(abi_u32(b.data, 4) == 104 && guards_ok(&b, UOUT, 0xC3));

    /* 範囲がアドレス空間を超える：確定不能なので未書込 */
    fill(&b, 0xC3);
    CHECK(lbc_assess(in, SIZE_MAX, b.data, OUT) == 104);
    CHECK(lbc_assess(in, IN, b.data, SIZE_MAX) == 104);
    CHECK(lbc_uart_time(uin, SIZE_MAX, b.data, UOUT) == 104);
    CHECK(lbc_uart_time(uin, UIN, b.data, SIZE_MAX) == 104);
    CHECK(guards_ok(&b, 0, 0xC3));
}

/* ABI12/23：全ての相対位置での重複・隣接と、非整列 */
static void test_overlap_and_alignment(void) {
    enum { SPACE = IN + OUT + IN };
    static unsigned char arena[SPACE + 8];
    static unsigned char copy[SPACE + 8];
    unsigned char in[IN];
    unsigned char ref[OUT];
    unsigned char raw_in[IN + 8];
    unsigned char raw_out[OUT + 16];
    size_t at;
    size_t shift;

    base_input(in);
    CHECK(lbc_assess(in, IN, ref, OUT) == 0);

    /* 出力を [IN, IN+OUT) に固定し、入力の開始位置を1バイトずつ動かす。 */
    for (at = 0; at + IN <= SPACE; ++at) {
        const int disjoint = at + IN <= IN || at >= IN + OUT;
        uint32_t rc;
        memset(arena, 0x77, sizeof arena);
        memcpy(arena + at, in, IN);
        memcpy(copy, arena, sizeof arena);
        rc = lbc_assess(arena + at, IN, arena + IN, OUT);
        if (disjoint) {
            CHECK(rc == 0 && memcmp(arena + IN, ref, OUT) == 0);
            memcpy(copy + IN, ref, OUT);
        } else {
            CHECK(rc == 104);
        }
        CHECK(memcmp(arena, copy, sizeof arena) == 0);
    }

    /* 入力が短くても重複していれば未書込。外側の宣言長だけが重なる場合も同じ。 */
    memset(arena, 0x77, sizeof arena);
    memcpy(arena, in, IN);
    memcpy(copy, arena, sizeof arena);
    CHECK(lbc_assess(arena + IN + 4, 8, arena + IN, OUT) == 104);
    CHECK(lbc_assess(arena, IN + 1, arena + IN, OUT) == 104);
    CHECK(lbc_assess(arena + OUT, IN, arena, OUT + 1) == 104);
    CHECK(memcmp(arena, copy, sizeof arena) == 0);

    for (shift = 0; shift < 8; ++shift) {
        memcpy(raw_in + shift, in, IN);
        memset(raw_out, 0x3C, sizeof raw_out);
        CHECK(lbc_assess(raw_in + shift, IN, raw_out + 7 - shift, OUT) == 0);
        CHECK(memcmp(raw_out + 7 - shift, ref, OUT) == 0);
        CHECK(abi_all(raw_out, 0, 7 - shift, 0x3C));
        CHECK(abi_all(raw_out, 7 - shift + OUT, sizeof raw_out, 0x3C));
    }
}

/* ABI14：成功→失敗→成功。同じ出力領域を使い、古い値が残らない */
static void test_success_failure_success(void) {
    unsigned char good[IN];
    unsigned char bad[IN];
    unsigned char first[OUT];
    unsigned char out[OUT];
    base_input(good);
    memcpy(bad, good, IN);
    abi_set_f64(bad, 136, 0);
    CHECK(lbc_assess(good, IN, out, OUT) == 0);
    memcpy(first, out, OUT);
    CHECK(lbc_assess(bad, IN, out, OUT) == 1);
    CHECK(failed_with(out, OUT, 1, 17, 0.0));
    CHECK(lbc_assess(good, IN, out, OUT) == 0);
    CHECK(memcmp(first, out, OUT) == 0);
}

/* ABI21：未選択の経路が NaN・不正列挙でも成功し、出力は変わらない */
static void test_unselected_ignored(void) {
    unsigned char in[IN];
    unsigned char ref[OUT];
    unsigned char out[OUT];
    base_input(in);
    CHECK(lbc_assess(in, IN, ref, OUT) == 0);
    abi_set_u32(in, 20, 99);
    abi_set_f64(in, 104, (double)NAN);
    abi_set_f64(in, 112, -(double)INFINITY);
    abi_set_f64(in, 120, -1);
    abi_set_f64(in, 128, 1e300);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK(memcmp(ref, out, OUT) == 0);

    base_input(in);
    abi_set_u32(in, 12, 2);
    abi_set_f64(in, 104, 1e9);
    abi_set_f64(in, 88, (double)NAN);
    abi_set_f64(in, 96, (double)NAN);
    abi_set_f64(in, 112, (double)NAN);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK(abi_all(out, 196, 224, 0));
    CHECK_RATIO(out, 224, 0u, 1u);
    CHECK(abi_u64(out, 240) == 1000000000u);
    CHECK(abi_all(out, 248, 272, 0));

    abi_set_u32(in, 12, 3);
    abi_set_f64(in, 104, (double)NAN);
    abi_set_f64(in, 112, 9600);
    abi_set_f64(in, 120, 8);
    abi_set_f64(in, 128, 2);
    abi_set_u32(in, 20, 1);
    CHECK(lbc_assess(in, IN, out, OUT) == 0);
    CHECK(abi_u32(out, 192) == 3 && abi_u32(out, 196) == 1);
    CHECK(abi_all(out, 200, 224, 0));
    CHECK_RATIO(out, 224, 0u, 1u);
    CHECK(abi_u64(out, 240) == 0);
    CHECK(abi_u64(out, 248) == 9600 && abi_u64(out, 256) == 12 && abi_u64(out, 264) == 2);
}

/* ABI09/16/26 */
static void test_uart(void) {
    unsigned char in[UIN];
    Buffer b;
    base_uart(in);
    fill(&b, 0x99);
    CHECK(lbc_uart_time(in, UIN, b.data, UOUT) == 0);
    CHECK(guards_ok(&b, UOUT, 0x99));
    CHECK(abi_u32(b.data, 0) == 1 && abi_u32(b.data, 4) == 104);
    CHECK(abi_all(b.data, 8, 32, 0));
    CHECK(abi_u64(b.data, 32) == 100);
    CHECK(abi_u64(b.data, 40) == 10);
    CHECK(abi_u64(b.data, 48) == 10000);
    CHECK_RATIO(b.data, 56, 5u, 48u);
    CHECK_RATIO(b.data, 72, 5u, 48u);
    CHECK(fabs(abi_f64(b.data, 88) - 104.16666666666667) <= 1e-12 * 104.2);
    CHECK(fabs(abi_f64(b.data, 96) - 104.16666666666667) <= 1e-12 * 104.2);

    abi_set_u32(in, 8, 2);
    abi_set_f64(in, 32, 2);
    abi_set_f64(in, 48, 5000);
    CHECK(lbc_uart_time(in, UIN, b.data, UOUT) == 0);
    CHECK(abi_u64(b.data, 40) == 12);
    CHECK_RATIO(b.data, 56, 1u, 8u);
    CHECK_RATIO(b.data, 72, 1u, 4u);

    abi_set_u32(in, 8, 3);
    expect_uart_error(in, 2, 15, 3.0, __LINE__);
    abi_set_u32(in, 8, 0xFFFFFFFFu);
    expect_uart_error(in, 2, 15, 4294967295.0, __LINE__);

    uart_f64_error(16, (double)NAN, 1, 13, __LINE__);
    uart_f64_error(16, 0, 1, 13, __LINE__);
    uart_f64_error(24, 7, 2, 14, __LINE__);
    uart_f64_error(24, 9, 2, 14, __LINE__);
    uart_f64_error(24, 8.5, 1, 14, __LINE__);
    uart_f64_error(32, 1.5, 2, 16, __LINE__);
    uart_f64_error(32, 3, 2, 16, __LINE__);
    uart_f64_error(32, 0, 1, 16, __LINE__);
    uart_f64_error(32, -0.0, 1, 16, __LINE__);
    uart_f64_error(32, (double)INFINITY, 1, 16, __LINE__);
    uart_f64_error(40, 0, 1, 18, __LINE__);
    uart_f64_error(40, 8589934593.0, 1, 18, __LINE__);
    uart_f64_error(48, 0, 1, 17, __LINE__);
    uart_f64_error(48, 10001, 1, 17, __LINE__);
    uart_f64_error(48, 0.5, 1, 17, __LINE__);
}

typedef struct {
    const char* name;
    void (*fn)(void);
} Test;

int main(void) {
    static const Test tests[] = {
        {"abi01_version_and_sizes", test_version_and_sizes},
        {"abi04_11_known_values", test_known_values},
        {"abi05_storage_padding_flips_verdict", test_storage_padding_flips_verdict},
        {"abi06_fractional_fps", test_fractional_fps},
        {"abi07_threshold", test_threshold},
        {"abi08_beyond_2_53", test_beyond_2_53},
        {"abi09_10_25_core_errors", test_core_errors},
        {"abi13_19_20_abi_errors", test_abi_errors},
        {"abi12_19_buffer_lengths", test_buffer_lengths},
        {"abi12_23_overlap_and_alignment", test_overlap_and_alignment},
        {"abi14_success_failure_success", test_success_failure_success},
        {"abi21_unselected_ignored", test_unselected_ignored},
        {"abi09_16_26_uart", test_uart},
    };
    const size_t count = sizeof tests / sizeof tests[0];
    size_t i;
    for (i = 0; i < count; ++i) {
        const int before = failures;
        tests[i].fn();
        printf("%s %s\n", failures == before ? "[PASS]" : "[FAIL]", tests[i].name);
    }
    printf("%u test(s), %d failure(s)\n", (unsigned)count, failures);
    return failures == 0 ? 0 : 1;
}
