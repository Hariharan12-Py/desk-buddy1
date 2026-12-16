// Step 2: screen test. Shows "Hello!" and a smiley on the 0.96" OLED.
// Wiring: GND->G, VDD->3.3, SCK->9, SDA->8
#include <Wire.h>
#include <U8g2lib.h>
bool found;
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9);                     // SDA = 8, SCL = 9
  Wire.beginTransmission(0x3C);         // the screen's I2C address
  found = Wire.endTransmission() == 0;
  Serial.println(found ? "Screen found at 0x3C" : "Screen NOT found - check the 4 wires");
  oled.begin();
}

void loop() {
  oled.clearBuffer();
  oled.setFont(u8g2_font_logisoso22_tr);
  oled.drawStr(20, 30, "Hello!");
  oled.drawCircle(64, 50, 12);                 // smiley face
  oled.drawDisc(59, 46, 2); oled.drawDisc(69, 46, 2);
  oled.drawLine(58, 54, 64, 57); oled.drawLine(64, 57, 70, 54);
  oled.sendBuffer();
  Serial.println(found ? "Screen found at 0x3C" : "Screen NOT found - check the 4 wires");
  delay(1000);
}
