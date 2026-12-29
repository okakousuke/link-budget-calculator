基本設計草案 v0.1 / 2026-12-27。C++ネイティブ先行、WASM後続。実装・試験未実施。

## 構成図
```mermaid
flowchart LR
  T[C++ native tests] --> C[C++ pure calculation core]
  U[Browser HTML/CSS/JS] --> W[WebAssembly bridge: future]
  W --> C
  C --> R[Explicit result and validation]
```

## モジュール構成
| モジュール | 責務 |
|---|---|
| core/video | 理想payloadと実サイズ、fps/stream数、妥当性検証 |
| core/link | PCIe、Ethernet線速、UARTフレームの理論上限 |
| core/compare | 仮定付き効率、利用率・余裕率 |
| core/types | 型、単位、エラー種別 |
| tests | 手計算、境界、エラー、単位、一致性 |
| wasm/bridge（後続） | 安定C ABI、入力/結果の型変換 |
| web/（後続） | 入力・結果・前提の表示。独自計算なし |

## 計算モデル
- 理想サンプル数は画素数×3（RGB/4:4:4）、×2（4:2:2）、×1.5（4:2:0）。4:2:2は幅偶数、4:2:0は幅高さ偶数を必須。実際の格納形式とは別。
- 理想bits/frame = samples×bit depth、ceil(bits/8) を理想の最小バイト数とする。実bytes/frame指定はこの最小値以上。配列単位のパッキングやアライメント・strideは実サイズ入力で表現（理想値を物理サイズと混同しない）。
- 必要B/s = bytes/frame×fps×stream数。fpsは小数対応、計算中の型/丸めを明示。
- PCIe Gen1/Gen2/Gen3の片方向GT/sは2.5/5/8、符号化効率8/10、8/10、128/130。符号化後B/s=GT/s×10^9×効率×レーン数÷8。TLP等の要因は別のユーザー効率η。
- Ethernetは線速bit/s÷8（Ethernet物理符号化を重ねて差し引かない）、ηを掛けて仮定値。ヘッダ、IFG、MTU等は自動推測しない。
- UARTの8データbitの場合、1 start+8 data+parity(0/1)+stop(1/2)、B/s=baud/総bit、送信時間=byte数×総bit/baud。同期・待ち・フロー制御を除く。
- usable B/s=理論B/s×η。utilization=必要/usable×100%、headroom=(usable-必要)/usable×100%。ηが100%でも実性能保証なし。すべて片方向、単位はSI。
- 値の上限（暫定）：width/height≤32768、fps≤1000、streams≤1024、bit depth 8/10/12/16、PCIeレーン1/2/4/8/16、baud/線速は正の有限かつ計算可能な範囲。上限超過と乗算のオーバーフローを明示エラー。比較は丸め前、表示丸めと判定許容誤差を別定義。

## エラー・UI
| 種別 | 表示 |
|---|---|
| 不正・範囲外 | 項目名と理由、計算結果なし |
| 未対応 | 未対応として案内 |
| 容量超過 | 赤表示、必要・利用可能・余裕率を併記 |
| 等値・収まる | 判定は仮定上のみ、実測ではない |

初期UI案：入力→必要量→リンク上限→利用率。薄いHTML/CSS/JavaScript。数式・根拠・色形式・実格納サイズの差を常時確認できる。SDK未確認なので実装後段。

## 受入と開発順
1. 要件FR01〜12、AC01〜11の入力/期待値を設計照合。C++17+、CMake、CTest。テストは自前、依存を増やさない。
2. ネイティブ計算核、テスト→独立再計算、異常条件、オーバーフロー/浮動小数を確認。
3. WebAssembly SDK確認/導入判断→同一計算核をC ABIで統合。ABIは固定幅整数・有限値・エラーコード、C++例外を境界外に出さない。
4. 実ブラウザでネイティブ一致、入力エラー、操作性。静的ローカルのみ。
5. README、設計・手計算根拠、既存Qiitaリンクを整備。GitHubや公開は別途判断。

## 根拠・未検証
[PCI-SIG FAQ（Gen1–3）](https://pcisig.com/faq?field_category_value%5B%5D=pci_express_3.0)、[Microchip UART frame](https://developerhelp.microchip.com/xwiki/bin/view/products/mcu-mpu/32bit-mcu/ap-exercises/lab7/step1/)を参照。Windows g++/CMake/Ninja/Nodeあり、emcc/em++はPATH未検出。性能・実機・ブラウザ・SDK導入未検証。

## v0.2 数値契約（2026-12-27 設計レビュー反映）
この追記はv0.1の未定義・曖昧な箇所を具体化し、優先する。
1. fps＝正の有理数 uint32分子/分母、分母≤1001かつfps≤1000。効率は整数bp 1〜10000、Ethernetは公称MAC rate uint64 bit/s≤1.6e12、UART baud uint32≤1e8。寸法/streams/bit数上限は要件v0.2に従う。実B/frame≤2^33。演算途中の乗算・加算を検査し、可能ならgcdで先に約分する。符号なしへの入力変換前に負値・範囲・NaN/Infを検証。
2. 理想bits/frameは整数、4:2:0サンプル数はw×h×3/2の厳密整数。理想B/frameはbits/8という有理数、理想B/sも有理数。別の最小バイト格納ceil(bits/8)を返す。容量比較は明示実B/frameがあればその値、なければceilによる最小バイト格納を使用。行/面アライメントの物理値は推測しない。
3. B/sは整数分子/正の分母の正規化有理数。必要/利用可能の大小は表示のdoubleやepsilonでは決めない。64bit積のオーバーフローを起こさない厳密比較（約分＋安全な多倍長相当比較、またはユークリッド互除法による分数比較）を用いる。非標準__int128に依存しない。表示doubleだけ相対または絶対1e-12許容、最終判定の誤差ゼロ。fast-mathなし。利用率と余裕率の分母はusableと確定し、等値は収まる（余裕0）。表示は3桁目安、判定は丸め前。
4. PCIeはGen1〜3、8b/10b・128b/130b効率、片方向。Ethernetの公称MACレートは物理符号化を再控除しない。UART 8データbit、N/E/O・stop1/2のみ。所要時間は理論時間とユーザー効率ηによる推定を区別。UARTのbyte countは1..2^33、0は無効。ηによる推定は理論時間/η、ハードウェアの保証ではない。
5. Resultにエラーコード・フィールド識別・値を返す。最初のエラーで停止。範囲外/不正はinvalid、未対応形式・Gen・lane・parity・stopはunsupported、演算の上限超過はoverflow。自然なエラー型を使用し、結果なしを0と混同しない。
6. AC01〜07を独立手計算で確認。AC08〜10とv0.2追加テストをネイティブ先行。CMake/CTest、-Wall -Wextra（警告を解消）・fast-mathなし、外部依存なし。WASM/JS境界は後段（JS Numberの整数安全範囲を考慮、64bit値は文字列/BigInt等で検討）。
7. レビュー結果：静的AC01〜07一致、実行未実施。AsanaのClaude側読み取りは許可されず、ここでは再要求・迂回なし。ユーザーが承認済みのC++ネイティブの範囲でのみ次に進む。