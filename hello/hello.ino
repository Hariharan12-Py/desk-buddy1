// Step 1: board test for ESP32-C3 Super Mini. Blinks the small blue LED and says hello.
const int LED = 8;   // onboard LED is on GPIO8, and it turns ON when the pin is LOW
void setup() {
  Serial.begin(115200);
  pinMode(LED, OUTPUT);
}
void loop() {
  digitalWrite(LED, LOW);  delay(300);
  digitalWrite(LED, HIGH); delay(700);
  Serial.println("Desk Buddy alive!");
}
