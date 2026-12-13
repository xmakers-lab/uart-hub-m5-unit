# EnOceanCh0

ハブの**ch0**に[EnOceanユニット](https://github.com/xmakers-lab/enocean-m5-unit)（TCM410J、57600bps、8N1）をつなぎ、送信と受信の両方を確認するサンプルです。

## 動作

1. 起動時に、ESP3のバージョン取得コマンド（`CO_RD_VERSION`）を送る
2. 応答が返れば、チップIDとアプリ名を表示する（センサーが無くても、これで通信の確認ができます）
3. 以降は、EnOceanのセンサー・スイッチの電文を受信して、画面に表示する
   - ESP3の`RADIO_ERP2`（種別`0x0A`）：電文種別（RPS/1BS/4BSなど）、送信元ID、データ、電界強度
   - ESP3の`RADIO_ERP1`（種別`0x01`）：RORG、送信元ID、データ、電界強度
4. 画面がいっぱいになったら、本文を消して先頭から上書きする
5. Aボタンで、バージョン取得を再送する

```
VERSION OK id=052E3DC3
app: DolphinV4_GWC_S
#1 ERP2 RPS 002CB72F 80
   -43dBm
```

パケットのヘッダ・データのCRCも確認し、不一致なら `CRC8H NG` / `CRC8D NG` と表示します。シリアルには、受信した生のバイト列も出ます。

## 接続

EnOceanユニットを、ハブの**ch0**ソケットにつなぎます。ハブは、M5StackのGrove（Port A / I2C）につなぎます。

M5Stackに直接つなぐ既存のサンプル（[enocean-m5-unit](https://github.com/xmakers-lab/enocean-m5-unit)の`receive_basic`）は、GPIOをUARTとして直接読みます。ハブ経由では、Port AはI2Cになるため、本サンプルのようにハブのレジスタをI2Cで読み書きして通信します。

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
