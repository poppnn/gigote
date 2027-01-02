// Mêmes UUID et mêmes formats dans le M5Dial (m5dial-music, src/gmeter.cpp et src/accessory.cpp) : changer les deux ensemble.
#include "ble.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <Update.h>

#ifndef FW_VERSION
#define FW_VERSION "dev"  // le CI injecte "g<nombre de commits du firmware>" ; "dev" n'est jamais remplacée
#endif

constexpr char SVC_UUID[] = "6a3e0101-1f5b-4c4e-9a63-0e1c5d2b7f10";
constexpr char LIVE_UUID[] = "6a3e0102-1f5b-4c4e-9a63-0e1c5d2b7f10";  // notification : Live
constexpr char VER_UUID[] = "6a3e0104-1f5b-4c4e-9a63-0e1c5d2b7f10";   // lecture : version
// Mise à jour : 'B' + taille (4 octets, petit-boutiste), puis 'D' + données (sans réponse, dans l'ordre), puis 'E'.
// Lecture : "" en cours, "ok" (Gigote redémarre), sinon l'erreur.
constexpr char OTA_UUID[] = "6a3e0105-1f5b-4c4e-9a63-0e1c5d2b7f10";
// Clé (lien chiffré) : lecture = la clé si aucun M5Dial ne l'a encore reçue, "ok" si ce lien est reconnu, "" sinon ;
// écriture = la clé, pour être reconnu. Sans elle, n'importe qui à portée pourrait remplacer le firmware.
constexpr char KEY_UUID[] = "6a3e0106-1f5b-4c4e-9a63-0e1c5d2b7f10";
constexpr int SEND_EVERY = 2;  // une mesure sur deux, soit ~26 par seconde

struct __attribute__((packed)) Live {
  State state;
  int16_t right, front;  // position affichée, en mg
};
static_assert(sizeof(Live) == 5, "format lu par le M5Dial");

static NimBLECharacteristic *live, *keyChr;
static Preferences prefs;
static String key;                                           // donnée au premier M5Dial, gardée
static volatile uint16_t trusted = BLE_HS_CONN_HANDLE_NONE;  // lien qui a donné la bonne clé
static volatile uint32_t total = 0, got = 0;                 // mise à jour en cours : total > 0

static bool isTrusted(NimBLEConnInfo &i) { return i.isEncrypted() && i.getConnHandle() == trusted; }

static void stopUpdate() {  // l'ancien firmware reste
  if (total) Update.abort();
  total = 0;
}

struct ServerCB : NimBLEServerCallbacks {
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &info, int) override {
    if (info.getConnHandle() != trusted) return;
    trusted = BLE_HS_CONN_HANDLE_NONE;
    keyChr->setValue("");  // NimBLE n'appelle pas onRead pour une lecture à partir du 2e octet : la clé ne doit pas y rester
    stopUpdate();
  }
};

struct KeyCB : NimBLECharacteristicCallbacks {
  void onRead(NimBLECharacteristic *c, NimBLEConnInfo &info) override {
    if (!info.isEncrypted()) return c->setValue("");
    if (!key.isEmpty()) return c->setValue(isTrusted(info) ? "ok" : "");
    char k[33];
    for (int i = 0; i < 4; i++) snprintf(k + i * 8, 9, "%08lx", (unsigned long)esp_random());
    key = k;
    prefs.putString("key", key);
    trusted = info.getConnHandle();
    c->setValue(k);
  }
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &info) override {
    if (info.isEncrypted() && !key.isEmpty() && c->getValue() == key.c_str()) trusted = info.getConnHandle();
    c->setValue("");
  }
};

struct OtaCB : NimBLECharacteristicCallbacks {
  std::string err;  // gardée jusqu'à la lecture : chaque écriture remplace la valeur de la caractéristique
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &info) override {
    const std::string v = c->getValue();
    if (v.empty() || !isTrusted(info)) return;
    const uint8_t *d = reinterpret_cast<const uint8_t *>(v.data());
    const size_t n = v.size() - 1;
    if (v[0] == 'B' && n == 4) {
      stopUpdate();
      err.clear();
      const uint32_t size = d[1] | d[2] << 8 | d[3] << 16 | uint32_t(d[4]) << 24;
      if (recording) err = "recording";
      else if (!Update.begin(size)) err = Update.errorString();
      else { got = 0; total = size; }
    } else if (!total) {
      return c->setValue(err);  // refusée ou interrompue
    } else if (v[0] == 'D') {
      if (Update.write(const_cast<uint8_t *>(d) + 1, n) != n) err = Update.errorString();
      got = got + n;
    } else if (v[0] == 'E') {
      if (Update.end()) {  // image complète et vérifiée (SHA-256, puce) ; une seconde pour que le M5Dial lise "ok"
        xTaskCreate([](void *) { delay(1000); ESP.restart(); }, "restart", 2048, nullptr, 1, nullptr);
        return c->setValue("ok");
      }
      err = Update.errorString();
    }
    if (!err.empty()) stopUpdate();
    c->setValue(err);
  }
};

void bleInit() {
  prefs.begin("gigote");
  key = prefs.getString("key", "");
  NimBLEDevice::init("Gigote");
  NimBLEDevice::setSecurityAuth(false, false, true);  // lien chiffré à la demande du M5Dial, rien d'enregistré
  NimBLEServer *server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCB());
  server->advertiseOnDisconnect(true);  // sinon invisible après la première déconnexion
  NimBLEService *svc = server->createService(SVC_UUID);
  live = svc->createCharacteristic(LIVE_UUID, NIMBLE_PROPERTY::NOTIFY);
  svc->createCharacteristic(VER_UUID, NIMBLE_PROPERTY::READ)->setValue(FW_VERSION);
  constexpr uint32_t SECURE = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC;
  svc->createCharacteristic(OTA_UUID, SECURE | NIMBLE_PROPERTY::WRITE_NR)->setCallbacks(new OtaCB());
  keyChr = svc->createCharacteristic(KEY_UUID, SECURE);
  keyChr->setCallbacks(new KeyCB());
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->setName("Gigote");
  adv->start();
}

void sendLive(State state, float right, float front) {
  static int skip = 0;
  if (++skip < SEND_EVERY) return;
  skip = 0;
  const Live l{state, int16_t(lroundf(right * 1000)), int16_t(lroundf(front * 1000))};
  live->setValue(reinterpret_cast<const uint8_t *>(&l), sizeof l);
  live->notify();
}

float bleUpdate() {
  const uint32_t t = total;
  return t ? float(got) / t : -1;
}

void bleForget() {
  prefs.remove("key");
  ESP.restart();
}
