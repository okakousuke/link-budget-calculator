# link-budget-calculator

非圧縮映像が、選んだ転送路（PCIe・Ethernet・UART）に「仮定上」収まるかを、根拠の式と一緒に表示する見積もりツールです。
計算は C++17 で書き、同じコードをネイティブと WebAssembly（ブラウザの日本語1画面）で使います。

例：1920×1080・60fps・10bit・4:2:2 を PCIe Gen2 x1（効率80%と仮定）に流す場合

| 1フレームのサイズ | 必要 | 利用可能 | 利用率 | 判定 |
|---|---|---|---|---|
| 5,184,000 B（理想サイズ） | 311.040 MB/s | 400.000 MB/s | 77.760% | 仮定上、収まる |
| 7,000,000 B（余白を含む実格納サイズを入力） | 420.000 MB/s | 400.000 MB/s | 105.000% | 仮定上、超過 |

**結果は理論値と仮定した効率による計算です。実測ではなく、実機の性能や規格への準拠を保証しません。**

## 画面例

冒頭の表の2条件を画面で計算した結果です。表示は理論値と仮定した効率による計算で、実測ではありません。 画像は2026-12-27の既存デモビルドで撮影した表示例です。現行ソースからの再ビルド照合は未実施です。

![映像帯域の見積もり画面。1920×1080・60fps・10bit・4:2:2 を PCIe Gen2 x1、効率80%で計算し、利用率77.760%で「仮定上、収まります」と表示。](docs/images/assessment-fits.png)

![同じ条件で実格納サイズを7,000,000バイトにすると、利用率105.000%で「仮定上、超過します」と表示。](docs/images/assessment-over.png)

## 目的別の入口

| やりたいこと | 読む場所 |
|---|---|
| 画面で計算したい | [画面を動かす](#画面を動かす) |
| C++ の計算だけ試したい | [計算核のビルドとテスト](#計算核のビルドとテスト) |
| 上の例を自分で確かめたい | [docs/reproduction.md](docs/reproduction.md) |
| 考え方を順に学びたい | [docs/qiita-draft.md](docs/qiita-draft.md)（Qiita 記事の下書き・未公開） |
| 要件と設計を知りたい | [要件定義](docs/requirements-definition.md)、[基本設計](docs/basic-design.md)（どちらも v0.2 の節が優先） |

設計書は実装前に書いたもので、「未実施」「future」などの記述は当時の状態です。現在の状態はこの README を見てください。

## 画面を動かす

CMake 3.16 は構成で宣言している最低版であり、3.16での動作実績ではありません。v0.1.0 タグの README には CMake 3.20 以降が必要な `ctest --test-dir` が残っているため、3.16〜3.19 を使う場合はこの main 版の CTest 手順を参照してください。

必要なもの：Git、CMake 3.16 以上、Ninja、Node.js（24 で確認）、Emscripten **7.0.5**（版が違うと構成時に停止します）。

1. Emscripten を用意します。入れていなければ、このリポジトリの外で
   [emsdk](https://github.com/emscripten-core/emsdk) を取得します。

   ```sh
   git clone https://github.com/emscripten-core/emsdk.git
   cd emsdk
   ./emsdk install 7.0.5
   ./emsdk activate 7.0.5
   ```

   Windows PowerShell の場合：

   ```powershell
   git clone https://github.com/emscripten-core/emsdk.git
   cd emsdk
   .\emsdk.bat install 7.0.5
   .\emsdk.bat activate 7.0.5
   ```

2. emsdk の環境をいまのシェルに読み込みます。シェルを開き直したら、もう一度実行します。

   ```sh
   source ./emsdk_env.sh      # Linux / macOS
   ```

   ```powershell
   . .\emsdk_env.ps1          # Windows PowerShell
   ```

3. **このリポジトリのフォルダーへ戻り**、同じシェルでビルドして配信します。

   ```sh
   emcmake cmake -S . -B build/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DLBC_BUILD_TESTS=OFF
   cmake --build build/wasm
   node tools/serve.mjs build/wasm/site
   ```

4. ブラウザで `http://127.0.0.1:8765/` を開き、「計算する」を押します。初期値は冒頭の表の1行目と同じです。
   終了は、サーバーを起動したシェルで Ctrl+C です。

うまくいかないとき：

- **「計算エンジンを読み込んでいます」のまま進まない**：HTML を直接開いていませんか（`file://` では動きません）。
  手順3のサーバー経由で開いてください。
- **「起動できません」と出る**：ポート 8765 が使用中かもしれません。末尾に別の番号を付けます
  （例：`node tools/serve.mjs build/wasm/site 8877`）。
- **`emcmake` が見つからない**：手順2を、いま使っているシェルで実行してください。

サーバーは画面のファイルを配るだけで、127.0.0.1 だけで待ち受けます。計算はブラウザの中で終わるため、計算用の API も
データベースもなく、入力をサーバーへ送ることも保存することもありません。

## 計算核のビルドとテスト

画面が不要なら、Emscripten も Node.js も要りません。CMake 3.16 以上、C++17 コンパイラ、Ninja だけです（外部ライブラリなし）。

```sh
cmake -S . -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/native
cmake -E chdir build/native ctest --output-on-failure
```

Visual Studio などの生成器では `-G Ninja` を外し、ビルドに `--config Release`、ctest に `-C Release` を付けます
（この組み合わせは未確認）。警告をエラー扱いにするには `-DLBC_WARNINGS_AS_ERRORS=ON` を指定します。

### WebAssembly 版のテスト

上のネイティブビルドを済ませ、emsdk の環境を読み込んだシェルで実行します。ネイティブの出力を基準に、
同じ入力の結果を比べます。`LBC_NATIVE_REPLAY` を省くと、この照合は実行されません。

```sh
emcmake cmake -S . -B build/wasm-test -G Ninja -DCMAKE_BUILD_TYPE=Release "-DLBC_NATIVE_REPLAY=$PWD/build/native/lbc_abi_replay"
cmake --build build/wasm-test
cmake -E chdir build/wasm-test ctest --output-on-failure
```

続けてブラウザでも試験できます。`node tools/serve.mjs build/wasm-test/site-test 8766` を起動し、
`http://127.0.0.1:8766/browser_parity.html`（照合）と `/browser_ui.html`（画面操作）を開くと自動で始まります。

## 計算できること

- 映像：RGB/4:4:4・4:2:2・4:2:0、8/10/12/16bit、有理数fps（例 30000/1001）、複数ストリーム。
  判定には実格納サイズ（B/frame）を使い、空欄なら理想サイズをバイト単位に切り上げた値を使います。
- PCIe Gen1〜3、x1/2/4/8/16：符号化後の片方向理論値（8b/10b、128b/130b）。
- Ethernet：公称MACデータレート bit/s ÷ 8（物理層の符号化は重ねて差し引きません）。
- UART：8データbit、パリティ N/E/O、ストップ 1/2。帯域のほか、転送時間の理論値と推定値。
- 比較：利用可能帯域 = 理論値 × 効率（0.01〜100%、0.01%単位）。判定は丸め前の有理数で行い、
  等しいときは「収まる（余裕0%）」です。利用率と余裕率は利用可能帯域を100%とした表示用の値です。

エラーは `invalid`（範囲外・不正値）、`unsupported`（未対応の形式・規格）、`overflow`（演算の上限超過）に分け、
最初の1件を項目名と入力値つきで返します。単位は SI（1 MB = 10^6 B）で、MiB/s だけ 1 MiB = 2^20 B です。

効率に入れる値は、ツールからは提案しません。ヘッダーや待ち時間を見込んで、使う人が決める仮定です。

## 確認状況

| 対象 | 状態 |
|---|---|
| ネイティブ Debug / Release（Windows、GCC 16.1.0） | 各94件 合格 |
| 同じ試験の WebAssembly 版（Release、Node.js 24.19.0） | 92件 合格。残り2件は Windows 専用で対象外 |
| ネイティブとの照合（同じ39,769入力） | Node.js、ブラウザ（Chromium 系）のそれぞれで不一致 0 |
| 画面操作（Chromium 系） | 50件 合格 |
| Firefox、Safari、実機スマートフォン、スクリーンリーダー | 未確認 |
| CMake 3.16 でのビルド・試験、新しい CTest 起動コマンド | 未確認（コマンド仕様のみ確認） |
| Windows PowerShell での上記 emsdk 導入手順 | 未確認（公式手順のみ確認） |
| Linux / macOS でのビルド | 未確認 |
| 実際の PCIe・Ethernet・UART・USB 機器との比較 | 未測定（USB は計算も未対応） |
| クラウドでの配信、CI | 未実施 |

## 構成

| パス | 内容 |
|---|---|
| `include/lbc/`、`src/` | C++ の計算核と C ABI。計算と判定はここだけで行う |
| `include/lbc/c_abi.h` | C ABI の契約（バイト配列の配置・エラー番号） |
| `wasm/` | Node.js 用・ブラウザ用 WebAssembly のビルド定義 |
| `web/` | 画面。入力の書式検査・計算核の呼び出し・表示だけで、帯域の計算はしない |
| `tools/serve.mjs` | 画面のファイルを配るローカルHTTPサーバー |
| `tests/` | 計算核と C ABI の試験 |
| `tests/wasm/` | ネイティブと WebAssembly の照合、画面の試験 |
| `docs/` | 要件・設計、再現手順、記事の下書きと図 |

## ライセンス

MIT License ([LICENSE](LICENSE))。
