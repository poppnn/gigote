// G-mètre pour Waveshare ESP32-S3-Matrix : le point part du côté où on se sent poussé.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include "gmath.h"

constexpr float FULL_G = 0.7f;      // bord de la matrice ; baisser pour un point plus sensible
constexpr uint8_t BRIGHTNESS = 60;  // sur 255 ; la matrice chauffe et éblouit si on monte trop
constexpr uint8_t IMU = 0x6B;

Adafruit_NeoPixel leds(64, 14, NEO_RGB + NEO_KHZ800);
GMeter meter;

bool imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(IMU);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

bool imuRead(uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(IMU);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(IMU, len) != len) return false;
  Wire.readBytes(buf, len);
  return true;
}

bool imuInit() {
  uint8_t id = 0;
  if (!imuWrite(0x60, 0xB0)) return false;  // RESET
  delay(20);
  return imuRead(0x00, &id, 1) && id == 0x05  // WHO_AM_I
      && imuWrite(0x02, 0x40)                 // CTRL1 : adresse auto-incrémentée, petit-boutiste
      && imuWrite(0x03, 0x16)                 // CTRL2 : ±4 g, 125 Hz
      && imuWrite(0x06, 0x03)                 // CTRL5 : passe-bas 3,63 % de 125 Hz = 4,5 Hz, coupe les vibrations
      && imuWrite(0x08, 0x01);                // CTRL7 : accéléromètre seul
}

bool readAccel(V3 &a) {
  uint8_t b[6];
  if (!imuRead(0x35, b, 6)) return false;
  auto g = [&](int i) { return int16_t(b[i] | b[i + 1] << 8) / 8192.0f; };
  a = {g(0), g(2), g(4)};
  return true;
}

// Croix violette : capteur muet.
void showError() {
  leds.clear();
  for (int i = 0; i < 8; i++) {
    leds.setPixelColor(i * 9, 20, 0, 20);
    leds.setPixelColor(i * 7 + 7, 20, 0, 20);
  }
  leds.show();
}

// Barre bleue sur le bord haut de l'image : elle montre aussi dans quel sens monter la carte.
void showCalibration() {
  leds.clear();
  for (int c = 0; c <= meter.n * 8 / CAL_SAMPLES; c++) leds.setPixelColor(c, 0, 0, BRIGHTNESS);
  leds.show();
}

void showDot(float right, float front) {
  const float x = toPos(right, FULL_G), y = toPos(-front, FULL_G);
  const float k = fminf(1, hypotf(right, front) / FULL_G);  // vert -> rouge
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++) {
      const float b = BRIGHTNESS * share(r, y) * share(c, x);
      leds.setPixelColor(r * 8 + c, lroundf(b * k), lroundf(b * (1 - k)), 0);
    }
  leds.show();
}

void setup() {
  leds.begin();
  leds.show();
  Wire.begin(11, 12, 400000);
  while (!imuInit()) { showError(); delay(500); }
}

void loop() {
  static bool calibrated = false;
  V3 a;
  if (!readAccel(a)) showError();
  else if (calibrated) showDot(meter.feltRight(a), meter.feltFront(a));
  else { calibrated = meter.calibrate(a); showCalibration(); }
  delay(16);
}
