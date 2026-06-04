#define DRIVE_PIN  9
#define ECHO_PIN   10

const float SOUND_SPEED = 1480.0; // ความเร็วเสียงในน้ำ m/s

void sendPulse() {
  for (int i = 0; i < 8; i++) {
    digitalWrite(DRIVE_PIN, HIGH);
    delayMicroseconds(2);
    digitalWrite(DRIVE_PIN, LOW);
    delayMicroseconds(3);
  }
}

float measureDepth() {
  sendPulse();

  unsigned long deadline = micros() + 30000UL;

  while (digitalRead(ECHO_PIN) == LOW) {
    if (micros() > deadline) return -1.0;
  }
  unsigned long echoStart = micros();

  while (digitalRead(ECHO_PIN) == HIGH) {
    if (micros() > deadline) return -1.0;
  }
  unsigned long tof = micros() - echoStart;

  return (tof * 1e-6 * SOUND_SPEED / 2.0) * 100.0; // cm
}

void setup() {
  Serial.begin(9600);
  pinMode(DRIVE_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(DRIVE_PIN, LOW);
  Serial.println("=== Test Start ===");
}

void loop() {
  float d = measureDepth();
  if (d > 0) {
    Serial.print("Depth: ");
    Serial.print(d, 1);
    Serial.println(" cm");
  } else {
    Serial.println("No echo");
  }
  delay(500);
}
