#include <Wire.h>
#include <SPI.h>
#include <MPU6050.h>

// ================= PIN =================
#define SDA_PIN D2
#define SCL_PIN D1

#define DIN_PIN D7
#define CS_PIN  D8
#define CLK_PIN D5

#define MODE_PIN D4
// =======================================

MPU6050 mpu;

float filteredTilt = 0;
float waterLevelSmooth[8] = {3,3,3,3,3,3,3,3};
unsigned long lastUpdate = 0;

// ================= MAX7219 =================
void sendCommand(byte address, byte data) {
  digitalWrite(CS_PIN, LOW);
  SPI.transfer(address);
  SPI.transfer(data);
  digitalWrite(CS_PIN, HIGH);
}

void setupMAX7219() {
  sendCommand(0x0C, 0x01); // normal mode
  sendCommand(0x0F, 0x00); // display test off
  sendCommand(0x0B, 0x07); // scan all rows
  sendCommand(0x0A, 0x00); // brightness (0-15)
  sendCommand(0x09, 0x00); // no decode
}

void clearMatrix() {
  for (int i = 1; i <= 8; i++) {
    sendCommand(i, 0x00);
  }
}

void showSmile() {

  byte smile[8] = {
    B00111100,
    B01000010,
    B10100101,
    B10000001,
    B10100101,
    B10011001,
    B01000010,
    B00111100
  };

  byte rotated[8] = {0};

  // Rotate 90° counter-clockwise
  for (int x = 0; x < 8; x++) {
    for (int y = 0; y < 8; y++) {
      if (smile[y] & (1 << x)) {
        rotated[7 - x] |= (1 << y);
      }
    }
  }

  for (int i = 0; i < 8; i++) {
    sendCommand(i + 1, rotated[i]);
  }
}


// ================= SETUP =================
void setup() {

  Serial.begin(115200);
  Serial.println("Starting...");

  Wire.begin(SDA_PIN, SCL_PIN);
  mpu.initialize();

  pinMode(MODE_PIN, INPUT_PULLUP);

  if (mpu.testConnection()) {
    Serial.println("MPU6050 connected.");
  } else {
    Serial.println("MPU6050 NOT connected!");
  }

  pinMode(CS_PIN, OUTPUT);
  SPI.begin();

  setupMAX7219();
  clearMatrix();
}

// ================= WATER =================
float yawAngle = 0;
float yawOffset = 0;
bool calibrated = false;
float waterAngle = 0;
float waterVelocity = 0;

void showWaterLevel() {

  if (!calibrated) {
      yawOffset = yawAngle;
      calibrated = true;
  }

  float correctedYaw = yawAngle - yawOffset;

  // ===== SPRING SLOSH EFFECT =====
  float stiffness = 0.08;   // kekuatan pegas
  float damping   = 0.90;   // redaman

  float force = (correctedYaw - waterAngle) * stiffness;

  waterVelocity += force;
  waterVelocity *= damping;

  waterAngle += waterVelocity;
  //=================================

  static unsigned long lastTime = millis();
  unsigned long now = millis();
  float dt = (now - lastTime) / 1000.0;
  lastTime = now;

  int16_t gx, gy, gz;
  mpu.getRotation(&gx, &gy, &gz);

  // Gyro sensitivity default = 131 LSB per °/s
  float gyroZ = gz / 131.0;   // deg/sec

  // Integrasi jadi sudut
  yawAngle += gyroZ * dt;

  // Batasi sudut agar tidak overflow
  if (yawAngle > 180) yawAngle -= 360;
  if (yawAngle < -180) yawAngle += 360;

  float angleRad = (waterAngle + 90.0) * PI / 180.0;

  float dirX = cos(angleRad);
  float dirY = sin(angleRad);

  byte rowData[8] = {0};

  for (int x = 0; x < 8; x++) {
    for (int y = 0; y < 8; y++) {

      float dx = x - 3.5;
      float dy = y - 3.5;

      float dot = dx * dirX + dy * dirY;

      if (dot > 0) {
        rowData[x] |= (1 << y);
      }
    }
  }

  for (int r = 0; r < 8; r++) {
    sendCommand(r + 1, rowData[r]);
  }

}


// ================= LOOP =================
void loop() {
   if (digitalRead(MODE_PIN) == LOW) {   // aktif saat ke GND
    showSmile();
    return;
  }

  if (millis() - lastUpdate > 30) {
    lastUpdate = millis();
    showWaterLevel();
  }
}
