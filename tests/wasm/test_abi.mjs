// WASM の C ABI と、画面が使う呼出し層（web/lbc-abi.mjs）の試験。
// 使い方：node test_abi.mjs <lbc-node.mjs>
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import path from "node:path";
import test from "node:test";
import { pathToFileURL } from "node:url";
import * as abi from "../../web/lbc-abi.mjs";
import { assessBytes, uartBytes } from "./vectors.mjs";

const { default: createModule } = await import(pathToFileURL(path.resolve(process.argv[2])));
const module = await createModule();
const engine = abi.createEngine(module);
const memorySize = module.HEAPU8.byteLength;

const pcie = (generation, lanes) => ({ kind: abi.LINK.PCIE, generation, lanes });
const ethernet = (macRate) => ({ kind: abi.LINK.ETHERNET, macRate });
const uart = (baud, parity = 0, stopBits = 1) =>
  ({ kind: abi.LINK.UART, baud, dataBits: 8, parity, stopBits });
function input(video = {}, link = pcie(2, 1), efficiencyBp = 8000) {
  return {
    video: {
      width: 1920, height: 1080, fpsNumerator: 30, fpsDenominator: 1, bitDepth: 8,
      colorFormat: abi.COLOR.RGB444, streams: 1, actualBytesPerFrame: null, ...video,
    },
    link,
    efficiencyBp,
  };
}
const assess = (...args) => {
  const outcome = engine.assess(input(...args));
  assert.deepEqual(outcome.error, undefined);
  return outcome.value;
};
const whole = (value) => ({ numerator: BigInt(value), denominator: 1n });
const near = (actual, expected) =>
  assert.ok(Math.abs(actual - expected) <= 1e-12 * Math.max(1, Math.abs(expected)), `${actual} != ${expected}`);

test("オフセット・列挙・サイズが c_abi.h と一致する", () => {
  const header = readFileSync(new URL("../../include/lbc/c_abi.h", import.meta.url), "utf8");
  const defines = Object.fromEntries(
    [...header.matchAll(/^#define LBC_ABI_(\w+) (\d+)u\b/gm)].map(([, name, value]) => [name, Number(value)]));
  let checked = 0;
  const compare = (prefix, table) => {
    const names = Object.keys(defines).filter((name) => name.startsWith(prefix));
    for (const [name, value] of Object.entries(table)) {
      assert.equal(defines[prefix + name], value, prefix + name);
      checked++;
    }
    return names.length;
  };
  // 件数も比べて、ヘッダ側にあって画面側にない項目を見つける。
  assert.equal(compare("ASSESS_IN_", abi.ASSESS_IN), Object.keys(abi.ASSESS_IN).length);
  assert.equal(compare("ASSESS_OUT_", abi.ASSESS_OUT), Object.keys(abi.ASSESS_OUT).length);
  assert.equal(compare("UART_IN_", abi.UART_IN), Object.keys(abi.UART_IN).length);
  assert.equal(compare("UART_OUT_", abi.UART_OUT), Object.keys(abi.UART_OUT).length);
  compare("HEADER_", abi.HEADER);
  compare("COLOR_", abi.COLOR);
  compare("LINK_", abi.LINK);
  compare("PARITY_", abi.PARITY);
  compare("VERDICT_", abi.VERDICT);
  assert.equal(defines.VERSION, abi.ABI_VERSION);
  assert.equal(defines.ASSESS_INPUT_SIZE, abi.SIZE.ASSESS_INPUT);
  assert.equal(defines.ASSESS_OUTPUT_SIZE, abi.SIZE.ASSESS_OUTPUT);
  assert.equal(defines.UART_INPUT_SIZE, abi.SIZE.UART_INPUT);
  assert.equal(defines.UART_OUTPUT_SIZE, abi.SIZE.UART_OUTPUT);
  assert.ok(checked > 75, `${checked}`);
});

test("画面側の符号化が、設計のオフセットへ直接書いたバイト列と一致する", () => {
  assert.deepEqual(
    abi.encodeAssess(input({ actualBytesPerFrame: 7000000, fpsNumerator: 2997, fpsDenominator: 100, streams: 3 },
      pcie(3, 8), 7999)),
    assessBytes({ num: 2997, den: 100, streams: 3, hasActual: 1, actual: 7000000, gen: 3, lanes: 8,
      mac: 0, baud: 0, data: 0, stop: 0, bp: 7999 }));
  assert.deepEqual(abi.encodeAssess(input({}, ethernet(12345))),
    assessBytes({ link: 2, gen: 0, lanes: 0, mac: 12345, baud: 0, data: 0, stop: 0 }));
  assert.deepEqual(abi.encodeAssess(input({}, uart(19200, 2, 2))),
    assessBytes({ link: 3, gen: 0, lanes: 0, mac: 0, baud: 19200, parity: 2, stop: 2 }));
  assert.deepEqual(
    abi.encodeUartTime({ baud: 19200, dataBits: 8, parity: 1, stopBits: 2, byteCount: 5, efficiencyBp: 9000 }),
    uartBytes({ baud: 19200, parity: 1, stop: 2, count: 5, bp: 9000 }));
});

test("AC01〜AC03・AC05・AC06・AC10：手計算の値と一致する", () => {
  const rgb = assess({}, ethernet(1e9), 8000);
  assert.deepEqual(rgb.video.idealBytesPerFrame, whole(6220800));
  assert.deepEqual(rgb.bytesPerSecond.required, whole(186624000));
  assert.deepEqual(rgb.bytesPerSecond.theoretical, whole(125000000));
  assert.deepEqual(rgb.bytesPerSecond.usable, whole(100000000));
  assert.equal(rgb.verdict, abi.VERDICT.EXCEEDS);
  const yuv422 = assess({ bitDepth: 10, colorFormat: 2 }, pcie(3, 1), 10000);
  assert.deepEqual(yuv422.bytesPerSecond.ideal, whole(155520000));
  assert.deepEqual(yuv422.bytesPerSecond.theoretical, { numerator: 12800000000n, denominator: 13n });
  const yuv420 = assess({ colorFormat: 3, actualBytesPerFrame: 3317760 });
  assert.deepEqual(yuv420.bytesPerSecond.ideal, whole(93312000));
  assert.deepEqual(yuv420.video.comparisonMinusIdeal, whole(207360));
  const tiny = assess({ width: 2, height: 2, bitDepth: 10, colorFormat: 3 });
  assert.deepEqual(tiny.video.idealBytesPerFrame, { numerator: 15n, denominator: 2n });
  assert.equal(tiny.video.minimumBytesPerFrame, 8n);
  assert.equal(tiny.video.hasActual, false);
});

test("AC04・AC09：等値と ±1 B/frame", () => {
  const at = (actualBytesPerFrame) =>
    assess({ fpsNumerator: 100, colorFormat: 3, actualBytesPerFrame });
  assert.deepEqual(at(4000000).bytesPerSecond.usable, whole(400000000));
  assert.deepEqual([3999999, 4000000, 4000001].map((n) => [at(n).verdict, at(n).ordering]),
    [[1, -1], [1, 0], [2, 1]]);
  assert.equal(at(4000000).display.headroomPercent, 0);
});

test("29.97 と 30000/1001 は表示が同じ 100.000% でも判定が異なる", () => {
  const link = ethernet(1491499008);
  const decimal = assess({ fpsNumerator: 2997, fpsDenominator: 100 }, link, 10000);
  const ntsc = assess({ fpsNumerator: 30000, fpsDenominator: 1001 }, link, 10000);
  assert.equal(decimal.display.utilizationPercent.toFixed(3), "100.000");
  assert.equal(ntsc.display.utilizationPercent.toFixed(3), "100.000");
  assert.deepEqual([decimal.verdict, ntsc.verdict], [1, 2]);
  assert.deepEqual(ntsc.video.fps, { numerator: 30000n, denominator: 1001n });
});

test("2^53 を超える整数を桁落ちなく返す", () => {
  const actual = 2 ** 33 - 3;
  const value = assess({
    width: 32768, height: 32768, bitDepth: 16, streams: 1021, fpsNumerator: 1000999,
    fpsDenominator: 1001, actualBytesPerFrame: actual,
  }, ethernet(1.6e12), 10000);
  const numerator = BigInt(actual) * 1000999n * 1021n;
  assert.ok(numerator > 2n ** 53n && numerator % 2n === 1n);
  assert.notEqual(BigInt(Number(numerator)), numerator);
  assert.deepEqual(value.bytesPerSecond.required, { numerator, denominator: 1001n });
});

test("AC07：UART の転送時間", () => {
  const time = (byteCount, efficiencyBp = 10000) =>
    engine.uartTime({ baud: 9600, dataBits: 8, parity: 0, stopBits: 1, byteCount, efficiencyBp }).value;
  assert.deepEqual(time(100).theoreticalSeconds, { numerator: 5n, denominator: 48n });
  near(time(100).display.theoreticalMs, 1000 / 9.6);
  near(time(1).display.theoreticalMs, 10 / 9.6);
  assert.deepEqual(time(100, 5000).estimatedSeconds, { numerator: 5n, denominator: 24n });
});

test("AC08：各項目の異常値が、その項目のエラーになる", () => {
  const fail = (code, field, ...args) => {
    const outcome = engine.assess(input(...args));
    assert.equal(outcome.ok, false);
    assert.equal(outcome.value, undefined);
    assert.deepEqual([outcome.error.code, outcome.error.field], [code, field]);
  };
  for (const x of [0, -1, NaN, Infinity, 1.5, 32769]) fail(1, 1, { width: x });
  fail(1, 2, { height: 0 });
  fail(1, 3, { fpsNumerator: 0 });
  fail(1, 3, { fpsNumerator: 1001 });
  fail(1, 4, { fpsDenominator: 1002 });
  fail(2, 5, { bitDepth: 9 });
  fail(2, 6, { colorFormat: 4 });
  fail(1, 7, { streams: 1025 });
  fail(1, 8, { actualBytesPerFrame: 0 });
  fail(1, 8, { actualBytesPerFrame: 6220799 });
  fail(2, 9, {}, { kind: 4 });
  fail(2, 10, {}, pcie(4, 1));
  fail(2, 11, {}, pcie(1, 3));
  fail(1, 12, {}, ethernet(1.6e12 + 1));
  fail(1, 13, {}, uart(1e8 + 1));
  fail(2, 14, {}, { ...uart(9600), dataBits: 7 });
  fail(2, 15, {}, uart(9600, 3));
  fail(2, 16, {}, uart(9600, 0, 1.5));
  fail(1, 17, {}, pcie(1, 1), 0);
  fail(1, 17, {}, pcie(1, 1), 10001);
  fail(1, 1, { colorFormat: 2, width: 1921 });
  const count = engine.uartTime({ baud: 9600, dataBits: 8, parity: 0, stopBits: 1, byteCount: 0, efficiencyBp: 1 });
  assert.equal(count.error.field, 18);
});

test("型の誤りと u32 の折返しを、WASM を呼ぶ前に拒否する", () => {
  const calls = [];
  const spied = abi.createEngine(new Proxy(module, {
    get: (target, name) => {
      if (name === "_lbc_assess") calls.push(name);
      return target[name];
    },
  }));
  for (const bad of ["1", null, undefined, 1n, NaN, -1, 1.5, 4294967296, 4294967297]) {
    assert.throws(() => spied.assess(input({ colorFormat: bad })), abi.AbiError);
    assert.throws(() => spied.assess(input({}, { ...uart(9600), parity: bad })), abi.AbiError);
  }
  for (const bad of ["1920", "", null, undefined, 1920n, true]) {
    if (bad !== null) assert.throws(() => spied.assess(input({ actualBytesPerFrame: bad })), abi.AbiError);
    assert.throws(() => spied.assess(input({ width: bad })), abi.AbiError);
  }
  assert.equal(calls.length, 0);
});

test("成功 → 失敗 → 成功で前の結果が混ざらず、繰り返しても確保が増えない", () => {
  const first = assess();
  const probe = module._malloc(456);
  module._free(probe);
  for (let i = 0; i < 20000; i++) {
    const bad = engine.assess(input({ width: 0 }));
    assert.equal(bad.ok, false);
    engine.uartTime({ baud: 9600, dataBits: 8, parity: 0, stopBits: 1, byteCount: 1, efficiencyBp: 1 });
    assert.throws(() => engine.assess(input({ width: "x" })), abi.AbiError);
  }
  assert.deepEqual(assess(), first);
  const again = module._malloc(456);
  module._free(again);
  assert.equal(again, probe);
  assert.equal(module.HEAPU8.byteLength, memorySize);
});

test("メモリ境界：不足・NULL・重複・範囲外では出力と周囲に触れない", () => {
  const heap = () => module.HEAPU8;
  const base = module._malloc(4096);
  const run = (inputAt, inputSize, outputAt, outputSize) =>
    module._lbc_assess(inputAt, inputSize, outputAt, outputSize) >>> 0;
  const prepare = (at = base) => {
    heap().fill(0xa5, base, base + 4096);
    heap().set(assessBytes(), at);
  };
  const untouched = (from, to) => assert.ok(heap().subarray(from, to).every((b) => b === 0xa5));
  const out = base + 1024;

  prepare();
  assert.equal(run(base, 144, out, 456), 0);
  untouched(base + 144, out);
  untouched(out + 456, base + 4096);

  prepare(base + 1); // 非整列
  assert.equal(run(base + 1, 144, out + 3, 460), 0);
  untouched(out, out + 3);
  untouched(out + 3 + 456, base + 4096);

  const rejected = [
    [100, base, 144, 0, 456], [101, base, 144, out, 455], [104, base, 144, base + 143, 456],
    [104, base, 144, base, 456], [104, 0xffffff80, 0x100, out, 456], [104, base, 144, out, 0xffffffff],
  ];
  for (const [code, ...args] of rejected) {
    prepare();
    assert.equal(run(...args), code, String(args));
    assert.deepEqual(heap().slice(base, base + 144), assessBytes());
    untouched(base + 144, base + 4096);
  }
  for (const [code, inputAt, inputSize] of [[100, 0, 144], [101, base, 143], [101, base, 0]]) {
    prepare();
    assert.equal(run(inputAt, inputSize, out, 456), code);
    const written = heap().slice(out, out + 456);
    assert.equal(new DataView(written.buffer).getUint32(8, true), code);
    assert.ok(written.subarray(12).every((b) => b === 0));
    untouched(out + 456, base + 4096);
  }

  // WASM メモリの末尾ちょうどは書ける。1バイトでも外なら trap し、メモリ外へは書かれない。
  const tail = heap().slice(memorySize - 456);
  prepare();
  assert.equal(run(base, 144, memorySize - 456, 456), 0);
  assert.throws(() => run(base, 144, memorySize - 455, 456), WebAssembly.RuntimeError);
  heap().set(tail, memorySize - 456);
  assert.equal(run(base, 144, out, 456), 0);
  module._free(base);
});

test("呼出し層：確保失敗・範囲外・版違い・契約外の応答を結果として返さない", () => {
  const fake = (overrides) => new Proxy(module, {
    get: (target, name) => overrides[name] ?? target[name],
  });
  assert.throws(() => abi.createEngine(fake({ _lbc_abi_version: () => 2 })), abi.AbiError);
  assert.throws(() => abi.createEngine(fake({ _lbc_sizeof_assess_output: () => 464 })), abi.AbiError);
  const freed = [];
  const withMalloc = (malloc) =>
    abi.createEngine(fake({ _malloc: malloc, _free: (p) => freed.push(p) }));
  assert.throws(() => withMalloc(() => 0).assess(input()), /確保/);
  assert.throws(() => withMalloc(() => memorySize - 8).assess(input()), /範囲外/);
  assert.deepEqual(freed, [memorySize - 8]);
  assert.throws(() => abi.createEngine(fake({ _lbc_assess: () => 104 })).assess(input()), /境界エラー 104/);
  assert.throws(() => abi.createEngine(fake({ _lbc_assess: () => 0 })).assess(input()), /契約/);
});
