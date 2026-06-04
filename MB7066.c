#define PWM_PIN 2

void setup() {
  Serial.begin(9600);
  pinMode(PWM_PIN, INPUT);
  Serial.println("=== MB7066 PWM Test ===");
}

void loop() {
  unsigned long pulse = pulseIn(PWM_PIN, HIGH, 100000);
  
  if (pulse > 0) {
    float dist_cm = pulse / 58.0;
    Serial.print("Distance: ");
    Serial.print(dist_cm, 1);
    Serial.println(" cm");
  }
  delay(1000);
}
