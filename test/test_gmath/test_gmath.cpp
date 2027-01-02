#include <initializer_list>
#include <unity.h>
#include "../../src/gmath.h"
#include "../../src/releve.h"

void setUp() {}
void tearDown() {}

// Repère capteur : droite de l'image = +Y, haut de l'image = +X, face LED = -Z.
constexpr V3 FLAT = {0, 0, -1};     // à plat, LED vers le ciel, haut de l'image vers l'avant
constexpr V3 UPRIGHT = {1, 0, 0};   // debout, LED face au conducteur

bool feed(GMeter &m, V3 a, int n) {
  bool done = false;
  while (n--) done = m.calibrate(a);
  return done;
}
void expect(const GMeter &m, V3 a, float right, float front) {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, right, m.feltRight(a));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, front, m.feltFront(a));
}

void test_flat() {
  GMeter m;
  TEST_ASSERT_TRUE(feed(m, FLAT, CAL_SAMPLES));
  expect(m, FLAT, 0, 0);
  expect(m, {-0.5f, 0, -1}, 0, 0.5f);      // freinage : poussé vers l'avant
  expect(m, {0, -0.4f, -1}, 0.4f, 0);      // virage à gauche : poussé à droite
}
void test_upright() {
  GMeter m;
  TEST_ASSERT_TRUE(feed(m, UPRIGHT, CAL_SAMPLES));
  expect(m, {1, 0, -0.5f}, 0, 0.5f);       // freinage : la voiture accélère vers le conducteur (-Z)
  expect(m, {1, -0.4f, 0}, 0.4f, 0);
  expect(m, {1.3f, 0, 0}, 0, 0);           // une bosse ne déplace pas le point
}
// Debout, prise USB en haut (les trajets de donnees/) : l'image est à l'envers, imageToCar() remet dans le sens de la voiture.
void test_upside_down() {
  GMeter m, normal, flat;
  TEST_ASSERT_TRUE(feed(m, {-1, 0, 0}, CAL_SAMPLES) && feed(normal, UPRIGHT, CAL_SAMPLES) && feed(flat, FLAT, CAL_SAMPLES));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, m.imageToCar() * m.feltFront({-1, 0, -0.5f}));   // freinage : vers l'avant
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.4f, m.imageToCar() * m.feltRight({-1, 0.4f, 0}));    // virage à gauche : à droite
  TEST_ASSERT_TRUE(normal.imageToCar() == 1 && flat.imageToCar() == 1);
}
// Incliné à 30° : même lecture qu'à plat.
void test_tilted() {
  const float c = std::cos(M_PI / 6), s = 0.5f;
  GMeter m;
  TEST_ASSERT_TRUE(feed(m, {s, 0, -c}, CAL_SAMPLES));
  expect(m, {s - 0.5f * c, 0, -c - 0.5f * s}, 0, 0.5f);
}
// Debout, penché de 30° sur le côté, mesures bruitées : la moyenne et l'échelle de l'axe droit comptent.
void test_rolled_and_noisy() {
  const float c = std::cos(M_PI / 6), s = 0.5f;
  GMeter m;
  bool done = false;
  for (int i = 0; i < CAL_SAMPLES; i++) done = m.calibrate({c, s, i % 2 ? -0.02f : 0.02f});
  TEST_ASSERT_TRUE(done);
  expect(m, {c, s, -0.5f}, 0, 0.5f);
  expect(m, {c + 0.4f * s, s - 0.4f * c, 0}, 0.4f, 0);
}
void test_motion_restarts() {
  GMeter m;
  feed(m, FLAT, CAL_SAMPLES - 1);
  TEST_ASSERT_FALSE(m.calibrate({0.2f, 0, -1}));
  TEST_ASSERT_FALSE(feed(m, FLAT, CAL_SAMPLES - 1));
  TEST_ASSERT_TRUE(m.calibrate(FLAT));
}
void test_bad_mounting() {
  GMeter m;
  TEST_ASSERT_FALSE(feed(m, {0, 1, 0}, CAL_SAMPLES));  // sur le côté
  TEST_ASSERT_FALSE(feed(m, {0, 0, 0}, CAL_SAMPLES));  // capteur qui ne renvoie que des zéros
}
void test_dot() {
  TEST_ASSERT_EQUAL_FLOAT(3.5f, toPos(0, 0.7f));
  TEST_ASSERT_EQUAL_FLOAT(7, toPos(5, 0.7f));
  TEST_ASSERT_EQUAL_FLOAT(0, toPos(-5, 0.7f));
  for (float p = 0; p <= 7; p += 0.1f) {   // lumière totale constante, le point ne clignote pas
    float s = 0;
    for (int i = 0; i < 8; i++) s += share(i, p);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1, s);
  }
}

// Conduite simulée, carte à plat : X avant, Y droite, Z bas. pitch > 0 = nez levé ; acc = accélération vers l'avant
// et vers la droite, en g ; zero = défaut du gyroscope, en °/s.
constexpr float DT = 0.02f, DEG = M_PI / 180;
struct Car {
  GMeter m;
  float pitch = 0, rough = 0.02f;
  V3 a{}, zero{};
  void drive(float s, float pitchRate, float accF, float accR, float yawRate) {
    for (int i = 0; i < s / DT; i++) {
      pitch += pitchRate * DEG * DT;
      const float c = std::cos(pitch), k = std::sin(pitch), bump = i % 2 ? rough : -rough;  // route : jamais « à l'arrêt »
      a = {k + accF, accR, -c + bump};
      const V3 w = {-yawRate * k, pitchRate, yawRate * c};
      m.update(a, mul(add(w, zero), DEG), DT);
    }
  }
  void stop(float s) {
    for (int i = 0; i < s / DT; i++) {
      a = {std::sin(pitch), 0, -std::cos(pitch)};
      m.update(a, mul(zero, DEG), DT);
    }
  }
  void shows(float right, float front, float tol) {
    TEST_ASSERT_FLOAT_WITHIN(tol, right, m.feltRight(a));
    TEST_ASSERT_FLOAT_WITHIN(tol, front, m.feltFront(a));
  }
};
void test_slope_is_ignored() {
  Car c;
  c.zero = {1, -2, 1};
  c.stop(3);
  TEST_ASSERT_TRUE(c.m.ready);
  c.drive(3, 2, 0, 0, 0);          // la route monte jusqu'à 10 %
  c.shows(0, 0, 0.01f);
  c.drive(60, 0, 0, 0, 0);
  c.shows(0, 0, 0.01f);
  c.drive(3, 0, -0.4f, 0, 0);      // freinage dans la montée
  c.shows(0, 0.4f, 0.02f);
}
void test_long_turn_stays_visible() {
  Car c;
  c.stop(3);
  c.drive(10, 0, 0, -0.3f, -20);   // 10 s de rond-point à gauche : poussé à droite
  c.shows(0.3f, 0, 0.04f);
  c.drive(1, 0, 0, 0, 0);
  c.shows(0, 0, 0.04f);
}
// Bretelle d'autoroute : 0,2 g pendant 20 s à 110 km/h.
void test_long_curve_is_not_a_slope() {
  Car c;
  c.stop(3);
  c.drive(20, 0, 0, -0.2f, -3.7f);
  c.shows(0.2f, 0, 0.01f);
  c.drive(1, 0, 0, 0, 0);
  c.shows(0, 0, 0.01f);
}
// La carte tourne à 1 °/s pendant la calibration, puis s'arrête : le point revient au centre en moins de 10 s.
void test_moving_calibration_recovers() {
  Car c;
  c.rough = 0;
  c.drive(CAL_SAMPLES * DT, 1, 0, 0, 0);
  TEST_ASSERT_TRUE(c.m.ready);
  c.stop(10);
  c.shows(0, 0, 0.002f);
  c.stop(60);
  c.shows(0, 0, 0.002f);
}
// La carte chauffe : le zéro du gyroscope glisse de 1,5 °/s en 5 min, 10 min d'autoroute sans un arrêt.
void warm_up(float vertical, float rough, float tol) {
  Car c;
  c.stop(3);
  c.rough = rough;
  for (int i = 0; i < 600; i++) {
    const float z = std::fmin(1.5f, 0.005f * i);
    c.zero = {z, z, z * vertical};
    c.drive(1, 0, 0, 0, 0);
    c.shows(0, 0, tol);
  }
  c.stop(10);
  c.shows(0, 0, 0.002f);
}
void test_warm_up_drift() { warm_up(0, 0.02f, 0.03f); }
void test_warm_up_on_rough_road() { warm_up(0, 0.15f, 0.035f); }
void test_warm_up_looks_like_a_turn() { warm_up(2, 0.02f, 0.15f); }  // axe vertical à 3 °/s, jamais vu en vrai : pointe de 0,14 g, puis retour
// Accélération parfaitement régulière sur route lisse : ce n'est pas un arrêt, le gyroscope vibre encore un peu
// (0,4 °/s d'écart ; en roulant il dépasse 1 °/s le plus souvent).
void test_steady_acceleration_is_not_a_stop() {
  Car c;
  c.stop(3);
  for (int i = 0; i < 5 / DT; i++) c.m.update(c.a = {0.15f, 0, -1}, {0, (i % 2 ? 0.2f : -0.2f) * DEG, 0}, DT);
  c.shows(0, -0.15f, 0.035f);
}
// Arrêt au feu alors que le point est décalé de 0,1 g : il revient au centre dès la première fenêtre calme, sans attendre 7 s.
void test_stop_recenters_quickly() {
  Car c;
  c.stop(3);
  c.pitch = 0.1f;  // pente que le gyroscope n'a pas vue
  c.drive(1, 0, 0, 0, 0);
  c.shows(0, -0.1f, 0.02f);
  c.stop(CAL_SAMPLES * DT + 0.1f);
  c.shows(0, 0, 0.002f);
}
// Un enregistrement reprend après le précédent, sans l'écraser.
void test_first_free() {
  for (uint32_t n : {0u, 1u, 2u, 7u, 72089u})
    for (uint32_t used : {0u, 1u, n / 2, n})
      if (used <= n) TEST_ASSERT_EQUAL_UINT32(used, firstFree(n, [&](uint32_t i) { return i < used; }));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_flat);
  RUN_TEST(test_upright);
  RUN_TEST(test_upside_down);
  RUN_TEST(test_tilted);
  RUN_TEST(test_rolled_and_noisy);
  RUN_TEST(test_motion_restarts);
  RUN_TEST(test_bad_mounting);
  RUN_TEST(test_dot);
  RUN_TEST(test_first_free);
  RUN_TEST(test_slope_is_ignored);
  RUN_TEST(test_long_turn_stays_visible);
  RUN_TEST(test_long_curve_is_not_a_slope);
  RUN_TEST(test_moving_calibration_recovers);
  RUN_TEST(test_warm_up_drift);
  RUN_TEST(test_warm_up_on_rough_road);
  RUN_TEST(test_warm_up_looks_like_a_turn);
  RUN_TEST(test_steady_acceleration_is_not_a_stop);
  RUN_TEST(test_stop_recenters_quickly);
  return UNITY_END();
}
