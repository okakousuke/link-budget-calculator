/*
 * link-budget-calculator C ABI v1（C99以降 / C++ 共用）。
 *
 * 契約は「バイト配列」：全項目 little endian、f64 は IEEE 754 binary64。
 * 構造体の型・パディング・アラインメントは契約に含めない。下のオフセット定数で読み書きする。
 * 入出力バッファは呼び出し側が所有し、整列は不要、互いに重なってはならない。
 *
 * 使い方：戻り値が LBC_ABI_OK のときだけ成功部を読む。
 *   - 出力に安全に書ける失敗では、ヘッダ（error code = 戻り値）を書き、成功部を全バイト0にする
 *     （分母も0。失敗時の分数は無効）。
 *   - 出力が NULL・容量不足、または入出力の範囲が重複・確定不能なら、出力に一切触れず戻り値だけで知らせる。
 *     このとき出力には以前の内容が残るので読んではならない。
 *   - 任意の不正ポインタ（解放済み・範囲外など）は検出できない。
 * どの関数も状態を持たない。
 */
#ifndef LBC_C_ABI_H
#define LBC_C_ABI_H

#include <stddef.h>
#include <stdint.h>

#define LBC_ABI_VERSION 1u

/* 規定サイズ。struct_size は厳密一致、外側の長さは規定以上を許す（末尾は読み書きしない）。 */
#define LBC_ABI_HEADER_SIZE 32u
#define LBC_ABI_ASSESS_INPUT_SIZE 144u
#define LBC_ABI_ASSESS_OUTPUT_SIZE 456u
#define LBC_ABI_UART_INPUT_SIZE 56u
#define LBC_ABI_UART_OUTPUT_SIZE 104u

/* 戻り値 = ヘッダの error code。1〜3 は計算核、100〜105 は境界層のエラー（field=0, value=0）。 */
#define LBC_ABI_OK 0u
#define LBC_ABI_ERR_INVALID 1u
#define LBC_ABI_ERR_UNSUPPORTED 2u
#define LBC_ABI_ERR_OVERFLOW 3u
#define LBC_ABI_ERR_NULL 100u
#define LBC_ABI_ERR_SIZE 101u       /* 外側長・容量の不足、struct_size 不一致 */
#define LBC_ABI_ERR_VERSION 102u
#define LBC_ABI_ERR_RESERVED 103u
#define LBC_ABI_ERR_OVERLAP 104u    /* 入出力範囲の重複、または範囲がアドレス空間を超えて確定不能 */
#define LBC_ABI_ERR_HAS_ACTUAL 105u /* has_actual が 0/1 以外 */

/* error field */
#define LBC_ABI_FIELD_NONE 0u
#define LBC_ABI_FIELD_WIDTH 1u
#define LBC_ABI_FIELD_HEIGHT 2u
#define LBC_ABI_FIELD_FPS_NUMERATOR 3u
#define LBC_ABI_FIELD_FPS_DENOMINATOR 4u
#define LBC_ABI_FIELD_BIT_DEPTH 5u
#define LBC_ABI_FIELD_COLOR_FORMAT 6u
#define LBC_ABI_FIELD_STREAMS 7u
#define LBC_ABI_FIELD_ACTUAL_BYTES_PER_FRAME 8u
#define LBC_ABI_FIELD_LINK_KIND 9u
#define LBC_ABI_FIELD_PCIE_GENERATION 10u
#define LBC_ABI_FIELD_PCIE_LANES 11u
#define LBC_ABI_FIELD_ETHERNET_MAC_RATE 12u
#define LBC_ABI_FIELD_UART_BAUD 13u
#define LBC_ABI_FIELD_UART_DATA_BITS 14u
#define LBC_ABI_FIELD_UART_PARITY 15u
#define LBC_ABI_FIELD_UART_STOP_BITS 16u
#define LBC_ABI_FIELD_EFFICIENCY 17u
#define LBC_ABI_FIELD_BYTE_COUNT 18u
#define LBC_ABI_FIELD_ARITHMETIC 19u

/* 列挙値 */
#define LBC_ABI_COLOR_RGB444 1u
#define LBC_ABI_COLOR_YUV422 2u
#define LBC_ABI_COLOR_YUV420 3u
#define LBC_ABI_LINK_PCIE 1u
#define LBC_ABI_LINK_ETHERNET 2u
#define LBC_ABI_LINK_UART 3u
#define LBC_ABI_PARITY_NONE 0u
#define LBC_ABI_PARITY_EVEN 1u
#define LBC_ABI_PARITY_ODD 2u
#define LBC_ABI_VERDICT_NONE 0u /* 評価結果なし（失敗時・UART時間） */
#define LBC_ABI_VERDICT_FITS 1u /* 等値を含む */
#define LBC_ABI_VERDICT_EXCEEDS 2u

/* 単位値 */
#define LBC_ABI_EFFICIENCY_SCALE_BP 10000u /* 100% = 10000 bp */
#define LBC_ABI_BYTES_PER_MB 1000000u
#define LBC_ABI_BYTES_PER_GB 1000000000u
#define LBC_ABI_BYTES_PER_MIB 1048576u

/* 共通出力ヘッダ（32B） */
#define LBC_ABI_HEADER_ABI_VERSION 0u  /* u32 */
#define LBC_ABI_HEADER_STRUCT_SIZE 4u  /* u32 */
#define LBC_ABI_HEADER_ERROR_CODE 8u   /* u32 */
#define LBC_ABI_HEADER_ERROR_FIELD 12u /* u32 */
#define LBC_ABI_HEADER_VERDICT 16u     /* u32 */
#define LBC_ABI_HEADER_ORDERING 20u    /* i32：必要<利用可能 -1、等値 0、超過 1 */
#define LBC_ABI_HEADER_ERROR_VALUE 24u /* f64 */

/* assess 入力（144B）。未選択の経路の値と、has_actual=0 のときの ACTUAL は検証しない。 */
#define LBC_ABI_ASSESS_IN_ABI_VERSION 0u             /* u32 */
#define LBC_ABI_ASSESS_IN_STRUCT_SIZE 4u             /* u32 */
#define LBC_ABI_ASSESS_IN_COLOR_FORMAT 8u            /* u32 */
#define LBC_ABI_ASSESS_IN_LINK_KIND 12u              /* u32 */
#define LBC_ABI_ASSESS_IN_HAS_ACTUAL 16u             /* u32：0/1 */
#define LBC_ABI_ASSESS_IN_UART_PARITY 20u            /* u32 */
#define LBC_ABI_ASSESS_IN_RESERVED0 24u              /* u32：0 */
#define LBC_ABI_ASSESS_IN_RESERVED1 28u              /* u32：0 */
#define LBC_ABI_ASSESS_IN_WIDTH 32u                  /* f64（以下同じ） */
#define LBC_ABI_ASSESS_IN_HEIGHT 40u
#define LBC_ABI_ASSESS_IN_FPS_NUMERATOR 48u
#define LBC_ABI_ASSESS_IN_FPS_DENOMINATOR 56u
#define LBC_ABI_ASSESS_IN_BIT_DEPTH 64u
#define LBC_ABI_ASSESS_IN_STREAMS 72u
#define LBC_ABI_ASSESS_IN_ACTUAL_BYTES_PER_FRAME 80u
#define LBC_ABI_ASSESS_IN_PCIE_GENERATION 88u
#define LBC_ABI_ASSESS_IN_PCIE_LANES 96u
#define LBC_ABI_ASSESS_IN_ETHERNET_MAC_RATE 104u     /* bit/s */
#define LBC_ABI_ASSESS_IN_UART_BAUD 112u
#define LBC_ABI_ASSESS_IN_UART_DATA_BITS 120u
#define LBC_ABI_ASSESS_IN_UART_STOP_BITS 128u
#define LBC_ABI_ASSESS_IN_EFFICIENCY_BP 136u

/*
 * assess 出力（456B）。先頭32Bは共通ヘッダ。
 * 「ratio」は u64 分子、続く8バイトが u64 分母（約分済み）。
 * 未選択の伝送方式の項目は u64=0・有理数=0/1・parity=0。
 */
#define LBC_ABI_ASSESS_OUT_WIDTH 32u                      /* u64 */
#define LBC_ABI_ASSESS_OUT_HEIGHT 40u                     /* u64 */
#define LBC_ABI_ASSESS_OUT_BIT_DEPTH 48u                  /* u64 */
#define LBC_ABI_ASSESS_OUT_STREAMS 56u                    /* u64 */
#define LBC_ABI_ASSESS_OUT_COLOR_FORMAT 64u               /* u32 */
#define LBC_ABI_ASSESS_OUT_HAS_ACTUAL 68u                 /* u32 */
#define LBC_ABI_ASSESS_OUT_FPS 72u                        /* ratio */
#define LBC_ABI_ASSESS_OUT_SAMPLES_PER_FRAME 88u          /* u64 */
#define LBC_ABI_ASSESS_OUT_IDEAL_BITS_PER_FRAME 96u       /* u64 */
#define LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_FRAME 104u     /* ratio */
#define LBC_ABI_ASSESS_OUT_MINIMUM_BYTES_PER_FRAME 120u   /* u64 */
#define LBC_ABI_ASSESS_OUT_ACTUAL_BYTES_PER_FRAME 128u    /* u64：has_actual=0 なら 0 */
#define LBC_ABI_ASSESS_OUT_COMPARISON_BYTES_PER_FRAME 136u /* u64 */
#define LBC_ABI_ASSESS_OUT_COMPARISON_MINUS_IDEAL 144u    /* ratio：B/frame */
#define LBC_ABI_ASSESS_OUT_IDEAL_BYTES_PER_SECOND 160u    /* ratio */
#define LBC_ABI_ASSESS_OUT_REQUIRED_BYTES_PER_SECOND 176u /* ratio */
#define LBC_ABI_ASSESS_OUT_LINK_KIND 192u                 /* u32 */
#define LBC_ABI_ASSESS_OUT_UART_PARITY 196u               /* u32 */
#define LBC_ABI_ASSESS_OUT_PCIE_GENERATION 200u           /* u64 */
#define LBC_ABI_ASSESS_OUT_PCIE_LANES 208u                /* u64 */
#define LBC_ABI_ASSESS_OUT_PCIE_TRANSFERS_PER_SECOND 216u /* u64：T/s/lane（GT/s ではない） */
#define LBC_ABI_ASSESS_OUT_PCIE_ENCODING_EFFICIENCY 224u  /* ratio */
#define LBC_ABI_ASSESS_OUT_ETHERNET_MAC_RATE 240u         /* u64：bit/s */
#define LBC_ABI_ASSESS_OUT_UART_BAUD 248u                 /* u64 */
#define LBC_ABI_ASSESS_OUT_UART_FRAME_BITS 256u           /* u64 */
#define LBC_ABI_ASSESS_OUT_UART_STOP_BITS 264u            /* u64 */
#define LBC_ABI_ASSESS_OUT_THEORETICAL_BYTES_PER_SECOND 272u /* ratio */
#define LBC_ABI_ASSESS_OUT_EFFICIENCY_BP 288u             /* u64 */
#define LBC_ABI_ASSESS_OUT_USABLE_BYTES_PER_SECOND 296u   /* ratio */
#define LBC_ABI_ASSESS_OUT_UTILIZATION_PERCENT 312u       /* f64：表示専用 */
#define LBC_ABI_ASSESS_OUT_HEADROOM_PERCENT 320u          /* f64：表示専用、超過時は負 */
/* 表示換算：各32B、f64×4 = bit/s, MB/s, GB/s, MiB/s の順。判定には使わない。 */
#define LBC_ABI_ASSESS_OUT_DISPLAY_IDEAL 328u
#define LBC_ABI_ASSESS_OUT_DISPLAY_REQUIRED 360u
#define LBC_ABI_ASSESS_OUT_DISPLAY_THEORETICAL 392u
#define LBC_ABI_ASSESS_OUT_DISPLAY_USABLE 424u
#define LBC_ABI_DISPLAY_BITS_PER_SECOND 0u
#define LBC_ABI_DISPLAY_MB_PER_SECOND 8u
#define LBC_ABI_DISPLAY_GB_PER_SECOND 16u
#define LBC_ABI_DISPLAY_MIB_PER_SECOND 24u

/* UART 時間 入力（56B） */
#define LBC_ABI_UART_IN_ABI_VERSION 0u  /* u32 */
#define LBC_ABI_UART_IN_STRUCT_SIZE 4u  /* u32 */
#define LBC_ABI_UART_IN_PARITY 8u       /* u32 */
#define LBC_ABI_UART_IN_RESERVED0 12u   /* u32：0 */
#define LBC_ABI_UART_IN_BAUD 16u        /* f64（以下同じ） */
#define LBC_ABI_UART_IN_DATA_BITS 24u
#define LBC_ABI_UART_IN_STOP_BITS 32u
#define LBC_ABI_UART_IN_BYTE_COUNT 40u
#define LBC_ABI_UART_IN_EFFICIENCY_BP 48u

/* UART 時間 出力（104B）。先頭32Bは共通ヘッダ（verdict/ordering は常に0）。 */
#define LBC_ABI_UART_OUT_BYTE_COUNT 32u          /* u64 */
#define LBC_ABI_UART_OUT_FRAME_BITS 40u          /* u64 */
#define LBC_ABI_UART_OUT_EFFICIENCY_BP 48u       /* u64 */
#define LBC_ABI_UART_OUT_THEORETICAL_SECONDS 56u /* ratio */
#define LBC_ABI_UART_OUT_ESTIMATED_SECONDS 72u   /* ratio */
#define LBC_ABI_UART_OUT_THEORETICAL_MS 88u      /* f64：表示専用 */
#define LBC_ABI_UART_OUT_ESTIMATED_MS 96u        /* f64：表示専用 */

#ifdef __cplusplus
#define LBC_ABI_NOEXCEPT noexcept
extern "C" {
#else
#define LBC_ABI_NOEXCEPT
#endif

uint32_t lbc_abi_version(void) LBC_ABI_NOEXCEPT;
uint32_t lbc_sizeof_assess_input(void) LBC_ABI_NOEXCEPT;
uint32_t lbc_sizeof_assess_output(void) LBC_ABI_NOEXCEPT;
uint32_t lbc_sizeof_uart_input(void) LBC_ABI_NOEXCEPT;
uint32_t lbc_sizeof_uart_output(void) LBC_ABI_NOEXCEPT;

/* 映像と伝送路の評価。戻り値は LBC_ABI_OK または LBC_ABI_ERR_*。 */
uint32_t lbc_assess(const void* input, size_t input_size, void* output,
                    size_t output_size) LBC_ABI_NOEXCEPT;

/* UART 転送時間の評価。戻り値は LBC_ABI_OK または LBC_ABI_ERR_*。 */
uint32_t lbc_uart_time(const void* input, size_t input_size, void* output,
                       size_t output_size) LBC_ABI_NOEXCEPT;

#ifdef __cplusplus
}
#endif

#endif /* LBC_C_ABI_H */
