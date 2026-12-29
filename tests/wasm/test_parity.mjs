// AC11 / ABI17 / ABI18（Node）：ネイティブと WASM の結果を同じ入力バイト列で照合する。
// 使い方：node test_parity.mjs <lbc-node.mjs> <lbc_abi_replay> <作業フォルダー>
// 作業フォルダーの input.bin / native.bin はブラウザ照合でもそのまま使う。
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import path from "node:path";
import test from "node:test";
import { pathToFileURL } from "node:url";
import { runParity } from "./compare.mjs";
import { buildVectors } from "./vectors.mjs";

const [modulePath, replay, directory] = process.argv.slice(2);
const { default: createModule } = await import(pathToFileURL(path.resolve(modulePath)));
const module = await createModule();

mkdirSync(directory, { recursive: true });
const inputFile = path.join(directory, "input.bin");
const nativeFile = path.join(directory, "native.bin");
const input = buildVectors();
writeFileSync(inputFile, input);
const native = spawnSync(replay, [inputFile, nativeFile], { encoding: "utf8" });
assert.equal(native.status, 0, `native replay failed: ${native.error ?? native.stderr}`);
const expected = new Uint8Array(readFileSync(nativeFile));

test("ネイティブと WASM の戻り値・正確値・判定・エラーが一致する", () => {
  const summary = runParity(module, input, expected);
  console.log(JSON.stringify(summary));
  assert.deepEqual(summary.mismatches, []);
  assert.equal(summary.mismatchCount, 0);
  assert.ok(summary.success > 30000 && summary.failures > 4000);
});

test("照合そのものが1ビットの違いと許容差超過を検出する", () => {
  const one = input.slice(0, 145);
  const good = expected.slice(0, 460);
  assert.equal(runParity(module, one, good).mismatchCount, 0);
  for (const at of [0, 4 + 16, 4 + 160, 4 + 176, 4 + 304]) {
    const bad = good.slice();
    bad[at] ^= 1;
    assert.equal(runParity(module, one, bad).mismatchCount, 1, `offset ${at}`);
  }
  const view = (bytes) => new DataView(bytes.buffer);
  for (const [scale, count] of [[1 + 1e-13, 0], [1 + 1e-11, 1]]) {
    const bad = good.slice();
    view(bad).setFloat64(4 + 312, view(good).getFloat64(4 + 312, true) * scale, true);
    assert.equal(runParity(module, one, bad).mismatchCount, count);
  }
});
