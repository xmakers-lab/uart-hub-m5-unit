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
- Board: `m5stack-core-esp32`（M5Stack Basic）
- 依存ライブラリ: [M5Unified](https://github.com/m5stack/M5Unified)

## 使い方

```
pio run -t upload
pio device monitor
```
