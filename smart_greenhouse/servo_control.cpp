#include "servo_control.h"
#include "config.h"
#include <ESP32Servo.h>

// Object servo
Servo roofServo;

// State tracking
int currentAngle = SERVO_CLOSED;     // Posisi servo saat ini (mulai dari TUTUP)
int pendingAngle = SERVO_CLOSED;     // Target yang sedang menunggu hysteresis
unsigned long lastChangeRequest = 0; // Waktu terakhir target berubah
RoofState state = ROOF_CLOSED;       // Status atap saat ini

// Gerakkan servo perlahan dari sudut asal ke sudut tujuan
// 8ms per derajat → full 180° ~1.4 detik
static void servoSweep(int fromAngle, int toAngle) {
  int step = (toAngle > fromAngle) ? 1 : -1;
  for (int pos = fromAngle; pos != toAngle; pos += step) {
    roofServo.write(pos);
    delay(8);
  }
  roofServo.write(toAngle);
}

void servoInit() {
  roofServo.attach(PIN_SERVO);

  // Failsafe: posisi awal TUTUP
  roofServo.write(SERVO_CLOSED);
  currentAngle = SERVO_CLOSED;
  pendingAngle = SERVO_CLOSED;
  state = ROOF_CLOSED;

  Serial.println("[SERVO] Inisialisasi selesai, posisi awal: TUTUP (0°)");
}

void servoSetTarget(int newTarget) {
  // Clamp ke range valid (0-180)
  newTarget = constrain(newTarget, 0, 180);

  // Kalau target baru BERBEDA dari yang sedang pending → reset timer hysteresis
  // Ini yang mencegah jitter: kalau kondisi berubah-ubah terus dalam 60 detik,
  // servo tidak akan bergerak sampai kondisi STABIL selama 60 detik penuh
  if (newTarget != pendingAngle) {
    pendingAngle = newTarget;
    lastChangeRequest = millis();

    if (newTarget != currentAngle) {
      state = ROOF_TRANSITIONING;
      Serial.printf("[SERVO] Target baru: %d derajat — tunggu hysteresis %d detik\n",
        newTarget, HYSTERESIS_DELAY / 1000);
    }
  }
}

bool servoUpdate() {
  // Kalau pending == current, tidak ada yang perlu dilakukan
  if (pendingAngle == currentAngle) {
    return false;
  }

  // Cek apakah sudah lewat waktu hysteresis (60 detik)
  // Menggunakan aritmetika unsigned → otomatis handle millis() overflow (~49 hari)
  if (millis() - lastChangeRequest >= HYSTERESIS_DELAY) {
    // Hysteresis tercapai! Gerakkan servo
    servoSweep(currentAngle, pendingAngle);
    currentAngle = pendingAngle;

    state = (currentAngle == SERVO_OPEN) ? ROOF_OPEN : ROOF_CLOSED;

    Serial.printf("[SERVO] >>> BERGERAK ke %d derajat — status: %s\n",
      currentAngle,
      (state == ROOF_OPEN) ? "BUKA" : "TUTUP"
    );

    return true;
  }

  return false;  // Masih menunggu hysteresis
}

int servoGetCurrentAngle() {
  return currentAngle;
}

RoofState servoGetState() {
  return state;
}

bool servoForceClose() {
  if (currentAngle == SERVO_CLOSED && state == ROOF_CLOSED) return false;
  currentAngle = SERVO_CLOSED;
  pendingAngle = SERVO_CLOSED;
  state = ROOF_CLOSED;
  roofServo.write(SERVO_CLOSED);
  Serial.println("[SERVO] >>> TUTUP INSTAN (hujan / emergency)");
  return true;
}

bool servoForceOpen() {
  if (currentAngle == SERVO_OPEN && state == ROOF_OPEN) return false;
  servoSweep(currentAngle, SERVO_OPEN);
  currentAngle = SERVO_OPEN;
  pendingAngle = SERVO_OPEN;
  state = ROOF_OPEN;
  Serial.println("[SERVO] >>> BUKA");
  return true;
}

bool servoSweepClose() {
  if (currentAngle == SERVO_CLOSED && state == ROOF_CLOSED) return false;
  servoSweep(currentAngle, SERVO_CLOSED);
  currentAngle = SERVO_CLOSED;
  pendingAngle = SERVO_CLOSED;
  state = ROOF_CLOSED;
  Serial.println("[SERVO] >>> TUTUP");
  return true;
}
