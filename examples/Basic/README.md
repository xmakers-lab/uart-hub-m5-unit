# Basic

MAX14830の**内部ループバック**で、4ch（ch0〜ch3）が動いているかを確認するサンプルです。配線は不要です。基板が届いたときの、最初の確認に使います。

## 動作

各chについて次を行い、結果をLCDとシリアルに表示します（PASSは緑、FAILは赤）。

1. チップをリセットし、外部クロック（24MHz発振器）とボーレート（9600bps）を設定
2. 内部ループバックをオンにして、0xA5を1バイト送信
3. 受信FIFOに0xA5が戻れば PASS

```
0x6C PASS tx=0 rx=1 d=A5
0x5C PASS tx=0 rx=1 d=A5
0x2C PASS tx=0 rx=1 d=A5
0x1C PASS tx=0 rx=1 d=A5
PASS 4/4
```

4chすべてPASSなら、I2C通信・クロック・UART回路が動いています。Aボタンで再実行できます。

FAILのときは、クロック（発振器の出力がXINに入っているか）を確認してください。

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

別の水晶（1〜4MHz）を使う基板では、`USE_CRYSTAL` を `1` にし、`FREF_HZ` を水晶の周波数に合わせてください。
