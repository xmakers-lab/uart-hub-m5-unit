# ExternalLoopback

UARTソケットの**TXとRXをジャンパでつないで**、送った文字が戻るかを確認するサンプルです。ソケットのピン配置や、ボーレートごとの動作、4chを同時に使ったときに混ざらないかも確認できます。

## 準備

確認するchのGrove UARTソケットで、TXピンとRXピンをジャンパでつなぎます（VCC/GNDには触れないでください）。4chすべてにつなげば、同時動作も確認できます。

## 動作

9600bpsと115200bpsのそれぞれで、次を行います。

1. 4chに、別々のパターン（`ch番号×64＋0〜63`）を、64バイトずつ同時に送る
2. 各chの受信FIFOを読み、自分のパターンと一致すれば PASS

結果はLCD（PASSは緑、FAILは赤）とシリアルに表示します。ジャンパをつないでいないchは FAIL（受信0）になります。

```
9600 0x6C PASS ok=64/64 bad=0
9600 0x5C FAIL ok=0/64 bad=0   ← ジャンパ未接続
...
```

Aボタンで再実行できます。

## ソケットとI2Cアドレス

| ソケット（印字） | I2Cアドレス |
| --- | --- |
| ch0 | `0x6C` |
| ch1 | `0x5C` |
| ch2 | `0x2C` |
| ch3 | `0x1C` |

## 動作環境

- [PlatformIO](https://platformio.org/)
- Framework: Arduino
- 依存ライブラリ: [M5Unified](https://github.com/m5stack/M5Unified)

## 対応機種

M5Unifiedを使っているため、ソースは全機種共通です。Port A（I2C）のピンは、機種に応じて自動で選ばれます。

| 機種 | PlatformIO環境 | Port A (SDA/SCL) |
| --- | --- | --- |
| M5Stack Basic | `m5stack-basic` | 21 / 22 |
| M5Stack Core2 | `m5stack-core2` | 32 / 33 |
| M5Stack CoreS3 / CoreS3 SE | `m5stack-cores3` | 2 / 1 |

## 使い方

```
pio run -e m5stack-core2 -t upload
pio device monitor
```
