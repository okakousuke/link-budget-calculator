// 照合用の入力バイト列。画面側の符号化は使わず、設計のオフセットへ直接書く。

export function assessBytes(c = {}) {
  const v = {
    version: 1, size: 144, color: 1, link: 1, hasActual: 0, parity: 0, reserved0: 0, reserved1: 0,
    width: 1920, height: 1080, num: 30, den: 1, depth: 8, streams: 1, actual: 0, gen: 2, lanes: 1,
    mac: 1e9, baud: 9600, data: 8, stop: 1, bp: 8000, ...c,
  };
  const bytes = new Uint8Array(144);
  const view = new DataView(bytes.buffer);
  [v.version, v.size, v.color, v.link, v.hasActual, v.parity, v.reserved0, v.reserved1]
    .forEach((x, i) => view.setUint32(4 * i, x, true));
  [v.width, v.height, v.num, v.den, v.depth, v.streams, v.actual, v.gen, v.lanes, v.mac, v.baud,
    v.data, v.stop, v.bp].forEach((x, i) => view.setFloat64(32 + 8 * i, x, true));
  return bytes;
}

export function uartBytes(c = {}) {
  const v = {
    version: 1, size: 56, parity: 0, reserved0: 0, baud: 9600, data: 8, stop: 1, count: 100,
    bp: 10000, ...c,
  };
  const bytes = new Uint8Array(56);
  const view = new DataView(bytes.buffer);
  [v.version, v.size, v.parity, v.reserved0].forEach((x, i) => view.setUint32(4 * i, x, true));
  [v.baud, v.data, v.stop, v.count, v.bp].forEach((x, i) => view.setFloat64(16 + 8 * i, x, true));
  return bytes;
}

const SPECIAL = [
  NaN, Infinity, -Infinity, 0, -0, -1, 0.5, 1.5, 3, 5e-324, 1 - 2 ** -53, 4294967295, 4294967296,
  2 ** 53, 1e300, Number.MAX_VALUE,
];
const ENUMS = [0, 1, 2, 3, 4, 0x80000000, 0xffffffff];

// 再現できる疑似乱数（mulberry32）。
function random(seed) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

/** 種別バイト付きの全レコードを連結して返す。 */
export function buildVectors() {
  const records = [];
  const assess = (c) => records.push([0x41, assessBytes(c)]);
  const uart = (c) => records.push([0x55, uartBytes(c)]);

  // 既存の受入値、等値と±1B/frame、29.97 と 30000/1001
  for (const actual of [3999999, 4000000, 4000001]) {
    assess({ num: 100, color: 3, hasActual: 1, actual });
  }
  for (const [num, den] of [[2997, 100], [30000, 1001]]) {
    assess({ num, den, link: 2, mac: 1491499008, bp: 10000 });
  }

  // 入力の組合せ
  const links = [
    { link: 1, gen: 1, lanes: 1 }, { link: 1, gen: 3, lanes: 1 }, { link: 1, gen: 3, lanes: 16 },
    { link: 2, mac: 1 }, { link: 2, mac: 1e9 }, { link: 2, mac: 1.6e12 },
    { link: 3, baud: 9600 }, { link: 3, baud: 1e8, parity: 2, stop: 2 },
  ];
  for (const color of [1, 2, 3])
    for (const depth of [8, 10, 12, 16])
      for (const [width, height] of [[2, 2], [1, 1], [1366, 768], [1920, 1080], [32768, 32768]])
        for (const [num, den] of [[1, 1], [2997, 100], [30000, 1001], [1000999, 1001]])
          for (const streams of [1, 3, 1024])
            for (const link of links)
              for (const bp of [1, 7999, 10000])
                for (const actual of [null, 8589934591])
                  assess({
                    color, depth, width, height, num, den, streams, bp, ...link,
                    hasActual: actual === null ? 0 : 1, actual: actual ?? 0,
                  });
  for (const baud of [1, 9600, 115200, 99999999, 1e8])
    for (const parity of [0, 1, 2])
      for (const stop of [1, 2])
        for (const count of [1, 100, 2 ** 33 - 1, 2 ** 33])
          for (const bp of [1, 3333, 10000]) uart({ baud, parity, stop, count, bp });

  // 異常値：全 f64 項目 × 全方式、列挙、版・サイズ・予約・フラグ
  const items = ["width", "height", "num", "den", "depth", "streams", "actual", "gen", "lanes",
    "mac", "baud", "data", "stop", "bp"];
  for (const link of [1, 2, 3]) {
    for (const x of SPECIAL)
      for (const item of items) assess({ link, hasActual: item === "actual" ? 1 : 0, [item]: x });
    for (const e of ENUMS) {
      assess({ link, color: e });
      assess({ link, parity: e });
    }
    for (const lanes of [2, 3, 4, 8, 12, 16, 32]) assess({ link, lanes });
  }
  for (const link of ENUMS) assess({ link });
  for (const x of SPECIAL)
    for (const item of ["baud", "data", "stop", "count", "bp"]) uart({ [item]: x });
  for (const parity of ENUMS) uart({ parity });
  for (const bad of [{ version: 0 }, { version: 2 }, { size: 0 }, { size: 0xffffffff }, { reserved0: 1 }]) {
    assess(bad);
    uart(bad);
  }
  for (const bad of [{ size: 143 }, { size: 145 }, { reserved1: 1 }, { hasActual: 2 },
    { hasActual: 0xffffffff }]) assess(bad);

  // 判定の境目を多く含む乱数
  const next = random(20261227);
  const int = (low, high) => low + Math.floor(next() * (high - low + 1));
  const pick = (list) => list[int(0, list.length - 1)];
  for (let n = 0; n < 4000; n++) {
    const color = int(1, 3);
    const width = 2 * int(1, 16384);
    const height = 2 * int(1, 16384);
    const depth = pick([8, 10, 12, 16]);
    const den = pick([1, 100, 1001, int(1, 1001)]);
    const num = int(1, 1000 * den);
    const minimum = Math.ceil((width * height * [3, 2, 1.5][color - 1] * depth) / 8);
    const hasActual = int(0, 1);
    const actual = Math.min(minimum + int(-1, 5000), 2 ** 33);
    // 必要帯域のすぐ近くの線速にして、等値付近の判定を通す。
    const nearRate = Math.round(((hasActual ? actual : minimum) * num * 8) / den) + int(-1, 1);
    assess({
      color, width, height, depth, num, den, hasActual, actual, link: pick([1, 2, 2, 3]),
      gen: int(1, 3), lanes: pick([1, 2, 4, 8, 16]), mac: nearRate, baud: int(1, 1e8),
      parity: int(0, 2), stop: int(1, 2), bp: pick([10000, 10000, int(1, 10000)]),
    });
  }

  const total = records.reduce((sum, [, bytes]) => sum + 1 + bytes.length, 0);
  const all = new Uint8Array(total);
  let at = 0;
  for (const [kind, bytes] of records) {
    all[at] = kind;
    all.set(bytes, at + 1);
    at += 1 + bytes.length;
  }
  return all;
}
