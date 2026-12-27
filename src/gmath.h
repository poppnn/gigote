#pragma once
#include <cmath>

struct V3 { float x, y, z; };
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

constexpr int CAL_SAMPLES = 128;   // ~2 s à 16 ms
constexpr float STILL_G = 0.05f;   // au-delà, la voiture bouge : la calibration repart de zéro
constexpr V3 CHIP_RIGHT = {0, 1, 0};  // la droite de l'image (colonnes croissantes) est l'axe +Y du capteur

// La gravité mesurée à l'arrêt donne le haut ; avec la droite de l'image on en déduit l'avant,
// que la carte soit à plat ou debout, LED vers l'arrière. Une carte tournée vers le conducteur fausse l'avant :
// la gravité ne permet pas de voir cet angle.
struct GMeter {
  V3 rest{}, right{}, front{};
  V3 first{}, sum{};
  int n = 0;

  // Ajoute une mesure ; true quand la calibration est terminée.
  bool calibrate(V3 a) {
    const V3 d = sub(a, first);
    if (n == 0 || dot(d, d) > STILL_G * STILL_G) { first = a; sum = {}; n = 0; }
    sum = {sum.x + a.x, sum.y + a.y, sum.z + a.z};
    if (++n < CAL_SAMPLES) return false;
    n = 0;
    rest = mul(sum, 1.0f / CAL_SAMPLES);
    const float g = std::sqrt(dot(rest, rest));
    if (g < 0.85f || g > 1.15f) return false;
    const V3 up = mul(rest, 1 / g);
    const V3 r = sub(CHIP_RIGHT, mul(up, dot(CHIP_RIGHT, up)));
    const float len = std::sqrt(dot(r, r));
    if (len < 0.5f) return false;  // carte posée sur le côté : l'avant est indéterminé
    right = mul(r, 1 / len);
    front = cross(up, right);
    return true;
  }

  // Force ressentie, en g : l'inverse de l'accélération de la voiture (freiner pousse vers l'avant).
  float feltRight(V3 a) const { return -dot(sub(a, rest), right); }
  float feltFront(V3 a) const { return -dot(sub(a, rest), front); }
};

// Part de lumière (0..1) d'une LED pour un point centré en pos (0..7) : le point glisse entre deux LED.
inline float share(int led, float pos) { return std::fmax(0.0f, 1 - std::fabs(led - pos)); }
// g -> position sur 8 LED, bloquée au bord.
inline float toPos(float g, float fullG) { return 3.5f + 3.5f * std::fmax(-1.0f, std::fmin(1.0f, g / fullG)); }
