// 画面：入力の字句検査 → WASM呼出し → 結果表示。帯域の計算と判定は一切行わない。
import { COLOR, LINK, PARITY, VERDICT, createEngine } from "./lbc-abi.mjs";
import {
  parseChoice, parseFps, parseInteger, parseOptionalInteger, parsePercentToBp,
} from "./input.mjs";
import { basisPoints, bits, decimal, integer, ms, ratio } from "./format.mjs";
import { describeCoreError } from "./messages.mjs";

const $ = (id) => document.getElementById(id);

function el(tag, attributes = {}, ...children) {
  const node = document.createElement(tag);
  for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
  node.append(...children);
  return node;
}

const choice = (...allowed) => (text) => parseChoice(text, allowed);
const PARITIES = Object.values(PARITY);
const PARITY_NAMES = { [PARITY.NONE]: "なし", [PARITY.EVEN]: "偶数", [PARITY.ODD]: "奇数" };
const COLOR_NAMES = {
  [COLOR.RGB444]: ["RGB / 4:4:4", "幅 × 高さ × 3"],
  [COLOR.YUV422]: ["4:2:2", "幅 × 高さ × 2"],
  [COLOR.YUV420]: ["4:2:0", "幅 × 高さ × 1.5"],
};

let engine = null;

function engineFailed(message) {
  engine = null;
  const box = $("engine");
  box.hidden = false;
  box.className = "engine failed";
  box.setAttribute("role", "alert");
  box.textContent = message;
  for (const button of document.querySelectorAll('button[type="submit"]')) button.disabled = true;
}

// ---- フォーム共通：項目エラー、古い結果の消去、送信 ----

/**
 * parsers(form) は { 項目id: 字句検査 } を返す（未選択の方式の項目は含めない）。
 * fieldIds は計算核の field 番号 → 項目id。
 */
function setUpForm({ form, result, placeholder, parsers, fieldIds, run, render }) {
  const coreErrors = new Set();

  const control = (id) => $(id);
  const setError = (id, message) => {
    $(`${id}-error`).textContent = message;
    if (message) control(id).setAttribute("aria-invalid", "true");
    else control(id).removeAttribute("aria-invalid");
  };
  const clearErrors = () => {
    for (const node of form.querySelectorAll(".error")) setError(node.id.slice(0, -6), "");
    coreErrors.clear();
  };
  const showPlaceholder = () =>
    result.replaceChildren(el("p", { class: "placeholder" }, placeholder));
  const showFailure = (title, detail) =>
    result.replaceChildren(
      el("div", { class: "verdict exceeds", role: "alert" },
        el("strong", {}, title), el("p", {}, detail)));

  // 入力が変わった時点で、以前の結果と、その項目・計算核のエラーは無効になる。
  const invalidate = (event) => {
    showPlaceholder();
    const id = event.target.name === "kind" ? "kind" : event.target.id;
    if (id) setError(id, "");
    for (const other of coreErrors) setError(other, "");
    coreErrors.clear();
  };
  form.addEventListener("input", invalidate);
  form.addEventListener("change", invalidate);
  form.addEventListener("reset", () => {
    clearErrors();
    showPlaceholder();
  });

  form.addEventListener("submit", (event) => {
    event.preventDefault();
    clearErrors();
    showPlaceholder();
    if (!engine) return;

    const values = {};
    const invalid = [];
    for (const [id, parse] of Object.entries(parsers())) {
      const text = id === "kind" ? new FormData(form).get("kind") ?? "" : control(id).value;
      const parsed = parse(text);
      if (parsed.ok) {
        values[id] = parsed.value;
      } else {
        setError(id, parsed.message);
        invalid.push(id);
      }
    }
    if (invalid.length > 0) {
      showFailure("計算していません", `入力を直してください（${invalid.length}か所）。`);
      focusOn(invalid[0]);
      return;
    }

    let outcome;
    try {
      outcome = run(engine, values);
    } catch (error) {
      console.error(error);
      showPlaceholder();
      engineFailed("計算エンジンで問題が起きたため停止しました。ページを再読み込みしてください。");
      return;
    }
    if (!outcome.ok) {
      const { label, message } = describeCoreError(outcome.error);
      const id = fieldIds[outcome.error.field];
      if (id) {
        setError(id, message);
        coreErrors.add(id);
      }
      showFailure("計算できませんでした", `${label}：${message}`);
      if (id) focusOn(id);
      return;
    }
    result.replaceChildren(...render(outcome.value));
  });

  function focusOn(id) {
    (id === "kind" ? form.querySelector('[name="kind"]') : control(id)).focus();
  }
  showPlaceholder();
}

// ---- 表示部品 ----

const definitions = (rows) =>
  el("dl", {}, ...rows.flatMap(([term, value]) => [el("dt", {}, term), el("dd", {}, value)]));
const basis = (items) => el("ul", { class: "basis" }, ...items.map((text) => el("li", {}, text)));

function rateTable({ bytesPerSecond, display }) {
  const rows = [
    ["理想（データのみ）", "ideal", false],
    ["必要（判定に使用）", "required", true],
    ["理論上限", "theoretical", false],
    ["利用可能（効率を適用）", "usable", true],
  ];
  const head = ["", "MB/s", "GB/s", "MiB/s", "bit/s"];
  return el("div", { class: "scroll", tabindex: "0", role: "group", "aria-label": "帯域の表" },
    el("table", {},
      el("thead", {}, el("tr", {}, ...head.map((text) => el("th", { scope: "col" }, text)))),
      el("tbody", {}, ...rows.map(([label, key, strong]) =>
        el("tr", strong ? { class: "key" } : {},
          el("th", { scope: "row" }, label),
          ...["mb", "gb", "mib", "bits"].map((unit) =>
            el("td", {}, (unit === "bits" ? bits : decimal)(display[key][unit]))))))));
}

function linkBasis({ link, bytesPerSecond, efficiencyBp }) {
  const theoretical = `${ratio(bytesPerSecond.theoretical)} B/s`;
  const usable =
    `利用可能 = 理論上限 × 効率 ${basisPoints(efficiencyBp)} = ${ratio(bytesPerSecond.usable)} B/s`;
  if (link.kind === LINK.PCIE) {
    const encoding = link.generation === 3n ? "128b/130b" : "8b/10b";
    return [
      `PCIe Gen${link.generation} x${link.lanes}（片方向）：${integer(link.transfersPerSecond)} T/s/lane`,
      `符号化 ${encoding}：効率 ${ratio(link.encodingEfficiency)}`,
      `理論上限 = 転送レート × レーン数 × 符号化効率 ÷ 8 = ${theoretical}`,
      usable,
    ];
  }
  if (link.kind === LINK.ETHERNET) {
    return [
      `Ethernet 公称MACデータレート：${integer(link.macRate)} bit/s（物理層の符号化は差し引き済みの値として扱います）`,
      `理論上限 = MACデータレート ÷ 8 = ${theoretical}`,
      usable,
    ];
  }
  return [
    `UART ${integer(link.baud)} baud、パリティ${PARITY_NAMES[link.parity]}、ストップ ${link.stopBits} bit`,
    `1バイトあたり ${link.frameBits} bit（スタート・データ・パリティ・ストップの合計）`,
    `理論上限 = ボーレート ÷ 1バイトのbit数 = ${theoretical}`,
    usable,
  ];
}

function renderAssess(value) {
  const { verdict, ordering, video, bytesPerSecond, display } = value;
  const fits = verdict === VERDICT.FITS;
  const equal = ordering === 0;
  const title = fits ? (equal ? "仮定上、収まります（必要量と上限が同じ）" : "仮定上、収まります")
                     : "仮定上、超過します";
  const [colorName, sampleFormula] = COLOR_NAMES[video.colorFormat];
  return [
    el("div", { class: `verdict ${fits ? "fits" : "exceeds"}`, role: "status" },
      el("strong", {}, title),
      el("p", {}, `利用率 ${decimal(display.utilizationPercent)}%、余裕率 ${decimal(display.headroomPercent)}%`),
      el("p", {}, `必要 ${decimal(display.required.mb)} MB/s、利用可能 ${decimal(display.usable.mb)} MB/s`)),
    el("p", { class: "note" }, "表は表示用に丸めた値です。判定には下の「正確な値」を使います。"),
    rateTable(value),

    el("h3", {}, "1フレームのサイズ"),
    definitions([
      ["理想", `${ratio(video.idealBytesPerFrame)} B（${integer(video.idealBitsPerFrame)} bit）`],
      ["最小バイト数（切り上げ）", `${integer(video.minimumBytesPerFrame)} B`],
      ["実格納サイズ", video.hasActual ? `${integer(video.actualBytesPerFrame)} B` : "未指定"],
      ["判定に使うサイズ",
        `${integer(video.comparisonBytesPerFrame)} B（${video.hasActual ? "実格納サイズ" : "最小バイト数"}）`],
      ["理想との差", `${ratio(video.comparisonMinusIdeal)} B`],
    ]),

    el("h3", {}, "正確な値（B/s）"),
    definitions([
      ["理想", ratio(bytesPerSecond.ideal)],
      ["必要", ratio(bytesPerSecond.required)],
      ["理論上限", ratio(bytesPerSecond.theoretical)],
      ["利用可能", ratio(bytesPerSecond.usable)],
    ]),

    el("h3", {}, "計算の根拠"),
    basis([
      `サンプル数（${colorName}）= ${sampleFormula} = ${integer(video.samplesPerFrame)} /frame`,
      `理想サイズ = サンプル数 × ${video.bitDepth} bit ÷ 8`,
      `必要 = 判定に使うサイズ × ${ratio(video.fps)} fps × ${integer(video.streams)} 本`,
      ...linkBasis(value),
      "利用率と余裕率は利用可能な帯域を100%とした値です。判定は丸める前の値で行うため、表示が 100.000% でも超過になることがあります。",
    ]),
  ];
}

function renderUartTime(value) {
  return [
    el("div", { class: "verdict fits", role: "status" },
      el("strong", {}, `推定 ${ms(value.display.estimatedMs)} ms`),
      el("p", {}, `理論値 ${ms(value.display.theoreticalMs)} ms（効率 100% の場合）`)),
    el("h3", {}, "計算の根拠"),
    basis([
      `1バイトあたり ${value.frameBits} bit（スタート・データ・パリティ・ストップの合計）`,
      `理論値 = ${integer(value.byteCount)} byte × ${value.frameBits} bit ÷ ボーレート = ${ratio(value.theoreticalSeconds)} 秒`,
      `推定 = 理論値 ÷ 効率 ${basisPoints(value.efficiencyBp)} = ${ratio(value.estimatedSeconds)} 秒`,
      "同期・待ち時間・フロー制御は含みません。",
    ]),
  ];
}

// ---- 帯域の判定 ----

const assessForm = $("assess");
const selectedKind = () => Number(new FormData(assessForm).get("kind"));

const VIDEO_PARSERS = {
  width: parseInteger,
  height: parseInteger,
  fps: parseFps,
  streams: parseInteger,
  color: choice(...Object.values(COLOR)),
  depth: choice(8, 10, 12, 16),
  actual: parseOptionalInteger,
  kind: choice(...Object.values(LINK)),
};
const LINK_PARSERS = {
  [LINK.PCIE]: { generation: choice(1, 2, 3), lanes: choice(1, 2, 4, 8, 16) },
  [LINK.ETHERNET]: { mac: parseInteger },
  [LINK.UART]: { baud: parseInteger, parity: choice(...PARITIES), stop: choice(1, 2) },
};

setUpForm({
  form: assessForm,
  result: $("assess-result"),
  placeholder: "「計算する」を押すと、判定と根拠をここに表示します。",
  parsers: () => ({
    ...VIDEO_PARSERS,
    ...LINK_PARSERS[selectedKind()],
    efficiency: parsePercentToBp,
  }),
  fieldIds: {
    1: "width", 2: "height", 3: "fps", 4: "fps", 5: "depth", 6: "color", 7: "streams", 8: "actual",
    9: "kind", 10: "generation", 11: "lanes", 12: "mac", 13: "baud", 15: "parity", 16: "stop",
    17: "efficiency",
  },
  run: (e, v) => e.assess({
    video: {
      width: v.width, height: v.height, fpsNumerator: v.fps.numerator,
      fpsDenominator: v.fps.denominator, bitDepth: v.depth, colorFormat: v.color,
      streams: v.streams, actualBytesPerFrame: v.actual,
    },
    link: {
      kind: v.kind, generation: v.generation, lanes: v.lanes, macRate: v.mac, baud: v.baud,
      dataBits: 8, parity: v.parity, stopBits: v.stop,
    },
    efficiencyBp: v.efficiency,
  }),
  render: renderAssess,
});

function syncKind() {
  const kind = String(selectedKind());
  for (const panel of assessForm.querySelectorAll("[data-kind]")) {
    panel.hidden = panel.dataset.kind !== kind;
  }
}
assessForm.addEventListener("change", syncKind);
assessForm.addEventListener("reset", () => setTimeout(syncKind));
syncKind();

// ---- UART の転送時間 ----

setUpForm({
  form: $("uart"),
  result: $("uart-result"),
  placeholder: "「計算する」を押すと、転送時間をここに表示します。",
  parsers: () => ({
    "u-baud": parseInteger,
    "u-count": parseInteger,
    "u-parity": choice(...PARITIES),
    "u-stop": choice(1, 2),
    "u-efficiency": parsePercentToBp,
  }),
  fieldIds: { 13: "u-baud", 15: "u-parity", 16: "u-stop", 17: "u-efficiency", 18: "u-count" },
  run: (e, v) => e.uartTime({
    baud: v["u-baud"], dataBits: 8, parity: v["u-parity"], stopBits: v["u-stop"],
    byteCount: v["u-count"], efficiencyBp: v["u-efficiency"],
  }),
  render: renderUartTime,
});

// ---- 計算エンジンの読み込み ----

try {
  const { default: createModule } = await import("./lbc-web.mjs");
  engine = createEngine(await createModule());
  $("engine").hidden = true;
  for (const button of document.querySelectorAll('button[type="submit"]')) button.disabled = false;
} catch (error) {
  console.error(error);
  engineFailed(
    "計算エンジン（WebAssembly）を読み込めなかったため、計算できません。ローカルHTTPサーバーから開いているか、lbc-web.mjs と lbc-web.wasm があるかを確認してください。");
}
