// Finds which pin the touch sensor's I/O wire is on: prints any pin that goes HIGH.
const int PINS[] = {0, 1, 2, 3, 4, 5, 6, 7, 10, 20, 21};
const int N = sizeof(PINS) / sizeof(PINS[0]);
int last[N];
void setup() {
  Serial.begin(115200);
  for (int i = 0; i < N; i++) { pinMode(PINS[i], INPUT_PULLDOWN); last[i] = 0; }
}
void loop() {
  for (int i = 0; i < N; i++) {
    int v = digitalRead(PINS[i]);
    if (v != last[i]) { Serial.printf("pin %d -> %s\n", PINS[i], v ? "HIGH (touched)" : "LOW"); last[i] = v; }
  }
  delay(10);
}
