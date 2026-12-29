// 実際の画面（index.html）を iframe で開き、入力欄と送信を通して結果・エラー表示を確認する。
// 期待値は手計算の受入値。ブラウザで browser_ui.html を開くと実行される。
const output = document.getElementById("result");
const frame = document.getElementById("page");
const wait = (time) => new Promise((resolve) => setTimeout(resolve, time));
const lines = [];
const check = (name, ok, info = "") =>
  lines.push(`${ok ? "pass" : "FAIL"} ${name}${ok ? "" : ` :: ${String(info).slice(0, 300)}`}`);

try {
  let doc = null;
  for (let i = 0; i < 200 && !doc; i++) {
    await wait(50);
    const candidate = frame.contentDocument;
    if (candidate?.querySelector("#assess button[type=submit]:enabled")) doc = candidate;
  }
  if (!doc) throw new Error("画面の計算エンジンが有効になりません");
  await run(doc, frame.contentWindow);
} catch (error) {
  lines.push(`FAIL ${error.stack ?? error}`);
}
const failed = lines.filter((line) => line.startsWith("FAIL")).length;
output.textContent = `${failed === 0 ? "PASS" : "FAIL"} ${lines.length - failed}/${lines.length}\n${lines.join("\n")}`;

async function run(doc, page) {
  const $ = (id) => doc.getElementById(id);
  const assess = $("assess");
  const uart = $("uart");
  const set = (id, value) => {
    const node = $(id);
    node.value = value;
    node.dispatchEvent(new page.Event(node.tagName === "SELECT" ? "change" : "input", { bubbles: true }));
  };
  const kind = (value) => assess.querySelector(`[name=kind][value="${value}"]`).click();
  const result = () => $("assess-result").innerText;
  const time = () => $("uart-result").innerText;
  const verdict = () => $("assess-result").querySelector(".verdict")?.className ?? "none";
  const error = (id) => $(`${id}-error`).textContent;
  const has = (text, ...parts) => parts.every((part) => text.includes(part));
  const submit = async (values, link = 1, form = assess) => {
    form.reset();
    await wait(5);
    if (form === assess) kind(link);
    for (const [id, value] of Object.entries(values)) set(id, value);
    form.requestSubmit();
  };

  await submit({ fps: "30", depth: "8", color: "1" }, 2);
  check("AC01/AC06 Ethernet", verdict() === "verdict exceeds" &&
    has(result(), "186,624,000", "125,000,000", "100,000,000"), result());
  await submit({ fps: "30" }, 1);
  check("AC02/AC04 PCIe Gen2 x1 80%", has(result(), "155,520,000", "500,000,000", "400,000,000"), result());
  await submit({ generation: "3" }, 1);
  check("AC05 PCIe Gen3 x1", has(result(), "12,800,000,000/13", "128b/130b", "64/65"), result());
  await submit({ color: "3", depth: "8", fps: "30", actual: "3317760" });
  check("AC03/AC10 実格納と理想の差",
    has(result(), "93,312,000", "3,317,760 B（実格納サイズ）", "207,360 B"), result());
  for (const [actual, style, text] of [["3999999", "fits", "仮定上、収まります\n"],
    ["4000000", "fits", "必要量と上限が同じ"], ["4000001", "exceeds", "仮定上、超過します"]]) {
    await submit({ fps: "100", depth: "8", color: "3", actual });
    check(`AC09 等値境界 ${actual}`, verdict() === `verdict ${style}` && has(result(), text), result());
  }
  for (const [fps, style, fraction] of [["29.97", "fits", "2,997/100"],
    ["30000/1001", "exceeds", "30,000/1,001"]]) {
    await submit({ fps, depth: "8", color: "1", mac: "1491499008", efficiency: "100" }, 2);
    check(`fps ${fps} は表示 100.000%`, verdict() === `verdict ${style}` &&
      has(result(), "利用率 100.000%", fraction), result());
  }
  await submit({ width: "32768", height: "32768", fps: "1000999/1001", depth: "16", color: "1",
    streams: "1021", actual: "8589934589", mac: "1600000000000" }, 2);
  const big = (8589934589n * 1000999n * 1021n).toString().replace(/\B(?=(\d{3})+$)/g, ",");
  check("2^53 超を全桁表示", has(result(), `${big}/1,001`), result());
  await submit({ color: "3", width: "2", height: "2" });
  check("理想 7.5 B・最小 8 B・実格納は未指定",
    has(result(), "15/2 B", "8 B（最小バイト数）", "未指定", "1/2 B"), result());
  await submit({ baud: "9600", parity: "1", stop: "2" }, 3);
  check("UART 8E2 は 12 bit", has(result(), "12 bit", "800 B/s"), result());

  // 成功結果を出してから不正値へ変え、変更時の消去・項目エラー・フォーカスまで見る。
  const rejects = async (name, values, id, pattern, link = 1) => {
    await submit({});
    const shown = verdict() !== "none";
    kind(link);
    for (const [key, value] of Object.entries(values)) set(key, value);
    const cleared = verdict() === "none";
    assess.requestSubmit();
    check(name, shown && cleared && pattern.test(error(id)) &&
      $(id).getAttribute("aria-invalid") === "true" && doc.activeElement.id === id &&
      !has(result(), "MB/s"), [shown, cleared, error(id), doc.activeElement.id, result()]);
  };
  await rejects("空欄", { width: "" }, "width", /空欄は0/);
  await rejects("0", { width: "0" }, "width", /範囲外/);
  await rejects("実格納 0 は未指定と別", { actual: "0" }, "actual", /範囲外/);
  await rejects("実格納の空白", { actual: " " }, "actual", /空白/);
  await rejects("負", { height: "-1" }, "height", /符号/);
  await rejects("指数", { width: "1e3" }, "width", /指数/);
  await rejects("16進", { width: "0x780" }, "width", /10進数/);
  await rejects("全角", { width: "１９２０" }, "width", /半角/);
  await rejects("u32 を超える値", { width: "4294969216" }, "width", /範囲外/);
  await rejects("4:2:2 の奇数幅", { width: "1921" }, "width", /偶数/);
  await rejects("4:2:0 の奇数高さ", { color: "3", height: "1081" }, "height", /偶数/);
  await rejects("fps 1000 超", { fps: "1000.001" }, "fps", /範囲外/);
  await rejects("fps 小数4桁", { fps: "29.9701" }, "fps", /3桁/);
  await rejects("fps 分母 1002", { fps: "1/1002" }, "fps", /分母/);
  await rejects("fps 分母 0", { fps: "30/0" }, "fps", /分母/);
  await rejects("ストリーム 1025", { streams: "1025" }, "streams", /範囲外/);
  await rejects("効率 0", { efficiency: "0" }, "efficiency", /0% は使えません/);
  await rejects("効率 100.01", { efficiency: "100.01" }, "efficiency", /範囲外/);
  await rejects("効率 小数3桁", { efficiency: "80.001" }, "efficiency", /2桁/);
  await rejects("MAC 上限超", { mac: "1600000000001" }, "mac", /範囲外/, 2);
  await rejects("baud 上限超", { baud: "100000001" }, "baud", /範囲外/, 3);

  await submit({});
  const option = $("depth").options[0];
  option.value = "4294967304"; // 2^32 + 8：折り返すと 8 になる値
  $("depth").selectedIndex = 0;
  assess.requestSubmit();
  check("書き換えた選択肢を拒否", /一覧から/.test(error("depth")) && !has(result(), "MB/s"), result());
  option.value = "8";
  await submit({});
  kind(2);
  set("mac", "abc");
  kind(1);
  assess.requestSubmit();
  check("未選択方式の不正値は無視", verdict() === "verdict fits", result());
  await submit({ width: "1921" });
  set("color", "1");
  check("別項目の変更で計算核エラーも消える", error("width") === "" && !$("width").hasAttribute("aria-invalid"));
  assess.requestSubmit();
  check("失敗後に復帰", has(result(), "MB/s"), result());
  await submit({ width: "", height: "x" });
  check("複数エラーは最初の項目へ移動", has(result(), "2か所") && doc.activeElement.id === "width", result());
  assess.reset();
  await wait(5);
  check("初期化で全消去", $("width").value === "1920" && !assess.querySelector("[aria-invalid]") &&
    verdict() === "none", result());

  await submit({}, 1, uart);
  check("AC07 UART 100 byte", has(time(), "推定 104.166667 ms", "5/48 秒"), time());
  set("u-count", "1");
  check("UART 変更で消去", !has(time(), "ms"), time());
  uart.requestSubmit();
  check("UART 1 byte", has(time(), "1.041667 ms"), time());
  await submit({ "u-efficiency": "50" }, 1, uart);
  check("UART 効率 50%", has(time(), "推定 208.333333 ms", "理論値 104.166667 ms"), time());
  for (const [id, value, pattern] of [["u-count", "0", /範囲外/], ["u-count", "", /空欄/],
    ["u-count", "8589934593", /範囲外/], ["u-baud", "0", /範囲外/], ["u-efficiency", "0", /0% は/]]) {
    await submit({ [id]: value }, 1, uart);
    check(`UART ${id} = ${value || "空欄"}`, pattern.test(error(id)) && !has(time(), "秒"), time());
  }

  for (let i = 0; i < 1000; i++) assess.requestSubmit();
  check("1000回連続で計算できる", has(result(), "MB/s"), result());
  const urls = page.performance.getEntriesByType("resource").map((entry) => entry.name);
  check("読み込みは同一オリジンのみ",
    urls.length > 0 && urls.every((url) => url.startsWith(`${location.origin}/`) || url.startsWith("data:")), urls);
}
