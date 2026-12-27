#include <unity.h>
#include "../../src/gmath.h"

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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_flat);
  RUN_TEST(test_upright);
  RUN_TEST(test_tilted);
  RUN_TEST(test_rolled_and_noisy);
  RUN_TEST(test_motion_restarts);
  RUN_TEST(test_bad_mounting);
  RUN_TEST(test_dot);
  return UNITY_END();
}
