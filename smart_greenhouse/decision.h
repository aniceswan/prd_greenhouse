#ifndef DECISION_H
#define DECISION_H

#include "sensors.h"
#include "servo_control.h"
#include "fan_control.h"

// Mode operasi sistem
enum OperationMode {
  MODE_AUTO,    // Otomatis berdasarkan sensor + prediksi cuaca
  MODE_MANUAL   // Manual dari perintah user via Supabase
};

// Status lengkap sistem pada satu titik waktu
struct SystemStatus {
  SensorData sensors;           // Data dari semua sensor
  RoofState roofState;          // Status atap (OPEN/CLOSED/TRANSITIONING)
  int roofAngle;                // Sudut servo saat ini (0-180)
  OperationMode mode;           // Mode operasi (AUTO/MANUAL)
  bool overheating;             // true = anti-oven warning aktif
  bool wifiConnected;           // true = WiFi terhubung
  bool forecastRain;            // true = prediksi cuaca akan hujan
  int forecastRainProbability;  // Probabilitas hujan dari Open-Meteo (%)
  bool fanOn;                   // true = kipas menyala
  FanMode fanMode;              // AUTO atau MANUAL
};

// Inisialisasi decision engine (panggil sekali di setup())
void decisionInit();

// Proses keputusan berdasarkan data sensor
// Ini adalah "otak" sistem — menentukan buka/tutup atap
// Return: SystemStatus lengkap
SystemStatus decisionProcess(SensorData sensorData);

// Set mode operasi (dipanggil saat ada perintah manual dari Supabase)
void decisionSetMode(OperationMode newMode);

// Set data forecast (dipanggil setelah berhasil fetch Open-Meteo)
void decisionSetForecast(bool willRain, int probability);

// Set status WiFi (dipanggil dari wifi_manager)
void decisionSetWifiStatus(bool connected);

// Override manual: gerakkan servo langsung tanpa hysteresis
// Return false kalau di-block oleh Rule 1 (hujan = tetap tutup)
bool decisionManualOverride(int targetAngle, SensorData currentSensors);

// Getter forecast rain (untuk dipakai di main loop saat switch ke AUTO)
bool decisionGetForecastRain();

#endif
