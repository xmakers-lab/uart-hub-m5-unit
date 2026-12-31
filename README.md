
# UART Hub Unit for M5Stack

M5StackのGrove（I2C）1本から、UART機器を最大4台つなげるためのハブユニットです。

---

## 概要

![](images/product_01.png)

| 背面 | 斜め |
| --- | --- |
| ![](images/product_02.png) | ![](images/product_03.png) |

I2C-UARTブリッジIC「MAX14830」（Analog Devices / Maxim、UART×4ch内蔵）を搭載したユニットです。
M5StackのGrove（Port A / I2C）に1本つなぐだけで、4つのGrove UARTソケット（ch0〜ch3）が使えるようになります。
GPSモジュールやEnOceanユニットなど、Grove UART対応の機器を、変換ケーブルなしでそのまま挿せます。

---

## 特徴

- Grove（I2C）1本で、UARTを4ch追加
- 各chはGrove HY2.0-4P（UARTタイプ、RX/TX/VCC/GND）。Grove UART対応の機器を直結
- チャンネルごとに独立したI2Cアドレス（ch0〜ch3）。「ch0のGPS、ch1のEnOcean」のように番号で扱える
- 基板上の24MHz発振器をクロックに使用（ボーレートは分周で設定）
- ファームウェア書き込みは不要（ICのレジスタをI2Cで設定して使う）

---

## 仕様

| 項目 | 内容 |
| --- | --- |
| 搭載IC | MAX14830（UART×4ch、FIFO 128バイト/ch） |
| ホスト側 | Grove HY2.0-4P（I2C：SDA/SCL/5V/GND） |
| UART側 | Grove HY2.0-4P（UARTタイプ：RX/TX/VCC/GND）×4 |
| I2Cアドレス | ch0=`0x6C`、ch1=`0x5C`、ch2=`0x2C`、ch3=`0x1C` |
| 電源 | 5V（ホスト側Groveから給電。基板上のLDOで3.3Vを生成） |
| UARTソケットの電圧 | VCC：5V版は5V、3.3V版は3.3V。信号（RX/TX）はどちらも3.3V |
| I2C信号 | 3.3V |
| クロック | 24MHz発振器（XINに入力） |

基板上のソケットには、ch番号（0〜3）が印字されています。

---

## 注意

- 電源は、ホスト側のGrove（Port A）の**5V**から取ります。基板上のLDOで3.3Vを作り、MAX14830とI2Cのプルアップに供給します。
- **UARTソケットのVCCは、「ソケット5V版」が5V、「ソケット3.3V版」が3.3Vです。信号はどちらも3.3Vです。** 5Vの信号を出す機器は、別途レベル変換が必要です。
- ソケット5V版は、ジャンパーのカット／はんだ付けで、ソケット側の電源を3.3Vに切り替えることもできます。必ず電源を切り、ジャンパ（JP1・JP2の2か所）を同じ設定にしてください。設定が食い違うと、5Vと3.3Vが直結して故障します。
- Groveケーブル・つなぐUART機器は付属しません。
- ボーレートは、24MHzの分周で決まります（本リポジトリのサンプルは、`(24MHz) / (16 × ボーレート)` を整数部と小数部（1/16単位）に分けて設定しています）。9600bpsは誤差なし、115200bpsは約+0.16%、57600bpsは約-0.08%です。

---

## 必要なもの

- M5Stack本体
- 本ユニット（uart-hub-m5-unit）
- Groveケーブル
- つなぐUART機器

---

## 接続方法

1. 本ユニットを、M5StackのGrove（Port A / I2C）にGroveケーブルでつなぐ
2. UART機器を、ch0〜ch3のいずれかのソケットにつなぐ
3. サンプルを書き込む

---

## 対応機種

[Basic](examples/Basic) サンプルは、次の機種に対応しています。Port A（I2C）のピンは機種ごとに自動で切り替わります。

| 機種 | PlatformIO環境 | Port A (SDA/SCL) | 動作確認 |
| --- | --- | --- | --- |
| M5Stack Basic | `m5stack-basic` | 21 / 22 | 確認済み |
| M5Stack Core2 | `m5stack-core2` | 32 / 33 | 確認済み |
| M5Stack CoreS3 / CoreS3 SE | `m5stack-cores3` | 2 / 1 | 確認済み |

```
pio run -e m5stack-core2 -t upload
```

[ExternalLoopback](examples/ExternalLoopback)、[EnOceanCh0](examples/EnOceanCh0) も、同じPlatformIO環境でビルドできます（Port Aのピンは自動で切り替わります）。EnOceanCh0は、Basic / Core2 / CoreS3 SE で動作を確認しています。

---

## Examples

動作確認は、次の順に進めるのがおすすめです。

### [Basic](examples/Basic)

**内部ループバックの確認（配線不要）。** 4chそれぞれで、チップ内部のループバックを使って1バイトを送り、受信FIFOに戻るかを調べます。基板が動いているかの、最初の確認です。

### [ExternalLoopback](examples/ExternalLoopback)

**外付けループバックの確認。** UARTソケットのTXとRXをジャンパでつなぎ、9600bps・115200bpsで64バイトを送って、一致するかを調べます。4chに別々のパターンを同時に送り、混ざらないかも確認できます。

### [EnOceanCh0](examples/EnOceanCh0)

**実機の確認。** ch0にEnOceanユニット（[enocean-m5-unit](https://github.com/xmakers-lab/enocean-m5-unit)、57600bps）をつなぎ、バージョン取得コマンドの送受信と、センサー電文（ESP3）の受信・表示を行います。

---

## 動作確認の状況

2026年12月に確認しました。機種の記載がない項目は、M5Stack Basicでの確認です。

| 確認内容 | 結果 |
| --- | --- |
| Basicサンプル（内部ループバック）：M5Stack Basic / Core2 / CoreS3 / CoreS3 SE | 動作 |
| 内部ループバック（ch0〜ch3） | 4ch すべて正常 |
| 外付けループバック（ch0〜ch2、9600／115200bps、64バイト） | 一致 |
| 外付けループバック（ch3） | 一致 |
| EnOceanユニット（ch0、57600bps）：コマンド送信と応答の受信（Basic / Core2 / CoreS3 SE） | 正常 |
| EnOceanユニット（ch0）：センサー電文の受信 | 正常（CRC不一致なし） |

---

## ライセンス

[MIT License](LICENSE)
