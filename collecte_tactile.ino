const int pins[4] = {4, 13, 14, 27};

void setup() {
  Serial.begin(115200);
}

void loop() {
  for (int i = 0; i < 4; i++) {
    Serial.print(touchRead(pins[i]));
    Serial.print(i < 3 ? "," : "\n");
  }
  delay(20);
}