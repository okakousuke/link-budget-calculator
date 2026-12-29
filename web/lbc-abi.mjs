// C ABI v1（include/lbc/c_abi.h）の呼出し。バイト列との変換だけを行い、計算・判定はしない。
// Node とブラウザで共用する。64bit整数は BigInt のまま返し、Number へ変換しない。

export const ABI_VERSION = 1;
export const SIZE = { ASSESS_INPUT: 144, ASSESS_OUTPUT: 456, UART_INPUT: 56, UART_OUTPUT: 104 };

export const HEADER = {
  ABI_VERSION: 0, STRUCT_SIZE: 4, ERROR_CODE: 8, ERROR_FIELD: 12, VERDICT: 16, ORDERING: 20,
  ERROR_VALUE: 24,
};
export const ASSESS_IN = {
  ABI_VERSION: 0, STRUCT_SIZE: 4, COLOR_FORMAT: 8, LINK_KIND: 12, HAS_ACTUAL: 16, UART_PARITY: 20,
  RESERVED0: 24, RESERVED1: 28, WIDTH: 32, HEIGHT: 40, FPS_NUMERATOR: 48, FPS_DENOMINATOR: 56,
  BIT_DEPTH: 64, STREAMS: 72, ACTUAL_BYTES_PER_FRAME: 80, PCIE_GENERATION: 88, PCIE_LANES: 96,
  ETHERNET_MAC_RATE: 104, UART_BAUD: 112, UART_DATA_BITS: 120, UART_STOP_BITS: 128,
  EFFICIENCY_BP: 136,
};
export const ASSESS_OUT = {
  WIDTH: 32, HEIGHT: 40, BIT_DEPTH: 48, STREAMS: 56, COLOR_FORMAT: 64, HAS_ACTUAL: 68, FPS: 72,
  SAMPLES_PER_FRAME: 88, IDEAL_BITS_PER_FRAME: 96, IDEAL_BYTES_PER_FRAME: 104,
  MINIMUM_BYTES_PER_FRAME: 120, ACTUAL_BYTES_PER_FRAME: 128, COMPARISON_BYTES_PER_FRAME: 136,
  COMPARISON_MINUS_IDEAL: 144, IDEAL_BYTES_PER_SECOND: 160, REQUIRED_BYTES_PER_SECOND: 176,
  LINK_KIND: 192, UART_PARITY: 196, PCIE_GENERATION: 200, PCIE_LANES: 208,
  PCIE_TRANSFERS_PER_SECOND: 216, PCIE_ENCODING_EFFICIENCY: 224, ETHERNET_MAC_RATE: 240,
  UART_BAUD: 248, UART_FRAME_BITS: 256, UART_STOP_BITS: 264, THEORETICAL_BYTES_PER_SECOND: 272,
  EFFICIENCY_BP: 288, USABLE_BYTES_PER_SECOND: 296, UTILIZATION_PERCENT: 312,
  HEADROOM_PERCENT: 320, DISPLAY_IDEAL: 328, DISPLAY_REQUIRED: 360, DISPLAY_THEORETICAL: 392,
  DISPLAY_USABLE: 424,
};
export const UART_IN = {
  ABI_VERSION: 0, STRUCT_SIZE: 4, PARITY: 8, RESERVED0: 12, BAUD: 16, DATA_BITS: 24, STOP_BITS: 32,
  BYTE_COUNT: 40, EFFICIENCY_BP: 48,
};
export const UART_OUT = {
  BYTE_COUNT: 32, FRAME_BITS: 40, EFFICIENCY_BP: 48, THEORETICAL_SECONDS: 56, ESTIMATED_SECONDS: 72,
  THEORETICAL_MS: 88, ESTIMATED_MS: 96,
};

export const COLOR = { RGB444: 1, YUV422: 2, YUV420: 3 };
export const LINK = { PCIE: 1, ETHERNET: 2, UART: 3 };
export const PARITY = { NONE: 0, EVEN: 1, ODD: 2 };
export const VERDICT = { NONE: 0, FITS: 1, EXCEEDS: 2 };

/** 境界の前提が崩れたとき（計算エラーではない）。画面では結果を出さず、再読み込みを促す。 */
export class AbiError extends Error {
  constructor(message) {
    super(message);
    this.name = "AbiError";
  }
}

// DataView.setUint32 は範囲外や文字列を黙って丸めるので、書く前に拒否する。
function putU32(view, offset, value, name) {
  if (typeof value !== "number" || !Number.isInteger(value) || value < 0 || value > 0xffffffff) {
    throw new AbiError(`${name}: u32 の範囲の整数ではありません`);
  }
  view.setUint32(offset, value, true);
}

// NaN や範囲外の数値は計算核が拒否する。ここでは型だけを見て、文字列等の暗黙変換を防ぐ。
function putF64(view, offset, value, name) {
  if (typeof value !== "number") {
    throw new AbiError(`${name}: 数値ではありません`);
  }
  view.setFloat64(offset, value, true);
}

/** 選択していない伝送方式の値は渡さず 0 とする。actualBytesPerFrame は未指定なら null。 */
export function encodeAssess({ video, link, efficiencyBp }) {
  const bytes = new Uint8Array(SIZE.ASSESS_INPUT);
  const view = new DataView(bytes.buffer);
  const at = ASSESS_IN;
  putU32(view, at.ABI_VERSION, ABI_VERSION, "abi_version");
  putU32(view, at.STRUCT_SIZE, SIZE.ASSESS_INPUT, "struct_size");
  putU32(view, at.COLOR_FORMAT, video.colorFormat, "colorFormat");
  putU32(view, at.LINK_KIND, link.kind, "link.kind");
  putF64(view, at.WIDTH, video.width, "width");
  putF64(view, at.HEIGHT, video.height, "height");
  putF64(view, at.FPS_NUMERATOR, video.fpsNumerator, "fpsNumerator");
  putF64(view, at.FPS_DENOMINATOR, video.fpsDenominator, "fpsDenominator");
  putF64(view, at.BIT_DEPTH, video.bitDepth, "bitDepth");
  putF64(view, at.STREAMS, video.streams, "streams");
  if (video.actualBytesPerFrame !== null) {
    putU32(view, at.HAS_ACTUAL, 1, "has_actual");
    putF64(view, at.ACTUAL_BYTES_PER_FRAME, video.actualBytesPerFrame, "actualBytesPerFrame");
  }
  if (link.kind === LINK.PCIE) {
    putF64(view, at.PCIE_GENERATION, link.generation, "generation");
    putF64(view, at.PCIE_LANES, link.lanes, "lanes");
  } else if (link.kind === LINK.ETHERNET) {
    putF64(view, at.ETHERNET_MAC_RATE, link.macRate, "macRate");
  } else if (link.kind === LINK.UART) {
    putU32(view, at.UART_PARITY, link.parity, "parity");
    putF64(view, at.UART_BAUD, link.baud, "baud");
    putF64(view, at.UART_DATA_BITS, link.dataBits, "dataBits");
    putF64(view, at.UART_STOP_BITS, link.stopBits, "stopBits");
  }
  putF64(view, at.EFFICIENCY_BP, efficiencyBp, "efficiencyBp");
  return bytes;
}

export function encodeUartTime({ baud, dataBits, parity, stopBits, byteCount, efficiencyBp }) {
  const bytes = new Uint8Array(SIZE.UART_INPUT);
  const view = new DataView(bytes.buffer);
  const at = UART_IN;
  putU32(view, at.ABI_VERSION, ABI_VERSION, "abi_version");
  putU32(view, at.STRUCT_SIZE, SIZE.UART_INPUT, "struct_size");
  putU32(view, at.PARITY, parity, "parity");
  putF64(view, at.BAUD, baud, "baud");
  putF64(view, at.DATA_BITS, dataBits, "dataBits");
  putF64(view, at.STOP_BITS, stopBits, "stopBits");
  putF64(view, at.BYTE_COUNT, byteCount, "byteCount");
  putF64(view, at.EFFICIENCY_BP, efficiencyBp, "efficiencyBp");
  return bytes;
}

const reader = (bytes) => {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const u64 = (at) => view.getBigUint64(at, true);
  const f64 = (at) => view.getFloat64(at, true);
  return {
    u32: (at) => view.getUint32(at, true),
    i32: (at) => view.getInt32(at, true),
    u64,
    f64,
    ratio: (at) => ({ numerator: u64(at), denominator: u64(at + 8) }),
    rates: (at) => ({ bits: f64(at), mb: f64(at + 8), gb: f64(at + 16), mib: f64(at + 24) }),
  };
};

function decodeAssess(bytes) {
  const r = reader(bytes);
  const at = ASSESS_OUT;
  return {
    verdict: r.u32(HEADER.VERDICT),
    ordering: r.i32(HEADER.ORDERING),
    video: {
      width: r.u64(at.WIDTH),
      height: r.u64(at.HEIGHT),
      bitDepth: r.u64(at.BIT_DEPTH),
      streams: r.u64(at.STREAMS),
      colorFormat: r.u32(at.COLOR_FORMAT),
      hasActual: r.u32(at.HAS_ACTUAL) === 1,
      fps: r.ratio(at.FPS),
      samplesPerFrame: r.u64(at.SAMPLES_PER_FRAME),
      idealBitsPerFrame: r.u64(at.IDEAL_BITS_PER_FRAME),
      idealBytesPerFrame: r.ratio(at.IDEAL_BYTES_PER_FRAME),
      minimumBytesPerFrame: r.u64(at.MINIMUM_BYTES_PER_FRAME),
      actualBytesPerFrame: r.u64(at.ACTUAL_BYTES_PER_FRAME),
      comparisonBytesPerFrame: r.u64(at.COMPARISON_BYTES_PER_FRAME),
      comparisonMinusIdeal: r.ratio(at.COMPARISON_MINUS_IDEAL),
    },
    link: {
      kind: r.u32(at.LINK_KIND),
      parity: r.u32(at.UART_PARITY),
      generation: r.u64(at.PCIE_GENERATION),
      lanes: r.u64(at.PCIE_LANES),
      transfersPerSecond: r.u64(at.PCIE_TRANSFERS_PER_SECOND),
      encodingEfficiency: r.ratio(at.PCIE_ENCODING_EFFICIENCY),
      macRate: r.u64(at.ETHERNET_MAC_RATE),
      baud: r.u64(at.UART_BAUD),
      frameBits: r.u64(at.UART_FRAME_BITS),
      stopBits: r.u64(at.UART_STOP_BITS),
    },
    efficiencyBp: r.u64(at.EFFICIENCY_BP),
    bytesPerSecond: {
      ideal: r.ratio(at.IDEAL_BYTES_PER_SECOND),
      required: r.ratio(at.REQUIRED_BYTES_PER_SECOND),
      theoretical: r.ratio(at.THEORETICAL_BYTES_PER_SECOND),
      usable: r.ratio(at.USABLE_BYTES_PER_SECOND),
    },
    // ここから下は表示専用の f64。判定には使わない。
    display: {
      utilizationPercent: r.f64(at.UTILIZATION_PERCENT),
      headroomPercent: r.f64(at.HEADROOM_PERCENT),
      ideal: r.rates(at.DISPLAY_IDEAL),
      required: r.rates(at.DISPLAY_REQUIRED),
      theoretical: r.rates(at.DISPLAY_THEORETICAL),
      usable: r.rates(at.DISPLAY_USABLE),
    },
  };
}

function decodeUartTime(bytes) {
  const r = reader(bytes);
  const at = UART_OUT;
  return {
    byteCount: r.u64(at.BYTE_COUNT),
    frameBits: r.u64(at.FRAME_BITS),
    efficiencyBp: r.u64(at.EFFICIENCY_BP),
    theoreticalSeconds: r.ratio(at.THEORETICAL_SECONDS),
    estimatedSeconds: r.ratio(at.ESTIMATED_SECONDS),
    display: { theoreticalMs: r.f64(at.THEORETICAL_MS), estimatedMs: r.f64(at.ESTIMATED_MS) },
  };
}

/** Emscripten モジュールを包む。版・サイズが合わなければ使わせない。 */
export function createEngine(module) {
  const expected = [
    ["_lbc_abi_version", ABI_VERSION],
    ["_lbc_sizeof_assess_input", SIZE.ASSESS_INPUT],
    ["_lbc_sizeof_assess_output", SIZE.ASSESS_OUTPUT],
    ["_lbc_sizeof_uart_input", SIZE.UART_INPUT],
    ["_lbc_sizeof_uart_output", SIZE.UART_OUTPUT],
  ];
  for (const [name, value] of expected) {
    if (module[name]() !== value) {
      throw new AbiError(`${name}: 計算エンジンと画面の版が一致しません`);
    }
  }

  function allocate(size) {
    const address = module._malloc(size) >>> 0;
    if (address === 0) {
      throw new AbiError("計算用メモリを確保できません");
    }
    if (address + size > module.HEAPU8.byteLength) {
      module._free(address);
      throw new AbiError("計算用メモリが範囲外です");
    }
    return address;
  }

  // 1呼出しごとに確保・解放し、結果は複製して返す（以前の結果を参照させない）。
  function invoke(name, input, outputSize) {
    let inputAt = 0;
    let outputAt = 0;
    try {
      inputAt = allocate(input.byteLength);
      outputAt = allocate(outputSize);
      module.HEAPU8.set(input, inputAt);
      module.HEAPU8.fill(0, outputAt, outputAt + outputSize);
      const code = module[name](inputAt, input.byteLength, outputAt, outputSize) >>> 0;
      return { code, bytes: module.HEAPU8.slice(outputAt, outputAt + outputSize) };
    } finally {
      if (outputAt !== 0) module._free(outputAt);
      if (inputAt !== 0) module._free(inputAt);
    }
  }

  function call(name, input, outputSize, decode) {
    const { code, bytes } = invoke(name, input, outputSize);
    if (code > 3) {
      throw new AbiError(`境界エラー ${code}`);
    }
    const r = reader(bytes);
    if (r.u32(HEADER.ABI_VERSION) !== ABI_VERSION || r.u32(HEADER.STRUCT_SIZE) !== outputSize ||
        r.u32(HEADER.ERROR_CODE) !== code) {
      throw new AbiError("計算エンジンの応答が契約と一致しません");
    }
    if (code !== 0) {
      return {
        ok: false,
        error: { code, field: r.u32(HEADER.ERROR_FIELD), value: r.f64(HEADER.ERROR_VALUE) },
      };
    }
    return { ok: true, value: decode(bytes) };
  }

  return {
    assess: (input) =>
      call("_lbc_assess", encodeAssess(input), SIZE.ASSESS_OUTPUT, decodeAssess),
    uartTime: (input) =>
      call("_lbc_uart_time", encodeUartTime(input), SIZE.UART_OUTPUT, decodeUartTime),
  };
}
