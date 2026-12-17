// Desk Buddy: ESP32-S3 SuperMini + SSD1306 OLED + TTP223 touch.
// Screen: GND->G, VDD->3.3, SCK->9, SDA->8   Touch: VCC->3.3, GND->G, I/O->2
// Battery: two equal resistors OUT+ -> pin 3 -> G (optional)
//
// Touch:  tap = next mood (or time left, in focus)   double tap = clock
//         hold 1 s = automatic moods                  hold 3 s = start/stop 25-min focus timer
// Sleeps after 5 min without a touch, and at night (11 PM - 7 AM). Tap to wake.
// Water reminder every 45 min. Messages from your phone: open http://deskbuddy.local
// Bluetooth: pair in the Android "Chronos" app -> wakes when you arrive, sleeps when you leave,
// shows phone notifications and incoming calls.
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <time.h>
#include "esp_sntp.h"
#include <ChronosESP32.h>
#include "secrets.h"     // WIFI_SSID and WIFI_PASS
#include <U8g2lib.h>
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
WebServer server(80);
ChronosESP32 watch("Desk Buddy");   // shows up in the Chronos app with this name

// ---- settings you can change ----
const uint32_t MIN = 60UL * 1000;
const uint32_t SLEEP_AFTER = 5 * MIN;     // no touch for this long -> sleep
const int NIGHT_FROM = 23, NIGHT_TO = 7;  // night mode hours (24-hour clock)
const uint32_t FOCUS_LEN = 25 * MIN, BREAK_LEN = 5 * MIN;
const uint32_t WATER_EVERY = 45 * MIN;
const uint32_t TAP_GAP = 350;             // 2 taps closer than this = double tap

enum Mood { NORMAL, HAPPY, SLEEPY, SURPRISED, ANGRY, LOVE, MOODS };
const char *NAMES[] = { "normal", "happy", "sleepy", "surprised", "angry", "love" };
const int TOUCH = 2, BAT_PIN = 3;

Mood mood = NORMAL;
bool autoMood = true, touching = false, swallow = false, tapPending = false;
bool held1 = false, held3 = false, waterDue = false, msgDue = false, wasNight = false;
float lx = 0, ly = 0, tx = 0, ty = 0;              // where the eyes look: now, and target
uint32_t blinkAt, lookAt, moodAt, moodEnd = 0, blinkStart = 0;
uint32_t touchStart = 0, lastTap = 0, lastTouch = 0, awakeUntil = 0;
uint32_t clockEnd = 0, infoEnd = 0, waterAt = WATER_EVERY, msgAt = 0;
enum Focus { OFF, WORK, CHEER, BREAK } focus = OFF;
uint32_t focusEnd = 0;
int batPct = -1;                                   // -1 = no battery reading
String msg;
// Bluetooth events arrive on another task: callbacks only set these, loop() acts on them.
// ponytail: no lock; two notifications within ~15 ms could mix, fine for a desk toy
volatile bool btChanged = false, btUp = false, btMsgNew = false, btRingOff = false;
String btMsg;
uint32_t phoneTimeFix = 0;

void setMood(Mood m, uint32_t forMs) { mood = m; moodEnd = forMs ? millis() + forMs : 0; }

// ---------- battery ----------
int lipoPercent(float v) {                         // LiPo voltage -> rough % (not a straight line)
  const float V[] = {3.30, 3.50, 3.60, 3.70, 3.80, 3.90, 4.00, 4.10, 4.20};
  const int   P[] = {0,    5,    15,   30,   50,   65,   80,   90,   100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 9; i++)
    if (v <= V[i]) return P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]);
  return 100;
}
void readBattery() {
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(BAT_PIN);
  float v = mv / 16.0f * 2 / 1000;                 // x2: the resistors halve the voltage
  // ponytail: no calibration; if % looks off vs a multimeter, scale this 2 slightly
  if (v < 3.0f || v > 4.5f) { batPct = -1; return; }
  int p = lipoPercent(v);
  batPct = batPct < 0 ? p : (batPct * 3 + p) / 4;
}
void drawBatteryIcon(int x, int y, int pct) {
  oled.drawFrame(x, y, 12, 7);
  oled.drawBox(x + 12, y + 2, 2, 3);
  oled.drawBox(x + 2, y + 2, max(1, 8 * pct / 100), 3);
}

// ---------- screens ----------
void drawClock() {
  struct tm t;
  oled.setFont(u8g2_font_6x12_tr);
  if (!getLocalTime(&t, 0)) {
    oled.drawStr(10, 28, WiFi.status() == WL_CONNECTED ? "Getting the time..." : "No Wi-Fi yet");
    return;
  }
  char hm[6], date[20];
  int h12 = t.tm_hour % 12 == 0 ? 12 : t.tm_hour % 12;
  snprintf(hm, sizeof hm, "%d:%02d", h12, t.tm_min);
  strftime(date, sizeof date, "%a %d %b", &t);
  oled.setFont(u8g2_font_logisoso32_tn);
  oled.drawStr(64 - oled.getStrWidth(hm) / 2, 40, hm);
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawStr(64 - oled.getStrWidth(date) / 2, 58, date);
  oled.drawStr(112, 58, t.tm_hour < 12 ? "AM" : "PM");
  if (batPct >= 0) {
    char b[6]; snprintf(b, sizeof b, "%d%%", batPct);
    drawBatteryIcon(0, 1, batPct);
    oled.drawStr(17, 8, b);
  }
}

void drawWater(uint32_t now) {
  int y = 12 + (now / 120) % 6;
  oled.drawDisc(28, y + 22, 13);
  oled.drawTriangle(15, y + 18, 41, y + 18, 28, y);
  oled.setFont(u8g2_font_helvB12_tr);
  oled.drawStr(52, 26, "Drink");
  oled.drawStr(52, 44, "water!");
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawStr(52, 60, "tap when done");
}

void drawFocusInfo(uint32_t now) {                 // big "mm:ss" left
  uint32_t left = focusEnd > now ? (focusEnd - now) / 1000 : 0;
  char s[8]; snprintf(s, sizeof s, "%u:%02u", (unsigned)(left / 60), (unsigned)(left % 60));
  oled.setFont(u8g2_font_logisoso32_tn);
  oled.drawStr(64 - oled.getStrWidth(s) / 2, 42, s);
  oled.setFont(u8g2_font_6x12_tr);
  const char *what = focus == WORK ? "focus time left" : "break time left";
  oled.drawStr(64 - oled.getStrWidth(what) / 2, 60, what);
}

void drawMessage(uint32_t now) {                   // word-wrapped, scrolls if long
  const int COLS = 21, ROWS = 4;
  String lines[12]; int n = 0; String cur;
  int i = 0;
  while (i < (int)msg.length() && n < 12) {
    int sp = msg.indexOf(' ', i); if (sp < 0) sp = msg.length();
    String word = msg.substring(i, sp);
    while ((int)word.length() > COLS && n < 12) {   // very long word: chop it
      if (cur.length()) { lines[n++] = cur; cur = ""; }
      if (n < 12) lines[n++] = word.substring(0, COLS);
      word = word.substring(COLS);
    }
    if ((int)(cur.length() + word.length() + (cur.length() ? 1 : 0)) > COLS) { if (n < 12) lines[n++] = cur; cur = word; }
    else cur += (cur.length() ? " " : "") + word;
    i = sp + 1;
  }
  if (cur.length() && n < 12) lines[n++] = cur;
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawFrame(0, 0, 11, 8); oled.drawLine(0, 0, 5, 4); oled.drawLine(5, 4, 10, 0);   // envelope
  oled.drawStr(15, 8, "message  (tap = ok)");
  int first = n > ROWS ? ((now - msgAt) / 2500) % (n - ROWS + 1) : 0;
  for (int r = 0; r < ROWS && first + r < n; r++) oled.drawStr(0, 24 + r * 13, lines[first + r].c_str());
}

void drawEye(float cx, float cy, bool isLeft, float open, bool focused) {
  float s = mood == SURPRISED ? 1.2f : 1.0f;
  if (mood == LOVE && open > 0.5f) {
    oled.drawDisc(cx - 8, cy - 5, 9); oled.drawDisc(cx + 8, cy - 5, 9);
    oled.drawTriangle(cx - 17, cy - 2, cx + 17, cy - 2, cx, cy + 16);
    return;
  }
  int w = 34 * s, h = 34 * s * open;
  if (h < 2) h = 2;
  int x = cx - w / 2, y = cy - h / 2;
  int r = min(8, (h - 1) / 2);
  oled.setDrawColor(1);
  if (r > 0) oled.drawRBox(x, y, w, h, r); else oled.drawBox(x, y, w, h);
  oled.setDrawColor(0);
  if (mood == HAPPY)  oled.drawDisc(cx, y + h + w * 0.25f, w * 0.62f);
  if (mood == SLEEPY) oled.drawBox(x, y, w, h * 0.5f);
  if (focused)        oled.drawBox(x, y, w, h * 0.3f);                  // concentrating: lowered lids
  if (mood == ANGRY) {
    if (isLeft) oled.drawTriangle(x, y - 1, x + w, y - 1, x + w, y + h * 0.55f);
    else        oled.drawTriangle(x, y - 1, x + w, y - 1, x, y + h * 0.55f);
  }
  oled.setDrawColor(1);
}

void drawSleeping(uint32_t now) {                  // closed eyes + drifting z's
  int breathe = (now / 900) % 2;
  oled.drawRBox(64 - 23 - 17, 38 + breathe, 34, 4, 1);
  oled.drawRBox(64 + 23 - 17, 38 + breathe, 34, 4, 1);
  oled.setFont(u8g2_font_6x12_tr);
  int k = (now / 600) % 3;
  oled.drawStr(100 + k * 4, 22 - k * 6, "z");
}

// The SH1106 has 132 columns but the library draws 128; wipe the leftover edges once.
void wipeAllColumns() {
  for (uint8_t page = 0; page < 8; page++) {
    Wire.beginTransmission(0x3C);
    Wire.write(0x00); Wire.write(0xB0 + page); Wire.write(0x00); Wire.write(0x10);
    Wire.endTransmission();
    for (int col = 0; col < 132; col += 33) {
      Wire.beginTransmission(0x3C);
      Wire.write(0x40);
      for (int i = 0; i < 33; i++) Wire.write(0);
      Wire.endTransmission();
    }
  }
}

// ---------- phone messages: a tiny web page ----------
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Desk Buddy</title>
<style>body{font:18px system-ui;margin:0;padding:24px;background:#111;color:#fff}
input,button{font:inherit;width:100%;padding:14px;margin:8px 0;border-radius:10px;border:0;box-sizing:border-box}
button{background:#ffc93c;font-weight:700}p{color:#aaa;font-size:15px}</style></head><body>
<h1>Desk Buddy</h1><form action="/send"><input name="m" maxlength="120" placeholder="Message for the buddy" required autofocus>
<button>Send</button></form><p>English letters only (the screen has no Tamil font). Up to 120 characters.</p>%OK%</body></html>)HTML";

void sendPage(const char *note) {
  String p = FPSTR(PAGE);
  p.replace("%OK%", note);
  server.send(200, "text/html", p);
}
bool showMessage(const String &m) {            // used by the web page and by Bluetooth
  String clean;
  for (char c : m) clean += (c >= 32 && c < 127) ? c : '?';   // screen font is plain ASCII
  clean.trim();
  if (!clean.length()) return false;
  msg = clean.substring(0, 120);
  msgDue = true; msgAt = millis();
  lastTouch = millis(); awakeUntil = millis() + MIN;        // a message wakes it up
  setMood(SURPRISED, 1200);
  Serial.printf("message: %s\n", msg.c_str());
  return true;
}
void handleSend() {
  if (!showMessage(server.arg("m"))) { server.send(400, "text/plain", "empty message"); return; }
  sendPage("<p style='color:#3ecf7a'>Sent &#10003;</p>");
}

// ---------- setup / loop ----------
void setup() {
  Serial.begin(115200);
  pinMode(TOUCH, INPUT_PULLDOWN);
  Wire.begin(8, 9);
  oled.begin();
  // Battery sensing disabled until a suitable divider is connected and verified.
  // analogSetPinAttenuation(BAT_PIN, ADC_11db);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  configTzTime("IST-5:30", "pool.ntp.org", "time.google.com");   // India time
  // Internet time is real UTC, so show it as India time. (The phone sends local time; see loop.)
  sntp_set_time_sync_notification_cb([](struct timeval *) { setenv("TZ", "IST-5:30", 1); tzset(); });
  watch.setConnectionCallback([](bool up) { btUp = up; btChanged = true; });
  watch.setNotificationCallback([](Notification n) {
    btMsg = n.app + ": " + (n.title.length() ? n.title + " - " : "") + n.message; btMsgNew = true;
  });
  watch.setRingerCallback([](String caller, bool ringing) {
    if (ringing) { btMsg = "Call: " + caller; btMsgNew = true; } else btRingOff = true;
  });
  watch.begin();
  server.on("/", [] { sendPage(""); });
  server.on("/send", handleSend);
  server.begin();
  randomSeed(esp_random());
  uint32_t now = millis();
  blinkAt = now + 1500; lookAt = now + 1000; moodAt = now + 5000; lastTouch = now;
}

void loop() {
  uint32_t now = millis();
  server.handleClient();
  watch.loop();

  // ---- Bluetooth events ----
  if (btChanged) {
    btChanged = false;
    if (btUp) {                                     // phone came near: wake up happy
      lastTouch = now; awakeUntil = now + MIN; setMood(HAPPY, 3000);
      phoneTimeFix = now + 8000;
      Serial.println("bt: phone connected");
    } else {                                        // phone left: sad, then sleep in 5 s
      setMood(SLEEPY, 4000);
      lastTouch = now - (SLEEP_AFTER - 5000);
      Serial.println("bt: phone gone");
    }
  }
  if (btMsgNew) { btMsgNew = false; showMessage(btMsg); }
  if (btRingOff) { btRingOff = false; if (msg.startsWith("Call: ")) msgDue = false; }
  // The phone sets the clock to its LOCAL time a few seconds after connecting, so show that
  // as-is (UTC0). If Wi-Fi is up, ask for internet time again; its callback switches back to IST.
  // ponytail: guesses the phone has synced by 8 s; if the clock is 5:30 off, raise this delay
  if (phoneTimeFix && now > phoneTimeFix) {
    phoneTimeFix = 0;
    setenv("TZ", "UTC0", 1); tzset();
    if (WiFi.status() == WL_CONNECTED) esp_sntp_restart();
  }

  struct tm tnow;
  bool timeOk = getLocalTime(&tnow, 0);
  bool night = timeOk && (tnow.tm_hour >= NIGHT_FROM || tnow.tm_hour < NIGHT_TO);
  if (wasNight && !night) { lastTouch = now; setMood(HAPPY, 3000); Serial.println("good morning"); }
  wasNight = night;

  bool asleep = focus == OFF && !waterDue && !msgDue && now >= clockEnd &&
                ((night && now > awakeUntil) || now - lastTouch > SLEEP_AFTER);
  static bool wasAsleep = false;
  if (asleep != wasAsleep) {
    oled.setContrast(asleep ? 1 : 255);            // dim while sleeping
    Serial.println(asleep ? "sleeping" : "awake");
    wasAsleep = asleep;
  }

  // ---- touch ----
  bool t = digitalRead(TOUCH) == HIGH;
  if (t && !touching) {
    touching = true; held1 = held3 = false; touchStart = now; lastTouch = now;
    swallow = asleep;                               // the touch that wakes it does nothing else
    if (asleep) { awakeUntil = now + MIN; setMood(SURPRISED, 1200); Serial.println("touch: wake up"); }
  }
  if (t && touching && !swallow) {
    if (!held1 && now - touchStart > 1000) held1 = true;
    if (!held3 && now - touchStart > 3000) {        // hold 3 s: focus timer on/off
      held3 = true;
      if (focus == OFF) { focus = WORK; focusEnd = now + FOCUS_LEN; autoMood = false; setMood(NORMAL, 0); infoEnd = now + 2500; Serial.println("focus: start"); }
      else { focus = OFF; autoMood = true; setMood(SURPRISED, 1200); Serial.println("focus: cancelled"); }
    }
  }
  if (!t && touching) {
    touching = false;
    if (swallow) {
    } else if (held1 && !held3) {                   // hold 1-3 s: automatic moods
      autoMood = true; setMood(NORMAL, 0); moodAt = now + 3000; Serial.println("touch: auto moods");
    } else if (!held1 && now - touchStart > 30) {
      if (waterDue) { waterDue = false; waterAt = now + WATER_EVERY; setMood(HAPPY, 2500); Serial.println("touch: water done"); }
      else if (msgDue) { msgDue = false; setMood(HAPPY, 2000); Serial.println("touch: message read"); }
      else if (tapPending && now - lastTap < TAP_GAP) { tapPending = false; clockEnd = now + 5000; Serial.println("touch: clock"); }
      else { tapPending = true; lastTap = now; }
    }
  }
  if (tapPending && now - lastTap >= TAP_GAP) {     // single tap
    tapPending = false; clockEnd = 0;
    if (focus != OFF) infoEnd = now + 2500;         // in focus: show time left
    else {
      autoMood = false; blinkStart = now;
      setMood((Mood)((mood + 1) % MOODS), 0);
      Serial.printf("touch: tap -> %s\n", NAMES[mood]);
    }
  }

  // ---- focus timer ----
  if (focus == WORK && now > focusEnd) { focus = CHEER; focusEnd = now + 4000; setMood(LOVE, 0); Serial.println("focus: done!"); }
  if (focus == CHEER && now > focusEnd) { focus = BREAK; focusEnd = now + BREAK_LEN; setMood(HAPPY, 0); }
  if (focus == BREAK && now > focusEnd) { focus = OFF; autoMood = true; setMood(NORMAL, 0); lastTouch = now; Serial.println("focus: break over"); }

  // ---- reminders, battery, logs ----
  if (!waterDue && now > waterAt) {
    if (night || focus == WORK) waterAt = now + MIN;   // not at night or mid-focus: check again later
    else { waterDue = true; Serial.println("water reminder"); }
  }
  static uint32_t lastBat = 0;
  // Enable readBattery() only after connecting a verified battery divider.
  static bool online = false;
  if (!online && WiFi.status() == WL_CONNECTED) {
    online = true;
    MDNS.begin("deskbuddy");
    MDNS.addService("http", "tcp", 80);
    Serial.printf("wifi: connected, open http://deskbuddy.local or http://%s\n", WiFi.localIP().toString().c_str());
  }

  // ---- eyes behaviour ----
  if (now > blinkAt) { blinkStart = now; blinkAt = now + random(2000, 6000); }
  if (now > lookAt) {
    bool centre = random(3) == 0;
    tx = centre ? 0 : random(-16, 17);
    ty = centre ? 0 : random(-9, 10);
    if (focus == WORK) { tx = random(-4, 5); ty = 7; }   // focused: looking down at "work"
    lookAt = now + random(1200, 4000);
  }
  if (moodEnd && now > moodEnd) { setMood(focus == BREAK ? HAPPY : NORMAL, 0); }
  if (autoMood && !asleep && now > moodAt) {
    setMood((Mood)random(1, MOODS), random(0, 2) ? 2500 : 4000);
    moodAt = now + random(7000, 14000);
  }
  lx += (tx - lx) * 0.25f;
  ly += (ty - ly) * 0.25f;
  float bt = (now - blinkStart) / 160.0f;
  float open = bt < 1 ? fabsf(1 - 2 * bt) : 1;

  // ---- draw: the most important screen wins ----
  oled.clearBuffer();
  if (waterDue)                          drawWater(now);
  else if (msgDue)                       drawMessage(now);
  else if (now < clockEnd)               drawClock();
  else if (focus != OFF && now < infoEnd) drawFocusInfo(now);
  else if (asleep)                       drawSleeping(now);
  else {
    if (batPct >= 0 && batPct < 20 && (now / 700) % 2) drawBatteryIcon(0, 0, batPct);
    int bounce = focus == CHEER ? ((now / 150) % 2) * 4 : 0;
    drawEye(64 - 23 + lx, 32 + ly - bounce, true, open, focus == WORK);
    drawEye(64 + 23 + lx, 32 + ly - bounce, false, open, focus == WORK);
    if (focus == WORK || focus == BREAK) {        // thin progress line along the bottom
      uint32_t len = focus == WORK ? FOCUS_LEN : BREAK_LEN;
      uint32_t left = focusEnd > now ? focusEnd - now : 0;
      oled.drawHLine(0, 63, 128 - 128 * left / len);
    }
  }
  oled.sendBuffer();
  delay(15);
}
