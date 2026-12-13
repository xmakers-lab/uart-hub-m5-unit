#include <M5Unified.h>
#include <Wire.h>

// MAX14830 外付けループバック確認（チェックリスト C1/C2/C3）。
// 準備：確認するchのGrove UARTソケットで、TXピンとRXピンをジャンパでつなぐ。
//       4chとも同時につないでおけば、C3（同時使用で混ざらない）も確認できる。
// 判定：各chで、ボーレートごとに64バイトを送り、同じ内容が戻れば PASS。
//       ジャンパをつないでいないchは FAIL（rx=0）になる。つないだchだけ見ればよい。
//       ソケットとI2Cアドレスの対応：ch0=0x6C, ch1=0x5C, ch2=0x2C, ch3=0x1C（基板の番号印字と同じ）。
//
// クロック：24MHz発振器を XIN に入力（CrystalEn=0、PLLBypass=1）。

#define FREF_HZ 24000000UL

static const uint8_t ADDRS[4] = {0x6C, 0x5C, 0x2C, 0x1C};
static const uint32_t BAUDS[] = {9600, 115200};
static const int NB = sizeof(BAUDS) / sizeof(BAUDS[0]);
static const int N = 64;  // 1回に送るバイト数（FIFOは128バイト）

static const uint8_t REG_RHR_THR = 0x00;
static const uint8_t REG_LSR = 0x04;
static const uint8_t REG_MODE2 = 0x0A;
static const uint8_t REG_LCR = 0x0B;
static const uint8_t REG_TXLVL = 0x11;
static const uint8_t REG_RXLVL = 0x12;
static const uint8_t REG_BRGCFG = 0x1B;
static const uint8_t REG_DIVLSB = 0x1C;
static const uint8_t REG_DIVMSB = 0x1D;
static const uint8_t REG_CLKSRC = 0x1E;

bool rd(uint8_t addr, uint8_t reg, uint8_t &v) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, 1) != 1) return false;
  v = Wire.read();
  return true;
}

bool wr(uint8_t addr, uint8_t reg, uint8_t v) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

// リセットして、外部クロック・ボーレート・8N1に設定する。外部ループバックなので MODE2 のループバックは使わない。
void setupUart(uint8_t addr, uint32_t baud) {
  uint8_t v = 0;
  wr(addr, REG_MODE2, 0x01);
  delay(5);
  wr(addr, REG_MODE2, 0x00);
  uint32_t t0 = millis();
  while (millis() - t0 < 100) {
    if (rd(addr, REG_DIVLSB, v) && v == 0x01) break;
    delay(1);
  }
  wr(addr, REG_CLKSRC, 0x08);  // PLLBypass=1, CrystalEn=0（外部クロック）
  uint32_t div16 = (uint32_t)(((uint64_t)FREF_HZ * 16 + 8ULL * baud) / (16ULL * baud));  // 1/16単位
  wr(addr, REG_BRGCFG, div16 & 0x0F);
  wr(addr, REG_DIVLSB, (div16 >> 4) & 0xFF);
  wr(addr, REG_DIVMSB, (div16 >> 12) & 0xFF);
  wr(addr, REG_LCR, 0x03);    // 8ビット・ストップ1・パリティなし
  wr(addr, REG_MODE2, 0x02);  // FIFOリセット
  wr(addr, REG_MODE2, 0x00);
}

// 全chを同時に動かす：ch毎に違うパターン（i番目のch：(i*64+k) の並び）を送り、自分のパターンだけが戻るか見る。
// 1行表示。PASSは緑、FAILは赤。
void printResult(const char *msg) {
  M5.Lcd.setTextColor(strstr(msg, "PASS") ? GREEN : (strstr(msg, "FAIL") ? RED : WHITE), BLACK);
  M5.Lcd.println(msg);
  M5.Lcd.setTextColor(WHITE, BLACK);
}

void runTest() {
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.println("Ext loopback");
  Serial.println("--- external loopback test ---");

  int totalPass = 0;
  for (int b = 0; b < NB; b++) {
    uint32_t baud = BAUDS[b];
    for (int i = 0; i < 4; i++) setupUart(ADDRS[i], baud);

    // 4chに同時に送る（送り始めを近づけるため、先に全chのTHRへ書く）
    for (int k = 0; k < N; k++)
      for (int i = 0; i < 4; i++) wr(ADDRS[i], REG_RHR_THR, (uint8_t)(i * 64 + k));

    // 送信完了＋余裕（N×10bit/baud）
    uint32_t waitMs = (uint32_t)N * 10 * 1000 / baud + 100;
    delay(waitMs);

    char line[64];
    int pass = 0;
    for (int i = 0; i < 4; i++) {
      uint8_t rxlvl = 0, lsr = 0, txlvl = 0;
      rd(ADDRS[i], REG_RXLVL, rxlvl);
      rd(ADDRS[i], REG_TXLVL, txlvl);
      rd(ADDRS[i], REG_LSR, lsr);
      int ok = 0, bad = 0, got = 0;
      uint8_t first = 0;
      for (int k = 0; k < rxlvl && k < 128; k++) {
        uint8_t d = 0;
        rd(ADDRS[i], REG_RHR_THR, d);
        if (k == 0) first = d;
        if (k < N && d == (uint8_t)(i * 64 + k)) ok++; else bad++;
        got++;
      }
      bool p = (ok == N && bad == 0);
      if (p) pass++;
      snprintf(line, sizeof(line), "%lu 0x%02X %s ok=%d/%d bad=%d", (unsigned long)baud, ADDRS[i], p ? "PASS" : "FAIL", ok, N, bad);
      Serial.printf("%s  rx=%d first=%02X tx=%u LSR=0x%02X\n", line, got, first, txlvl, lsr);
      printResult(line);
    }
    totalPass += pass;
  }
  Serial.printf("PASS %d/%d  (ジャンパ未接続のchはFAILになる)\n", totalPass, NB * 4);
  M5.Lcd.setTextColor(totalPass == NB * 4 ? GREEN : RED, BLACK);
  M5.Lcd.printf("PASS %d/%d (A=retry)\n", totalPass, NB * 4);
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
  M5.Lcd.setFont(&fonts::efontJA_16);  // 見やすい等幅フォント（日本語対応）
  M5.Lcd.setTextSize(1);
  M5.Lcd.setTextColor(WHITE, BLACK);
  runTest();
}

void loop() {
  M5.update();
  if (M5.BtnA.wasPressed()) runTest();
  delay(10);
}
