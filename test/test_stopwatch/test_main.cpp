// Unit tests for ChronoStopwatch (elapsed-time measurement).
// Built for the host with a fake clock: -D CHRONO_TIMER_USER_CLOCK (see platformio.ini).

#include <unity.h>

#include <type_traits>

#include "ChronoTimer.h"

// The classes are plain value types: small, POD-like, no hidden ownership.
static_assert(sizeof(ChronoStopwatch) <= 12, "ChronoStopwatch grew beyond 12 bytes");
static_assert(std::is_trivially_copyable<ChronoStopwatch>::value,
              "ChronoStopwatch must stay trivially copyable");

static uint32_t g_now = 0;
uint32_t chronoTimerMillis() { return g_now; }

void setUp(void) { g_now = 0; }
void tearDown(void) {}

void test_never_started_is_zero(void) {
  ChronoStopwatch s;
  TEST_ASSERT_FALSE(s.isRunning());
  TEST_ASSERT_EQUAL_UINT32(0, s.elapsed());
  g_now = 12345;
  TEST_ASSERT_EQUAL_UINT32(0, s.elapsed());
}

void test_start_counts_up(void) {
  ChronoStopwatch s;
  g_now = 1000;
  s.start();
  TEST_ASSERT_TRUE(s.isRunning());
  TEST_ASSERT_EQUAL_UINT32(0, s.elapsed());
  g_now = 1250;
  TEST_ASSERT_EQUAL_UINT32(250, s.elapsed());
}

void test_stop_freezes_the_value(void) {
  ChronoStopwatch s;
  s.start();
  g_now = 400;
  s.stop();
  TEST_ASSERT_FALSE(s.isRunning());
  TEST_ASSERT_EQUAL_UINT32(400, s.elapsed());
  g_now = 9999;
  TEST_ASSERT_EQUAL_UINT32(400, s.elapsed());
}

void test_start_after_stop_accumulates(void) {
  ChronoStopwatch s;
  s.start();
  g_now = 100;
  s.stop();
  g_now = 500;                  // stopped in between: not counted
  s.start();
  g_now = 560;
  TEST_ASSERT_EQUAL_UINT32(160, s.elapsed());
}

void test_start_is_idempotent_while_running(void) {
  ChronoStopwatch s;
  s.start();
  g_now = 100;
  s.start();                    // must not restart the running segment
  g_now = 150;
  TEST_ASSERT_EQUAL_UINT32(150, s.elapsed());
}

void test_stop_is_idempotent_while_stopped(void) {
  ChronoStopwatch s;
  s.start();
  g_now = 70;
  s.stop();
  g_now = 1000;
  s.stop();                     // must not add anything
  TEST_ASSERT_EQUAL_UINT32(70, s.elapsed());
}

void test_reset_clears_and_stops(void) {
  ChronoStopwatch s;
  s.start();
  g_now = 300;
  s.reset();
  TEST_ASSERT_FALSE(s.isRunning());
  TEST_ASSERT_EQUAL_UINT32(0, s.elapsed());
  g_now = 1000;
  TEST_ASSERT_EQUAL_UINT32(0, s.elapsed());
}

void test_restart_clears_and_runs(void) {
  ChronoStopwatch s;
  s.start();
  g_now = 300;
  s.restart();
  TEST_ASSERT_TRUE(s.isRunning());
  TEST_ASSERT_EQUAL_UINT32(0, s.elapsed());
  g_now = 375;
  TEST_ASSERT_EQUAL_UINT32(75, s.elapsed());
}

void test_wraparound(void) {
  ChronoStopwatch s;
  g_now = 0xFFFFFFF0u;
  s.start();
  g_now = 0x00000010u;          // 32 ms later, across the wrap
  TEST_ASSERT_EQUAL_UINT32(32, s.elapsed());
  s.stop();
  TEST_ASSERT_EQUAL_UINT32(32, s.elapsed());
}

// Accumulation + a wrap inside the second segment: stop at 0x00000000 after a
// first segment that itself crossed the wrap, then keep counting to the end.
void test_wraparound_across_stop_and_start(void) {
  ChronoStopwatch s;
  g_now = 0xFFFFFFE0u;
  s.start();
  g_now = 0x00000010u;          // 48 ms across the wrap
  s.stop();
  TEST_ASSERT_EQUAL_UINT32(48, s.elapsed());
  g_now = 0x00000100u;
  s.start();
  g_now = 0x00000114u;          // +20 ms in the second segment
  TEST_ASSERT_EQUAL_UINT32(68, s.elapsed());
  s.restart();                  // clears everything, keeps running
  g_now = 0x00000150u;          // +60 ms
  TEST_ASSERT_EQUAL_UINT32(60, s.elapsed());
}

// --- footprint / value semantics ------------------------------------------
// (checked at compile time by the static_asserts at the top of this file)

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_never_started_is_zero);
  RUN_TEST(test_start_counts_up);
  RUN_TEST(test_stop_freezes_the_value);
  RUN_TEST(test_start_after_stop_accumulates);
  RUN_TEST(test_start_is_idempotent_while_running);
  RUN_TEST(test_stop_is_idempotent_while_stopped);
  RUN_TEST(test_reset_clears_and_stops);
  RUN_TEST(test_restart_clears_and_runs);
  RUN_TEST(test_wraparound);
  RUN_TEST(test_wraparound_across_stop_and_start);
  return UNITY_END();
}
