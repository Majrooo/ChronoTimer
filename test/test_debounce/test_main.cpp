// Unit tests for ChronoDebounce (anti-repeat / lockout helper).
// Built for the host with a fake clock: -D CHRONO_TIMER_USER_CLOCK (see platformio.ini).

#include <unity.h>

#include <type_traits>

#include "ChronoTimer.h"

// The classes are plain value types: small, POD-like, no hidden ownership.
static_assert(sizeof(ChronoDebounce) <= 12, "ChronoDebounce grew beyond 12 bytes");
static_assert(std::is_trivially_copyable<ChronoDebounce>::value,
              "ChronoDebounce must stay trivially copyable");

static uint32_t g_now = 0;
uint32_t chronoTimerMillis() { return g_now; }

void setUp(void) { g_now = 0; }
void tearDown(void) {}

void test_first_accept_is_true(void) {
  ChronoDebounce d(50);
  TEST_ASSERT_TRUE(d.accept());
}

void test_accept_blocked_inside_the_lock(void) {
  ChronoDebounce d(50);
  TEST_ASSERT_TRUE(d.accept());
  g_now = 49;
  TEST_ASSERT_FALSE(d.accept());
  g_now = 50;                   // exact boundary: the lock has expired
  TEST_ASSERT_TRUE(d.accept());
}

void test_accept_restarts_the_lock(void) {
  ChronoDebounce d(50);
  TEST_ASSERT_TRUE(d.accept());   // t = 0
  g_now = 30;
  TEST_ASSERT_FALSE(d.accept());  // still locked, does not restart the lock
  g_now = 50;
  TEST_ASSERT_TRUE(d.accept());   // t = 50, lock restarted here
  g_now = 99;
  TEST_ASSERT_FALSE(d.accept());
  g_now = 100;
  TEST_ASSERT_TRUE(d.accept());
}

void test_ready_is_non_consuming(void) {
  ChronoDebounce d(50);
  TEST_ASSERT_TRUE(d.ready());    // nothing accepted yet
  TEST_ASSERT_TRUE(d.accept());
  TEST_ASSERT_FALSE(d.ready());
  g_now = 50;
  TEST_ASSERT_TRUE(d.ready());
  TEST_ASSERT_TRUE(d.ready());    // still true, no side effects
}

void test_reset_clears_the_lock(void) {
  ChronoDebounce d(1000);
  TEST_ASSERT_TRUE(d.accept());
  g_now = 10;
  TEST_ASSERT_FALSE(d.accept());
  d.reset();
  TEST_ASSERT_TRUE(d.ready());
  g_now = 11;
  TEST_ASSERT_TRUE(d.accept());
}

void test_set_lock_changes_the_period(void) {
  ChronoDebounce d(1000);
  TEST_ASSERT_EQUAL_UINT32(1000, d.lock());
  TEST_ASSERT_TRUE(d.accept());
  g_now = 50;
  TEST_ASSERT_FALSE(d.accept());
  d.setLock(20);
  TEST_ASSERT_EQUAL_UINT32(20, d.lock());
  TEST_ASSERT_TRUE(d.accept());   // 50 ms since the last accepted event >= 20
}

void test_wraparound(void) {
  g_now = 0xFFFFFFF0u;
  ChronoDebounce d(50);
  TEST_ASSERT_TRUE(d.accept());
  g_now = 0x00000010u;           // 32 ms later, across the wrap
  TEST_ASSERT_FALSE(d.accept());
  g_now = 0x00000022u;           // 50 ms later
  TEST_ASSERT_TRUE(d.accept());
}

void test_default_ctor_has_zero_lock(void) {
  ChronoDebounce d;
  TEST_ASSERT_EQUAL_UINT32(0, d.lock());
  TEST_ASSERT_TRUE(d.ready());
  d.setLock(100);
  TEST_ASSERT_EQUAL_UINT32(100, d.lock());
  TEST_ASSERT_TRUE(d.accept());
  g_now = 99;
  TEST_ASSERT_FALSE(d.accept());
  g_now = 100;
  TEST_ASSERT_TRUE(d.accept());
}

void test_zero_lock_accepts_every_call(void) {
  ChronoDebounce d(0);
  TEST_ASSERT_TRUE(d.accept());
  TEST_ASSERT_TRUE(d.accept());   // no lock at all
  g_now = 1;
  TEST_ASSERT_TRUE(d.accept());
  TEST_ASSERT_TRUE(d.ready());
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_first_accept_is_true);
  RUN_TEST(test_accept_blocked_inside_the_lock);
  RUN_TEST(test_accept_restarts_the_lock);
  RUN_TEST(test_ready_is_non_consuming);
  RUN_TEST(test_reset_clears_the_lock);
  RUN_TEST(test_set_lock_changes_the_period);
  RUN_TEST(test_wraparound);
  RUN_TEST(test_default_ctor_has_zero_lock);
  RUN_TEST(test_zero_lock_accepts_every_call);
  return UNITY_END();
}
