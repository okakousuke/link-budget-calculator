// 入力の字句検査と表示用文字列の試験（WASM 不要）。
import assert from "node:assert/strict";
import test from "node:test";
import { basisPoints, bits, decimal, integer, ms, ratio } from "../../web/format.mjs";
import {
  parseChoice, parseFps, parseInteger, parseOptionalInteger, parsePercentToBp,
} from "../../web/input.mjs";
import { describeCoreError } from "../../web/messages.mjs";

const value = (parsed) => {
  assert.ok(parsed.ok, parsed.message);
  return parsed.value;
};
const rejects = (parse, text, pattern) => {
  const parsed = parse(text);
  assert.equal(parsed.ok, false, JSON.stringify(text));
  assert.match(parsed.message, pattern, JSON.stringify(text));
};
const MALFORMED = [
  ["", /空欄は0として扱いません/], [" ", /空白/], ["1 0", /空白/], ["10\t", /空白/], ["10　", /空白/],
  ["１０", /半角/], ["+1", /符号/], ["-1", /符号/], ["−1", /符号/], ["0x10", /10進数/],
  ["1e3", /指数/], ["1.5E+3", /指数/], ["1,920", /カンマ/], ["NaN", /入力してください/],
  ["Infinity", /入力してください/], ["10px", /入力してください/], ["1..2", /入力してください/],
  [".5", /入力してください/], ["5.", /入力してください/],
];

test("整数欄", () => {
  assert.equal(value(parseInteger("1920")), 1920);
  assert.equal(value(parseInteger("0")), 0);
  assert.equal(value(parseInteger("1600000000000")), 1600000000000);
  assert.equal(value(parseInteger("9".repeat(400))), Infinity);
  for (const [text, pattern] of MALFORMED) rejects(parseInteger, text, pattern);
  rejects(parseInteger, "1.0", /小数/);
});

test("任意欄は空欄と0を区別し、空白だけの入力は空欄とみなさない", () => {
  assert.equal(value(parseOptionalInteger("")), null);
  assert.equal(value(parseOptionalInteger("0")), 0);
  rejects(parseOptionalInteger, " ", /空白/);
});

test("fps は正確な分数になる", () => {
  const cases = {
    60: [60, 1], "29.97": [2997, 100], "29.970": [2997, 100], "23.976": [23976, 1000],
    "60.000": [60, 1], "0.001": [1, 1000], "0.0": [0, 1], "30000/1001": [30000, 1001], "1/0": [1, 0],
    "999.999": [999999, 1000],
  };
  for (const [text, [numerator, denominator]] of Object.entries(cases)) {
    assert.deepEqual(value(parseFps(text)), { numerator, denominator }, text);
  }
  for (const [text, pattern] of MALFORMED) rejects(parseFps, text, pattern);
  rejects(parseFps, "29.9701", /3桁/);
  rejects(parseFps, "30000 / 1001", /空白/);
  rejects(parseFps, "30/1/1", /入力してください/);
  rejects(parseFps, "29.97/1", /入力してください/);
});

test("効率は 0.01% 単位の整数になる", () => {
  const cases = { 80: 8000, "80.5": 8050, "0.01": 1, "100": 10000, "100.00": 10000, 0: 0,
    "0.29": 29, "57.29": 5729, "100.01": 10001 };
  for (const [text, bp] of Object.entries(cases)) assert.equal(value(parsePercentToBp(text)), bp, text);
  for (const [text, pattern] of MALFORMED) rejects(parsePercentToBp, text, pattern);
  rejects(parsePercentToBp, "80.001", /2桁/);
});

test("選択肢は用意した値だけを通す", () => {
  assert.equal(value(parseChoice("16", [8, 10, 12, 16])), 16);
  for (const text of ["", "9", "08", "4294967297", "1e1"]) rejects((t) => parseChoice(t, [8, 10]), text, /一覧/);
});

test("表示：BigInt は桁落ちせず、有理数は分子/分母のまま", () => {
  assert.equal(integer(8778913153024000001n), "8,778,913,153,024,000,001");
  assert.equal(integer(0n), "0");
  assert.equal(ratio({ numerator: 12800000000n, denominator: 13n }), "12,800,000,000/13");
  assert.equal(ratio({ numerator: 6220800n, denominator: 1n }), "6,220,800");
  assert.deepEqual([1n, 29n, 8000n, 10000n].map(basisPoints), ["0.01%", "0.29%", "80.00%", "100.00%"]);
  assert.equal(decimal(0), "0.000");
  assert.equal(decimal(0.00096), "0.00096");
  assert.equal(decimal(100.0000995), "100.000");
  assert.equal(decimal(186.624), "186.624");
  assert.equal(decimal(0.4), "0.400");
  assert.equal(decimal(-0.0000995), "-0.0000995");
  assert.equal(bits(3200000000), "3,200,000,000");
  assert.equal(bits(7876923076.923077), "7,876,923,076.923");
  assert.equal(bits(0.0008), "0.0008");
  assert.equal(ms(104.16666666666667), "104.166667");
});

test("計算核の全 field・全区分に説明がある", () => {
  for (let field = 1; field <= 19; field++) {
    for (const code of [1, 2, 3]) {
      const { label, message } = describeCoreError({ code, field });
      assert.ok(label !== "入力" && message.length > 10, `${code}/${field}`);
    }
  }
});
