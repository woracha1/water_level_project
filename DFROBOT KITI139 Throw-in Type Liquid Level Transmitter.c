/*
 * Water Level Sensor - Arduino Mega + DFRobot SEN0262
 * Gravity: Analog Current to Voltage Converter (4~20mA)
 *
 * วงจร (ตาม wiring diagram):
 *   Power Supply (+) --> Sensor (+)
 *   Sensor (4-20mA output) --> SEN0262 (+) terminal
 *   SEN0262 (-) terminal --> Power Supply (-)
 *   SEN0262 analog output (A pin) --> Arduino A0
 *   SEN0262 VCC --> Arduino 3.3V หรือ 5V
 *   SEN0262 GND --> Arduino GND
 *
 * SEN0262 แปลง 0-25mA -> 0-3V (internal 120Ω resistor)
 * สูตร: V = I * 120  ดังนั้น I(mA) = V(mV) / 120
 *
 * Calibration data:
 *   0  cm = 3.99 mA  (ไม่ได้จุ่มน้ำ)
 *   5  cm = 4.18 mA
 *   10 cm = 4.39 mA
 *   13 cm = 4.48 mA
 */

// ==================== CONFIG ====================

// Pin ที่ต่อกับ SEN0262 analog output
const int SENSOR_PIN = A0;

// ADC reference voltage ของ Arduino Mega (5.0V)
// ถ้า SEN0262 ต่อ VCC=3.3V และใช้ analogReference(EXTERNAL) ให้แก้เป็น 3.3
const float VREF = 5.0;

// Internal resistor ของ SEN0262 = 120Ω
const float SHUNT_OHMS = 120.0;

// จำนวน sample ต่อครั้งสำหรับ median filter (ต้องเป็นเลขคี่)
const int NUM_SAMPLES = 51;

// Moving average window (เก็บค่า mA ล่าสุดกี่ค่า)
const int MA_WINDOW = 10;

// interval อ่านค่า (milliseconds)
const unsigned long READ_INTERVAL = 1000;

// threshold เตือน (cm) ตั้งเป็น -1 เพื่อปิด
const float ALERT_LEVEL_HIGH = 12.0;
const float ALERT_LEVEL_LOW  = 1.0;

// Pin LED/Buzzer แจ้งเตือน (ตั้งเป็น -1 เพื่อไม่ใช้)
const int ALERT_PIN = 13;

// ==================== CALIBRATION TABLE ====================
// { ระดับน้ำ (cm), ค่า current (mA) }

struct CalPoint {
  float level_cm;
  float current_mA;
};

const int CAL_SIZE = 4;
const CalPoint calibration[CAL_SIZE] = {
  {  0.0, 4.20 },
  {  6.0, 4.36 },
  { 10, 4.51 },
  { 12.6, 4.59}
};

// ==================== GLOBAL ====================
unsigned long lastReadTime = 0;
float currentLevel_cm = 0.0;
float currentMA = 0.0;

// Moving average buffer
float maBuffer[10];
int maIndex = 0;
int maCount = 0;

// ==================== SETUP ====================
void setup() {
  Serial.begin(9600);

  if (ALERT_PIN >= 0) {
    pinMode(ALERT_PIN, OUTPUT);
    digitalWrite(ALERT_PIN, LOW);
  }

  Serial.println("=== Water Level Sensor Ready (SEN0262) ===");
  Serial.print("Sensor Pin: A");
  Serial.println(SENSOR_PIN - A0);
  Serial.print("VREF: ");
  Serial.print(VREF);
  Serial.println("V  |  Shunt: 120Ohm (internal SEN0262)");
  Serial.println("Format: Time(ms) | Current(mA) | Level(cm)");
  Serial.println("-------------------------------------------");
}

// ==================== LOOP ====================
void loop() {
  unsigned long now = millis();

  if (now - lastReadTime >= READ_INTERVAL) {
    lastReadTime = now;

    currentMA = readCurrentMA();
    currentLevel_cm = currentToLevel(currentMA);

    printResult(now, currentMA, currentLevel_cm);
    checkAlert(currentLevel_cm);
  }
}

// ==================== FUNCTIONS ====================

/**
 * เรียง array int (insertion sort) สำหรับ median
 */
void sortArray(int* arr, int n) {
  for (int i = 1; i < n; i++) {
    int key = arr[i];
    int j = i - 1;
    while (j >= 0 && arr[j] > key) {
      arr[j + 1] = arr[j];
      j--;
    }
    arr[j + 1] = key;
  }
}

/**
 * อ่านค่า current (mA) จาก SEN0262
 * ใช้ Median filter กรอง spike ออก
 * แล้วผ่าน Moving average อีกชั้นเพื่อให้นิ่ง
 */
float readCurrentMA() {
  // --- Median filter ---
  int samples[NUM_SAMPLES];
  for (int i = 0; i < NUM_SAMPLES; i++) {
    samples[i] = analogRead(SENSOR_PIN);
    delayMicroseconds(200);
  }
  sortArray(samples, NUM_SAMPLES);
  float medianADC = samples[NUM_SAMPLES / 2];  // ค่ากลาง

  // ADC -> Voltage -> Current
  float voltage = (medianADC / 1023.0) * VREF;
  float rawMA = (voltage / SHUNT_OHMS) * 1000.0;

  // --- Moving average ---
  maBuffer[maIndex] = rawMA;
  maIndex = (maIndex + 1) % MA_WINDOW;
  if (maCount < MA_WINDOW) maCount++;

  float sum = 0;
  for (int i = 0; i < maCount; i++) sum += maBuffer[i];
  return sum / maCount;
}

/**
 * แปลง current (mA) -> ระดับน้ำ (cm)
 * ใช้ piecewise linear interpolation จาก calibration table
 */
float currentToLevel(float mA) {
  // ต่ำกว่าจุด cal ต่ำสุด -> extrapolate
  if (mA <= calibration[0].current_mA) {
    float slope = (calibration[1].level_cm - calibration[0].level_cm)
                / (calibration[1].current_mA - calibration[0].current_mA);
    return calibration[0].level_cm + slope * (mA - calibration[0].current_mA);
  }

  // สูงกว่าจุด cal สูงสุด -> extrapolate
  if (mA >= calibration[CAL_SIZE - 1].current_mA) {
    int last = CAL_SIZE - 1;
    float slope = (calibration[last].level_cm - calibration[last - 1].level_cm)
                / (calibration[last].current_mA - calibration[last - 1].current_mA);
    return calibration[last].level_cm + slope * (mA - calibration[last].current_mA);
  }

  // Interpolate ระหว่างจุด
  for (int i = 0; i < CAL_SIZE - 1; i++) {
    if (mA >= calibration[i].current_mA && mA <= calibration[i + 1].current_mA) {
      float t = (mA - calibration[i].current_mA)
              / (calibration[i + 1].current_mA - calibration[i].current_mA);
      return calibration[i].level_cm + t * (calibration[i + 1].level_cm - calibration[i].level_cm);
    }
  }
  return -1.0;
}

/**
 * ตรวจสอบ alert
 */
void checkAlert(float level) {
  bool alert = false;
  if (ALERT_LEVEL_HIGH >= 0 && level >= ALERT_LEVEL_HIGH) {
    Serial.println("  *** ALERT: Water level HIGH! ***");
    alert = true;
  }
  if (ALERT_LEVEL_LOW >= 0 && level <= ALERT_LEVEL_LOW && level >= 0) {
    Serial.println("  *** ALERT: Water level LOW! ***");
    alert = true;
  }
  if (ALERT_PIN >= 0) digitalWrite(ALERT_PIN, alert ? HIGH : LOW);
}

/**
 * แสดงผล Serial Monitor
 */
void printResult(unsigned long t, float mA, float level) {
  Serial.print(t);
  Serial.print(" ms | ");
  Serial.print(mA, 3);
  Serial.print(" mA | ");
  Serial.print(max(level, 0.0), 1);
  Serial.print(" cm [");
  int bars = (int)constrain(level, 0, 20);
  for (int i = 0; i < 20; i++) Serial.print(i < bars ? "#" : "-");
  Serial.println("]");
}
