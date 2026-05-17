#include "decision.h"
#include "config.h"

// State internal decision engine
OperationMode currentMode = MODE_AUTO;
bool overheating = false;
bool wifiConnected = false;
bool forecastRain = false;
int forecastRainProbability = 0;

void decisionInit() {
  currentMode = MODE_AUTO;
  overheating = false;
  wifiConnected = false;
  forecastRain = false;
  forecastRainProbability = 0;
  Serial.println("[DECISION] Engine siap, mode: AUTO");
}

void decisionSetMode(OperationMode newMode) {
  currentMode = newMode;
  Serial.printf("[DECISION] Mode diubah ke: %s\n",
    (newMode == MODE_AUTO) ? "AUTO" : "MANUAL");
}

void decisionSetForecast(bool willRain, int probability) {
  forecastRain = willRain;
  forecastRainProbability = probability;
}

void decisionSetWifiStatus(bool connected) {
  wifiConnected = connected;
}

bool decisionManualOverride(int targetAngle, SensorData currentSensors) {
  // RULE 1: LOCAL IS KING — hujan = tolak perintah buka
  if (!IGNORE_RAIN_OVERRIDE && currentSensors.isRaining && targetAngle == SERVO_OPEN) {
    Serial.println("[DECISION] Manual override DITOLAK — hujan terdeteksi, atap tetap TUTUP");
    return false;
  }

  currentMode = MODE_MANUAL;
  // Langsung gerak tanpa hysteresis (user sudah sadar mau gerak)
  if (targetAngle == SERVO_OPEN) {
    servoForceOpen();
  } else {
    servoSweepClose();
  }
  Serial.printf("[DECISION] Manual override DITERIMA — target: %d derajat\n", targetAngle);
  return true;
}

bool decisionGetForecastRain() {
  return forecastRain;
}

SystemStatus decisionProcess(SensorData data) {
  SystemStatus status;
  status.sensors = data;
  status.mode = currentMode;
  status.wifiConnected = wifiConnected;
  status.forecastRain = forecastRain;
  status.forecastRainProbability = forecastRainProbability;

  // ==========================================================================
  // RULE 1: LOCAL IS KING — Hujan fisik = TUTUP ATAP (tidak bisa di-override)
  // ==========================================================================
  // Rain sensor mendeteksi air secara langsung di plate sensor.
  // Ini data paling akurat yang kita punya — lebih akurat dari API cuaca,
  // lebih akurat dari prediksi, dan lebih penting dari perintah manual.
  // AUTO mode: hujan SELALU paksa tutup (instan, skip hysteresis)
  // MANUAL mode: hujan tutup hanya kalau IGNORE_RAIN_OVERRIDE=false
  bool rainShouldClose = data.isRaining &&
    (currentMode == MODE_AUTO || !IGNORE_RAIN_OVERRIDE);

  if (rainShouldClose) {
    servoForceClose();

    // RULE 4: ANTI-OVEN EFFECT
    // Kalau atap tertutup (karena hujan) TAPI suhu di dalam greenhouse > 33°C,
    // tanaman bisa "matang" seperti di dalam oven.
    // Kita TIDAK boleh buka atap (masih hujan!), tapi kita BISA kasih warning.
    if (!data.sensorError && data.temperature > TEMP_OVERHEAT) {
      overheating = true;
      Serial.printf("[WARNING] ANTI-OVEN! Hujan tapi suhu %.1f C > %.1f C!\n",
        data.temperature, TEMP_OVERHEAT);
    } else {
      overheating = false;
    }
  }
  // ==========================================================================
  // Tidak hujan secara fisik — keputusan berdasarkan prioritas
  // ==========================================================================
  else {
    overheating = false;

    // Kalau mode MANUAL, keputusan sudah di-handle oleh decisionManualOverride()
    // Jadi di sini kita hanya proses kalau mode AUTO
    if (currentMode == MODE_AUTO) {
      // Mode AUTO: atap BUKA secara default.
      // Hanya tutup kalau prediksi cuaca akan hujan (probabilitas >= 60%).
      // Sensor hujan fisik sudah ditangani di blok atas.
      if (forecastRain) {
        servoSetTarget(SERVO_CLOSED);
        Serial.printf("[DECISION] Tutup atap — prediksi hujan %d%%\n",
          forecastRainProbability);
      } else {
        servoSetTarget(SERVO_OPEN);
      }
    }
  }

  // Update servo (hysteresis timer dicek di dalam servoUpdate)
  servoUpdate();

  // Kipas otomatis: nyala saat overheating (kalau mode AUTO)
  fanUpdateAuto(overheating);

  // Isi status output
  status.roofState = servoGetState();
  status.roofAngle = servoGetCurrentAngle();
  status.overheating = overheating;
  status.fanOn = fanIsOn();
  status.fanMode = fanGetMode();

  return status;
}
