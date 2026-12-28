#pragma once
#include <cstddef>
#include <cstdint>

// Une mesure enregistrée. Même format dans releve.py : changer les deux ensemble.
struct Rec {
  uint32_t ms;                 // depuis le démarrage ; 0xFFFFFFFF = mémoire vierge
  int16_t raw[6];              // accéléromètre x y z (1/8192 g), gyroscope x y z (1/64 °/s)
  int16_t right, front;        // position affichée, en mg
};
static_assert(sizeof(Rec) == 20 && offsetof(Rec, raw) == 4 && offsetof(Rec, right) == 16 && offsetof(Rec, front) == 18,
              "format lu par releve.py");

// Premier emplacement libre parmi n, sachant que les occupés sont tous au début.
template <class Used> uint32_t firstFree(uint32_t n, Used used) {
  uint32_t lo = 0;
  while (lo < n) {
    const uint32_t mid = (lo + n) / 2;
    if (used(mid)) lo = mid + 1; else n = mid;
  }
  return lo;
}
