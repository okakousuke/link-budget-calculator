// 入力文字列の字句検査。書式だけを見て、範囲・偶数などの妥当性は計算核（C++）に任せる。
// 整数は 2^53 を超えると Number で丸まるが、全項目の上限が 2^53 未満なので計算核が必ず拒否する。

const good = (value) => ({ ok: true, value });
const bad = (message) => ({ ok: false, message });

const DIGITS = /^[0-9]+$/;
const DECIMAL = /^([0-9]+)\.([0-9]+)$/;
const FRACTION = /^([0-9]+)\/([0-9]+)$/;

function explain(text, allowed) {
  if (text === "") return "入力してください（空欄は0として扱いません）。";
  if (/\s/.test(text)) return "空白を含めずに入力してください。";
  if (/[０-９．／，＋－]/.test(text)) return "半角で入力してください。";
  if (/^[+\-−]/.test(text)) return "符号を付けずに入力してください。";
  if (/^0[xXbBoO]/.test(text)) return "10進数で入力してください（16進数などは使えません）。";
  if (/^[0-9.]+[eE][+-]?[0-9]*$/.test(text)) return "指数表記は使えません。桁を省かずに入力してください。";
  if (/^[0-9,.]*,[0-9,.]*$/.test(text)) return "桁区切りのカンマを付けずに入力してください。";
  return `${allowed}で入力してください。`;
}

export function parseInteger(text) {
  if (DIGITS.test(text)) return good(Number(text));
  return bad(DECIMAL.test(text) ? "小数は使えません。整数で入力してください。"
                                : explain(text, "半角の整数"));
}

/** 空欄は「未指定」（null）。0 は指定された値として計算核へ渡す。 */
export function parseOptionalInteger(text) {
  return text === "" ? good(null) : parseInteger(text);
}

// 小数を「末尾0を除いた桁」で 整数/10^n に直す。浮動小数を経由しない。
function parseDecimal(text, maxDigits) {
  if (DIGITS.test(text)) return { digits: text, places: 0 };
  const match = DECIMAL.exec(text);
  if (!match) return null;
  const fraction = match[2].replace(/0+$/, "");
  return fraction.length > maxDigits ? "too-long"
                                     : { digits: match[1] + fraction, places: fraction.length };
}

/** 整数・小数（3桁まで）・分数。29.97 は 2997/100、30000/1001 はそのまま別の値として扱う。 */
export function parseFps(text) {
  const fraction = FRACTION.exec(text);
  if (fraction) {
    return good({ numerator: Number(fraction[1]), denominator: Number(fraction[2]) });
  }
  const decimal = parseDecimal(text, 3);
  if (decimal === "too-long") {
    return bad("小数は3桁までです。正確に指定するには 30000/1001 のような分数を使ってください。");
  }
  if (decimal === null) {
    return bad(explain(text, "半角の整数・小数・分数（例：60、29.97、30000/1001）"));
  }
  return good({ numerator: Number(decimal.digits), denominator: 10 ** decimal.places });
}

/** 百分率を 0.01% 単位の整数（basis point）に直す。 */
export function parsePercentToBp(text) {
  const decimal = parseDecimal(text, 2);
  if (decimal === "too-long") return bad("0.01% 単位で入力してください（小数は2桁まで）。");
  if (decimal === null) return bad(explain(text, "半角の数値（例：80、97.5）"));
  return good(Number(decimal.digits + "0".repeat(2 - decimal.places)));
}

/** 選択肢。画面が書き換えられていても、用意した値以外は渡さない。 */
export function parseChoice(text, allowed) {
  const index = allowed.map(String).indexOf(text);
  return index >= 0 ? good(allowed[index]) : bad("一覧から選んでください。");
}
