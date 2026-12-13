#include <M5Unified.h>
#include <Wire.h>

// MAX14830 内部ループバックの確認（4ch全部。配線不要）。基板の動作確認の最初の1本。
// 各chについて、チップ内部のループバックで1バイト送り、受信FIFOに戻れば PASS。
// PASSなら、I2C通信・クロック（24MHz発振器）・UART回路が動いている。
//
// レジスタ番号の出典：データシート（MAX14830.pdf）、Linuxドライバ max310x.c
//   THR/RHR=0x00, LSR=0x04, STSInt=0x08, MODE2=0x0A, LCR=0x0B, TxFIFOLvl=0x11, RxFIFOLvl=0x12,
//   BRGConfig=0x1B, DIVLSB=0x1C, DIVMSB=0x1D, CLKSource=0x1E
// UARTごとのI2Cアドレス：ch0=0x6C, ch1=0x5C, ch2=0x2C, ch3=0x1C

// 0: 外部クロック（発振器）をXINに入れる方式（CrystalEn=0）。本基板は24MHz発振器。
// 1: XIN-XOUT に水晶を付けた場合（CrystalEn=1）。
#define USE_CRYSTAL 0

// 基準クロック。本基板：24MHz。
#define FREF_HZ 24000000UL
#define BAUD 9600UL

static const uint8_t ADDRS[4] = {0x6C, 0x5C, 0x2C, 0x1C};

static const uint8_t REG_RHR_THR = 0x00;
static const uint8_t REG_LSR = 0x04;
static const uint8_t REG_STSINT = 0x08;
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

// 1つのUARTについて、内部ループバックの確認を行う。結果を1行で返す。
bool testLoopback(uint8_t addr, char *msg, size_t n) {
  uint8_t v = 0;

  // リセット（MODE2[0]=RST）。リセット後 DIVLSB が既定値 0x01 に戻るのを待つ。
  wr(addr, REG_MODE2, 0x01);
  delay(5);
  wr(addr, REG_MODE2, 0x00);
  uint32_t t0 = millis();
  while (millis() - t0 < 100) {
    if (rd(addr, REG_DIVLSB, v) && v == 0x01) break;
    delay(1);
  }

  // クロック設定。既定値 0x08（PLLBypass=1）。水晶を使う場合は CrystalEn(bit1)=1。
  uint8_t clk = 0x08;
#if USE_CRYSTAL
  clk |= 0x02;
#endif
  wr(addr, REG_CLKSRC, clk);

#if USE_CRYSTAL
  // 水晶使用時は STSInt[5]=ClockReady を待つ
  t0 = millis();
  while (millis() - t0 < 100) {
    if (rd(addr, REG_STSINT, v) && (v & 0x20)) break;
    delay(1);
  }
#endif

  // ボーレート：分周 = FREF / (16 × BAUD)。整数部をDIV、小数部（1/16単位）をBRGConfig[3:0]へ。
  // 24MHz・9600bps → 156.25 → DIV=156, 小数=4/16。
  uint32_t div16 = (uint32_t)(((uint64_t)FREF_HZ * 16 + 8ULL * BAUD) / (16ULL * BAUD));  // 1/16単位の分周値
  wr(addr, REG_BRGCFG, div16 & 0x0F);
  wr(addr, REG_DIVLSB, (div16 >> 4) & 0xFF);
  wr(addr, REG_DIVMSB, (div16 >> 12) & 0xFF);
  wr(addr, REG_LCR, 0x03);                // 8ビット・ストップ1・パリティなし
  wr(addr, REG_MODE2, 0x02);              // FIFOリセット
  wr(addr, REG_MODE2, 0x20);              // 内部ループバック

  // 1バイト送信して、受信FIFOに戻るか見る（9600bpsで約1ms。余裕をみて200ms待つ）
  const uint8_t TX = 0xA5;
  wr(addr, REG_RHR_THR, TX);

  uint8_t txlvl = 0xFF, rxlvl = 0xFF, rx = 0, lsr = 0, sts = 0;
  t0 = millis();
  while (millis() - t0 < 200) {
    rd(addr, REG_RXLVL, rxlvl);
    if (rxlvl >= 1) break;
    delay(2);
  }
  rd(addr, REG_TXLVL, txlvl);
  rd(addr, REG_LSR, lsr);
  rd(addr, REG_STSINT, sts);
  bool got = false;
  if (rxlvl >= 1 && rxlvl != 0xFF) {
    rd(addr, REG_RHR_THR, rx);
    got = (rx == TX);
  }

  wr(addr, REG_MODE2, 0x00);  // ループバック解除

  snprintf(msg, n, "0x%02X %s tx=%u rx=%u d=%02X", addr, got ? "PASS" : "FAIL", txlvl, rxlvl, rx);
  Serial.printf("%s  LSR=0x%02X STSInt=0x%02X\n", msg, lsr, sts);
  return got;
}

// 1行表示。PASSは緑、FAILは赤。
void printResult(const char *msg) {
  M5.Lcd.setTextColor(strstr(msg, "PASS") ? GREEN : (strstr(msg, "FAIL") ? RED : WHITE), BLACK);
  M5.Lcd.println(msg);
  M5.Lcd.setTextColor(WHITE, BLACK);
}

void runTest() {
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.printf("Loopback %s\n", USE_CRYSTAL ? "(xtal)" : "(ext clk)");
  Serial.printf("--- loopback test (USE_CRYSTAL=%d) ---\n", USE_CRYSTAL);

  int pass = 0;
  for (int i = 0; i < 4; i++) {
    char msg[64];
    if (testLoopback(ADDRS[i], msg, sizeof(msg))) pass++;
    printResult(msg);
  }
  M5.Lcd.setTextColor(pass == 4 ? GREEN : RED, BLACK);
  M5.Lcd.printf("PASS %d/4  (A=retry)\n", pass);
  Serial.printf("PASS %d/4\n", pass);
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
