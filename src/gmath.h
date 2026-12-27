#pragma once
#include <cmath>

struct V3 { float x, y, z; };
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

constexpr int CAL_SAMPLES = 128;   // ~2 s à 16 ms
constexpr float STILL_G = 0.05f;   // au-delà, la voiture bouge : la calibration repart de zéro
constexpr float PARKED_G = 0.01f;  // même rôle une fois en route : assez strict pour ne reconnaître qu'un vrai arrêt
constexpr float PULL_G = 0.05f;    // écart maximal pris en compte pour corriger la dérive du gyroscope
constexpr float KP = 1 / 12.0f;    // rappel de la gravité vers l'accéléromètre, par seconde
constexpr float KI = KP * KP;      // idem pour le zéro du gyroscope, qui dérive quand la carte chauffe
constexpr V3 CHIP_RIGHT = {0, 1, 0};  // la droite de l'image (colonnes croissantes) est l'axe +Y du capteur

// La gravité mesurée à l'arrêt donne le haut ; avec la droite de l'image on en déduit l'avant,
// que la carte soit à plat ou debout, LED vers l'arrière. Une carte tournée vers le conducteur fausse l'avant :
// la gravité ne permet pas de voir cet angle.
struct GMeter {
  V3 grav{}, bias{}, right{}, front{};  // gravité mesurée et zéro du gyroscope, dans le repère du capteur
  V3 first{}, sum{}, sumW{};
  int n = 0;
  bool ready = false;

  // a en g, w en rad/s, dt en s.
  void update(V3 a, V3 w, float dt) {
    if (ready) track(a, w, dt);
    calibrate(a, w);  // tourne en permanence : chaque arrêt de 2 s remet le point au centre
  }

  // Le gyroscope fait tourner la gravité avec la voiture : une pente ou le roulis ne déplacent plus le point.
  // Le rappel vers l'accéléromètre est plafonné, pour qu'un long virage ne passe pas pour une pente.
  void track(V3 a, V3 w, float dt) {
    const float g = len(grav);
    V3 d = sub(a, grav);
    d = mul(d, std::fmin(1.0f, PULL_G / std::fmax(len(d), 1e-6f)));
    bias = add(bias, mul(cross(grav, d), KI * dt));
    grav = add(grav, mul(add(cross(grav, sub(w, bias)), mul(d, KP)), dt));
    grav = mul(grav, g / len(grav));
  }

  // Ajoute une mesure ; true quand la calibration est terminée.
  bool calibrate(V3 a, V3 w = {}) {
    if (n == 0 || len(sub(a, first)) > (ready ? PARKED_G : STILL_G)) { first = a; sum = sumW = {}; n = 0; }
    sum = add(sum, a);
    sumW = add(sumW, w);
    if (++n < CAL_SAMPLES) return false;
    n = 0;
    const V3 rest = mul(sum, 1.0f / CAL_SAMPLES);
    if (ready && len(sub(rest, grav)) > PULL_G) return false;  // accélération régulière, pas un arrêt
    const float g = len(rest);
    if (g < 0.85f || g > 1.15f) return false;
    const V3 up = mul(rest, 1 / g);
    const V3 r = sub(CHIP_RIGHT, mul(up, dot(CHIP_RIGHT, up)));
    if (len(r) < 0.5f) return false;  // carte posée sur le côté : l'avant est indéterminé
    grav = rest;
    bias = mul(sumW, 1.0f / CAL_SAMPLES);
    right = mul(r, 1 / len(r));
    front = cross(up, right);
    return ready = true;
  }

  // Force ressentie, en g : l'inverse de l'accélération de la voiture (freiner pousse vers l'avant).
  float feltRight(V3 a) const { return -dot(sub(a, grav), right); }
  float feltFront(V3 a) const { return -dot(sub(a, grav), front); }
};

// Part de lumière (0..1) d'une LED pour un point centré en pos (0..7) : le point glisse entre deux LED.
inline float share(int led, float pos) { return std::fmax(0.0f, 1 - std::fabs(led - pos)); }
// g -> position sur 8 LED, bloquée au bord.
inline float toPos(float g, float fullG) { return 3.5f + 3.5f * std::fmax(-1.0f, std::fmin(1.0f, g / fullG)); }
