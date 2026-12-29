// 表示用の文字列化のみ。正確な値は BigInt の十進文字列で出し、割り算や単位換算はしない。

const group = (digits) => digits.replace(/\B(?=([0-9]{3})+$)/g, ",");

export const integer = (value) => group(value.toString());

/** 約分済みの有理数。整数ならそのまま、そうでなければ「分子/分母」。 */
export const ratio = ({ numerator, denominator }) =>
  denominator === 1n ? integer(numerator) : `${integer(numerator)}/${integer(denominator)}`;

/** basis point（1/100 %）を小数点の位置だけ変えて表す。 */
export function basisPoints(value) {
  const digits = value.toString().padStart(3, "0");
  return `${digits.slice(0, -2)}.${digits.slice(-2)}%`;
}

const fixed3 = new Intl.NumberFormat("ja-JP", {
  minimumFractionDigits: 3,
  maximumFractionDigits: 3,
});
const small = new Intl.NumberFormat("ja-JP", { maximumSignificantDigits: 4 });
const milliseconds = new Intl.NumberFormat("ja-JP", {
  minimumFractionDigits: 3,
  maximumFractionDigits: 6,
});

const upTo3 = new Intl.NumberFormat("ja-JP", { maximumFractionDigits: 3 });

// 小さい値は 0.000 と見誤らないよう有効4桁にする。
const orSmall = (format) => (value) =>
  value !== 0 && Math.abs(value) < 0.1 ? small.format(value) : format.format(value);

export const decimal = orSmall(fixed3);
/** 桁数の多い bit/s 用。端数がなければ小数点以下を出さない。 */
export const bits = orSmall(upTo3);
export const ms = orSmall(milliseconds);
