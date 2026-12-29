// 同じ入力バイト列に対するネイティブの結果と WASM の結果を照合する（Node・ブラウザ共用）。
// 正確値・判定・エラーは完全一致。表示用 f64 だけ相対 1e-12（0付近は絶対 1e-12）を許す。
// 画面側の lbc-abi.mjs は使わず、オフセットは設計 v0.4〜v0.6 の数値を直接書く。

const KINDS = {
  0x41: { name: "_lbc_assess", input: 144, output: 456, displayFrom: 312 },
  0x55: { name: "_lbc_uart_time", input: 56, output: 104, displayFrom: 88 },
};
const TOLERANCE = 1e-12;

export function runParity(module, input, expected) {
  const summary = {
    records: 0, success: 0, failures: 0, byCode: {}, displayValues: 0, displayBitDifferences: 0,
    maxRelativeError: 0, mismatchCount: 0, mismatches: [],
  };
  const expectedView = new DataView(expected.buffer, expected.byteOffset, expected.byteLength);
  const inputAt = module._malloc(144);
  const outputAt = module._malloc(456);
  let i = 0;
  let e = 0;
  while (i < input.length) {
    const kind = KINDS[input[i]];
    if (!kind) throw new Error(`unknown record kind at ${i}`);
    const record = summary.records++;
    const mismatch = (what) => {
      summary.mismatchCount++;
      if (summary.mismatches.length < 20) summary.mismatches.push(`#${record} ${kind.name}: ${what}`);
    };
    module.HEAPU8.set(input.subarray(i + 1, i + 1 + kind.input), inputAt);
    module.HEAPU8.fill(0xdb, outputAt, outputAt + kind.output);
    const code = module[kind.name](inputAt, kind.input, outputAt, kind.output) >>> 0;
    const actual = module.HEAPU8.slice(outputAt, outputAt + kind.output);
    const actualView = new DataView(actual.buffer);
    const base = e + 4;

    const nativeCode = expectedView.getUint32(e, true);
    if (code !== nativeCode) mismatch(`return ${code}, native ${nativeCode}`);
    summary.byCode[nativeCode] = (summary.byCode[nativeCode] ?? 0) + 1;
    if (nativeCode === 0) summary.success++;
    else summary.failures++;

    const exactEnd = nativeCode === 0 ? kind.displayFrom : kind.output;
    for (let at = 0; at < exactEnd; at++) {
      if (actual[at] === expected[base + at]) continue;
      // error.value の NaN はビット列ではなく数値クラスで比べる。
      if (at >= 24 && at < 32 && Number.isNaN(actualView.getFloat64(24, true)) &&
          Number.isNaN(expectedView.getFloat64(base + 24, true))) {
        at = 31;
        continue;
      }
      mismatch(`byte ${at}: ${actual[at]}, native ${expected[base + at]}`);
      break;
    }
    for (let at = exactEnd; at < kind.output; at += 8) {
      const a = actualView.getFloat64(at, true);
      const b = expectedView.getFloat64(base + at, true);
      summary.displayValues++;
      if (Object.is(a, b)) continue;
      summary.displayBitDifferences++;
      const difference = Math.abs(a - b);
      const relative = difference / Math.max(Math.abs(a), Math.abs(b));
      summary.maxRelativeError = Math.max(summary.maxRelativeError, relative);
      if (!(difference <= TOLERANCE || relative <= TOLERANCE)) mismatch(`f64 at ${at}: ${a}, native ${b}`);
    }
    i += 1 + kind.input;
    e += 4 + kind.output;
  }
  if (e !== expected.length) {
    summary.mismatchCount++;
    summary.mismatches.push(`native output length ${expected.length}, consumed ${e}`);
  }
  module._free(outputAt);
  module._free(inputAt);
  return summary;
}
