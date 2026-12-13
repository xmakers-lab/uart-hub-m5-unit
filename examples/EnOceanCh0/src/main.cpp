#include <M5Unified.h>
#include <Wire.h>

// UART拡張ハブ（MAX14830、I2C）の ch0 に EnOceanユニット（TCM410J、57600bps 8N1、ESP3）をつなぎ、
// 送信・受信の両方を確認するサンプル（チェックリスト D2 相当）。
//   1) 起動時に CO_RD_VERSION（バージョン取得）を送り、応答（チップID・アプリ名）を表示 → 送信と受信の両方が確認できる
//   2) その後は、EnOceanセンサー/スイッチの電文（ESP3 RADIO_ERP1）を受信して、RORG・送信元IDを表示
//      （センサーが無くても、1) だけで通信の確認ができる）
// 参考：https://github.com/xmakers-lab/enocean-m5-unit（receive_basic。ESP3の仕様は EnOcean Serial Protocol 3）
//
// クロック：24MHz発振器を XIN に入力（CrystalEn=0、PLLBypass=1）。

#define FREF_HZ 24000000UL
#define BAUD 57600UL
#define UART_ADDR 0x6C  // ch0


static const uint8_t REG_RHR_THR = 0x00;
static const uint8_t REG_LSR = 0x04;
static const uint8_t REG_MODE2 = 0x0A;
static const uint8_t REG_LCR = 0x0B;
static const uint8_t REG_RXLVL = 0x12;
static const uint8_t REG_BRGCFG = 0x1B;
static const uint8_t REG_DIVLSB = 0x1C;
static const uint8_t REG_DIVMSB = 0x1D;
static const uint8_t REG_CLKSRC = 0x1E;

bool rd(uint8_t reg, uint8_t &v) {
  Wire.beginTransmission(UART_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)UART_ADDR, 1) != 1) return false;
  v = Wire.read();
  return true;
}

bool wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(UART_ADDR);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

void setupUart() {
  uint8_t v = 0;
  wr(REG_MODE2, 0x01);
  delay(5);
  wr(REG_MODE2, 0x00);
  uint32_t t0 = millis();
  while (millis() - t0 < 100) {
    if (rd(REG_DIVLSB, v) && v == 0x01) break;
    delay(1);
  }
  wr(REG_CLKSRC, 0x08);  // PLLBypass=1, CrystalEn=0（外部クロック）
  // 24MHz / 57600bps → 分周 26.0625（整数26＋小数1/16）。ボーレート誤差 約-0.08%
  uint32_t div16 = (uint32_t)(((uint64_t)FREF_HZ * 16 + 8ULL * BAUD) / (16ULL * BAUD));
  wr(REG_BRGCFG, div16 & 0x0F);
  wr(REG_DIVLSB, (div16 >> 4) & 0xFF);
  wr(REG_DIVMSB, (div16 >> 12) & 0xFF);
  wr(REG_LCR, 0x03);    // 8N1
  wr(REG_MODE2, 0x02);  // FIFOリセット
  wr(REG_MODE2, 0x00);
}

// ---- ESP3 ----
uint8_t crc8(const uint8_t *d, size_t n) {  // 多項式 0x07、初期値 0
  uint8_t c = 0;
  for (size_t i = 0; i < n; i++) {
    c ^= d[i];
    for (int b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  }
  return c;
}

void sendCoRdVersion() {
  uint8_t h[4] = {0x00, 0x01, 0x00, 0x05};  // データ長=1, オプション長=0, 種別=COMMAND(5)
  uint8_t data = 0x03;                      // CO_RD_VERSION
  uint8_t pkt[8] = {0x55, h[0], h[1], h[2], h[3], crc8(h, 4), data, crc8(&data, 1)};
  for (int i = 0; i < 8; i++) wr(REG_RHR_THR, pkt[i]);
  Serial.print("TX: ");
  for (int i = 0; i < 8; i++) Serial.printf("%02X ", pkt[i]);
  Serial.println();
}

static uint8_t buf[300];
static int blen = 0;

static const int HEADER_H = 20;  // 見出し行の高さ。本文はこの下に出す
static int seqNo = 0;

void drawHeader() {
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.setTextColor(WHITE, BLACK);
  M5.Lcd.println("Hub ch0 + EnOcean");
  M5.Lcd.setCursor(0, HEADER_H);
}

// 1行表示。画面がいっぱいになったら、本文を消して先頭から上書きしていく。
void line(uint16_t color, const char *fmt, ...) {
  char s[96];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(s, sizeof(s), fmt, ap);
  va_end(ap);
  Serial.println(s);
  int lh = M5.Lcd.fontHeight();
  if (M5.Lcd.getCursorY() + lh > M5.Lcd.height()) {
    M5.Lcd.fillRect(0, HEADER_H, M5.Lcd.width(), M5.Lcd.height() - HEADER_H, BLACK);
    M5.Lcd.setCursor(0, HEADER_H);
  }
  M5.Lcd.setTextColor(color, BLACK);
  M5.Lcd.println(s);
}

void hexStr(char *out, const uint8_t *d, int n) {  // バイト列を16進文字列に（最大8バイトまで）
  if (n > 8) n = 8;
  for (int i = 0; i < n; i++) sprintf(out + i * 2, "%02X", d[i]);
  out[n * 2] = 0;
}

void handlePacket(const uint8_t *p, int dl, int ol, uint8_t type) {
  const uint8_t *d = p + 6;
  const uint8_t *opt = d + dl;
  seqNo++;
  if (type == 0x02 && dl >= 1) {  // RESPONSE（CO_RD_VERSION への応答）
    if (d[0] == 0x00 && dl >= 33) {
      char app[17];
      memcpy(app, d + 17, 16);
      app[16] = 0;
      line(GREEN, "VERSION OK id=%02X%02X%02X%02X", d[9], d[10], d[11], d[12]);
      line(GREEN, "app: %s", app);
    } else {
      line(YELLOW, "RESPONSE ret=0x%02X len=%d", d[0], dl);
    }
  } else if (type == 0x0A && dl >= 3) {  // RADIO_ERP2
    // ERP2：ヘッダ(1) [拡張ヘッダ(1)] 送信元ID(0/3/4バイト) [宛先ID] データ... CRC(1)
    uint8_t h = d[0];
    int addr = (h >> 5) & 7, i = 1;
    if (h & 0x10) i++;  // 拡張ヘッダあり
    int idLen = (addr == 0) ? 3 : (addr == 1 || addr == 2) ? 4 : 0;
    int dstLen = (addr == 2 || addr == 3) ? 4 : 0;
    static const char *TYPES[] = {"RPS", "1BS", "4BS", "SMACK", "SYSEX", "UTE"};
    int tt = h & 0x0F;
    const char *tn = (!(h & 0x10) && tt < 6) ? TYPES[tt] : "?";
    char id[12] = "--", pay[20];
    if (idLen && i + idLen <= dl) hexStr(id, d + i, idLen);
    i += idLen + dstLen;
    int pl = dl - 1 - i;  // 末尾のCRCを除く
    if (pl < 0) pl = 0;
    hexStr(pay, d + i, pl);
    int dbm = (ol >= 2) ? -(int)opt[1] : 0;
    line(CYAN, "#%d ERP2 %s %s %s", seqNo, tn, id, pay);
    if (ol >= 2) line(WHITE, "   %ddBm", dbm);
  } else if (type == 0x01 && dl >= 6) {  // RADIO_ERP1
    char pay[20];
    hexStr(pay, d + 1, dl - 6);
    int dbm = (ol >= 6) ? -(int)opt[5] : 0;
    line(CYAN, "#%d ERP1 %02X %02X%02X%02X%02X %s", seqNo, d[0], d[dl - 5], d[dl - 4], d[dl - 3], d[dl - 2], pay);
    if (ol >= 6) line(WHITE, "   %ddBm", dbm);
  } else {
    line(WHITE, "#%d type=0x%02X len=%d", seqNo, type, dl);
  }
}

// 受信した1バイトを蓄積し、ESP3パケットが完成したら処理する
void feed(uint8_t b) {
  if (blen < (int)sizeof(buf)) buf[blen++] = b;
  while (true) {
    // 同期バイト0x55まで捨てる
    int s = 0;
    while (s < blen && buf[s] != 0x55) s++;
    if (s > 0) {
      memmove(buf, buf + s, blen - s);
      blen -= s;
    }
    if (blen < 6) return;
    if (crc8(buf + 1, 4) != buf[5]) {  // ヘッダCRC不一致：1バイト捨てて再同期
      Serial.println("CRC8H NG");
      memmove(buf, buf + 1, --blen);
      continue;
    }
    int dl = (buf[1] << 8) | buf[2], ol = buf[3];
    int total = 6 + dl + ol + 1;
    if (total > (int)sizeof(buf)) {
      memmove(buf, buf + 1, --blen);
      continue;
    }
    if (blen < total) return;  // まだ途中
    if (crc8(buf + 6, dl + ol) == buf[total - 1]) {
      handlePacket(buf, dl, ol, buf[4]);
    } else {
      line(RED, "CRC8D NG");
    }
    memmove(buf, buf + total, blen - total);
    blen -= total;
  }
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);
  // Port A（Grove、I2C）のピンは機種ごとに違うため、M5Unifiedから自動で取得する
  int sda = M5.getPin(m5::pin_name_t::port_a_sda);
  int scl = M5.getPin(m5::pin_name_t::port_a_scl);
  Serial.printf("Port A: SDA=GPIO%d SCL=GPIO%d\n", sda, scl);
  Wire.begin(sda, scl, 100000);
  M5.Lcd.setFont(&fonts::efontJA_16);
  M5.Lcd.setTextSize(1);
  drawHeader();

  setupUart();
  delay(100);
  sendCoRdVersion();
  uint32_t t0 = millis();
  bool any = false;
  while (millis() - t0 < 1000) {  // 応答を最大1秒待つ
    uint8_t n = 0;
    if (rd(REG_RXLVL, n) && n) {
      any = true;
      break;
    }
    delay(5);
  }
  if (!any) line(RED, "no response (check cable)");
}

void loop() {
  M5.update();
  uint8_t n = 0;
  if (rd(REG_RXLVL, n) && n) {
    for (int i = 0; i < n && i < 128; i++) {
      uint8_t b = 0;
      rd(REG_RHR_THR, b);
      Serial.printf("%02X ", b);
      feed(b);
    }
    Serial.println();
  }
  if (M5.BtnA.wasPressed()) {  // Aボタンで、バージョン取得を再送
    drawHeader();
    sendCoRdVersion();
  }
  delay(5);
}
