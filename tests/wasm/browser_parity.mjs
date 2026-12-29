// AC11（ブラウザ）：ブラウザ用 WASM を、Node 照合が書き出した同じ入力とネイティブ結果で照合する。
import { runParity } from "./compare.mjs";

const result = document.getElementById("result");
try {
  const load = async (name) => {
    const response = await fetch(name);
    if (!response.ok) throw new Error(`${name}: HTTP ${response.status}`);
    return new Uint8Array(await response.arrayBuffer());
  };
  const { default: createModule } = await import("./lbc-web.mjs");
  const [module, input, expected] = await Promise.all(
    [createModule(), load("input.bin"), load("native.bin")]);
  const summary = runParity(module, input, expected);
  result.textContent = `${summary.mismatchCount === 0 ? "PASS" : "FAIL"}\n${JSON.stringify(summary, null, 1)}`;
} catch (error) {
  result.textContent = `FAIL\n${error.stack ?? error}`;
}
