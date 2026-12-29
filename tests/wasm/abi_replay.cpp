// WASM照合の基準値を作る：ネイティブの C ABI を入力バイト列どおりに呼び、結果を加工せず書き出す。
// 入力レコード：種別1B（'A' = assess, 'U' = UART時間）＋入力バイト列。
// 出力レコード：戻り値 u32（little endian）＋出力バイト列（呼出し前は 0xDB で埋める）。
#include <fstream>
#include <iostream>
#include <vector>

#include "../abi_test_util.h"
#include "lbc/c_abi.h"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: lbc_abi_replay <input.bin> <output.bin>\n";
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    std::ofstream out(argv[2], std::ios::binary | std::ios::trunc);
    if (!in || !out) {
        std::cerr << "cannot open files\n";
        return 2;
    }
    unsigned long count = 0;
    for (char kind = 0; in.get(kind); ++count) {
        const bool assess = kind == 'A';
        if (!assess && kind != 'U') {
            std::cerr << "unknown record kind at " << count << "\n";
            return 2;
        }
        std::vector<unsigned char> input(assess ? LBC_ABI_ASSESS_INPUT_SIZE
                                                : LBC_ABI_UART_INPUT_SIZE);
        std::vector<unsigned char> output(
            4 + (assess ? LBC_ABI_ASSESS_OUTPUT_SIZE : LBC_ABI_UART_OUTPUT_SIZE), 0xDB);
        if (!in.read(reinterpret_cast<char*>(input.data()),
                     static_cast<std::streamsize>(input.size()))) {
            std::cerr << "truncated record at " << count << "\n";
            return 2;
        }
        const auto call = assess ? lbc_assess : lbc_uart_time;
        abi_set_u32(output.data(), 0,
                    call(input.data(), input.size(), output.data() + 4, output.size() - 4));
        out.write(reinterpret_cast<const char*>(output.data()),
                  static_cast<std::streamsize>(output.size()));
    }
    out.close();
    if (!out) {
        std::cerr << "write failed\n";
        return 2;
    }
    std::cout << count << " record(s)\n";
    return 0;
}
