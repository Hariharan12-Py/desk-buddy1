// Screen driver test: tries SSD1306 then SH1106, filling the screen white for 4 s each.
#include <Wire.h>
#include <U8g2lib.h>
U8G2_SSD1306_128X64_NONAME_F_HW_I2C a(U8G2_R0, U8X8_PIN_NONE);
U8G2_SH1106_128X64_NONAME_F_HW_I2C  b(U8G2_R0, U8X8_PIN_NONE);

void show(U8G2 &d, const char *name) {
  d.begin();
  d.setContrast(255);
  d.clearBuffer();
  d.drawBox(0, 0, 128, 64);                 // all white
  d.setDrawColor(0);
  d.setFont(u8g2_font_logisoso16_tr);
  d.drawStr(8, 40, name);                   // name in black
  d.setDrawColor(1);
  d.sendBuffer();
  for (int i = 0; i < 4; i++) { Serial.printf("NOW SHOWING: %s\n", name); delay(1000); }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9);
}

void loop() {
  for (uint8_t addr = 1; addr < 127; addr++) {   // list every I2C device found
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) Serial.printf("I2C device at 0x%02X\n", addr);
  }
  show(a, "SSD1306");
  show(b, "SH1106");
}
