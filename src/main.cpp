// G-mètre pour Waveshare ESP32-S3-Matrix : le point part du côté où on se sent poussé.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "ble.h"
#include "gmath.h"
#include "releve.h"

constexpr float FULL_G = 0.7f;      // bord de la matrice ; baisser pour un point plus sensible
constexpr uint8_t BRIGHTNESS = 60;  // sur 255 ; la matrice chauffe et éblouit si on monte trop
constexpr uint8_t IMU = 0x6B;
constexpr uint8_t BOOT = 0;         // bouton BOOT : lance et arrête l'enregistrement ; gardé 5 s : oublie le M5Dial
constexpr uint32_t FORGET_MS = 5000;
constexpr int REC_EVERY = 3;        // une mesure sur trois, soit ~19 par seconde : 1 h de mémoire

Adafruit_NeoPixel leds(64, 14, NEO_RGB + NEO_KHZ800);
GMeter meter;
const esp_partition_t *mem;
uint32_t recNext = 0, recMax = 0;
bool recording = false;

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
      && imuWrite(0x03, 0x16)                 // CTRL2 : ±4 g
      && imuWrite(0x04, 0x56)                 // CTRL3 : ±512 °/s ; les deux capteurs passent à 112 Hz
      && imuWrite(0x06, 0x33)                 // CTRL5 : passe-bas 3,63 % de 112 Hz = 4 Hz sur les deux, coupe les vibrations
      && imuWrite(0x08, 0x03);                // CTRL7 : accéléromètre et gyroscope
}

// raw : mesures brutes ; a en g, w en rad/s
bool readImu(int16_t (&raw)[6], V3 &a, V3 &w) {
  if (!imuRead(0x35, reinterpret_cast<uint8_t *>(raw), sizeof raw)) return false;  // petit-boutiste, comme l'ESP32
  a = mul({float(raw[0]), float(raw[1]), float(raw[2])}, 1 / 8192.0f);
  w = mul({float(raw[3]), float(raw[4]), float(raw[5])}, DEG_TO_RAD / 64);
  return true;
}

void recInit() {
  pinMode(BOOT, INPUT_PULLUP);
  mem = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!mem) return;
  recMax = mem->size / sizeof(Rec);
  recNext = firstFree(recMax, [](uint32_t i) {
    uint32_t ms = 0;  // lecture ratée : emplacement tenu pour occupé, on n'écrit pas par-dessus
    esp_partition_read(mem, i * sizeof(Rec), &ms, sizeof ms);
    return ms != UINT32_MAX;
  });
}

// Écrit directement en mémoire flash : couper le contact ne perd rien. S'arrête quand elle est pleine.
void recUpdate(const int16_t (&raw)[6], float right, float front) {
  static bool was = false;
  static int skip = 0;
  static uint32_t since = 0;
  const bool pressed = !digitalRead(BOOT);
  if (pressed && !was) since = millis();
  if (!pressed && was) {  // au relâcher, pour reconnaître l'appui long
    if (millis() - since < FORGET_MS) recording = !recording;
    else bleForget();
  }
  was = pressed;
  if (recNext >= recMax) recording = false;
  if (!recording || ++skip < REC_EVERY) return;
  skip = 0;
  Rec r{millis(), {}, int16_t(lroundf(right * 1000)), int16_t(lroundf(front * 1000))};
  memcpy(r.raw, raw, sizeof r.raw);
  if (esp_partition_write(mem, recNext++ * sizeof(Rec), &r, sizeof r) != ESP_OK) recording = false;
}

// Croix violette : capteur muet.
void showError() {
  leds.clear();
  for (int i = 0; i < 8; i++) {
    leds.setPixelColor(i * 9, 20, 0, 20);
    leds.setPixelColor(i * 7 + 7, 20, 0, 20);
  }
  leds.show();
  sendLive(SENSOR_ERROR);
}

// Barre bleue sur le bord haut de l'image : elle montre aussi dans quel sens monter la carte.
void showCalibration() {
  leds.clear();
  for (int c = 0; c <= meter.n * 8 / CAL_SAMPLES; c++) leds.setPixelColor(c, 0, 0, BRIGHTNESS);
  leds.show();
  sendLive(CALIBRATING);
}

// La matrice se remplit de bleu, depuis le haut : mise à jour reçue du M5Dial, ne pas débrancher.
void showUpdate(float part) {
  leds.clear();
  for (int i = 0; i < part * 64; i++) leds.setPixelColor(i, 0, 0, BRIGHTNESS);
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
  if (recording) leds.setPixelColor(0, 0, 0, BRIGHTNESS);  // coin bleu : ça enregistre
  leds.show();
  const float s = meter.imageToCar();
  sendLive(READY, s * right, s * front);
}

// Un firmware reçu du M5Dial n'est gardé qu'après 10 s de marche (loop) : s'il plante avant, le chargeur de démarrage
// remet l'ancien. Sans ça, Arduino le valide avant setup().
extern "C" bool verifyRollbackLater() { return true; }

void setup() {
  leds.begin();
  leds.show();
  bleInit();
  Wire.begin(11, 12, 400000);
  while (!imuInit()) { showError(); delay(500); }
  delay(200);  // démarrage du gyroscope : 150 ms + 3 mesures
  recInit();
}

void loop() {
  static uint32_t last = micros();
  static bool kept = false;
  if (!kept && millis() > 10000) { kept = true; esp_ota_mark_app_valid_cancel_rollback(); }
  int16_t raw[6];
  V3 a, w;
  if (!readImu(raw, a, w)) showError();
  else {
    const uint32_t now = micros();
    meter.update(a, w, (now - last) * 1e-6f);
    last = now;
    const float part = bleUpdate();
    if (part >= 0) showUpdate(part);
    else if (meter.ready) {
      const float right = meter.feltRight(a), front = meter.feltFront(a);
      recUpdate(raw, right, front);
      showDot(right, front);
    } else showCalibration();
  }
  delay(16);
}
