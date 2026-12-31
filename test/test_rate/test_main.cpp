// Unit tests for ChronoRate<N> (sliding-window rate limiter).
// Built for the host with a fake clock: -D CHRONO_TIMER_USER_CLOCK (see platformio.ini).

#include <unity.h>

#include <type_traits>
#include <new>
#include <cstring>

#include "ChronoTimer.h"

// The classes are plain value types: small, POD-like, no hidden ownership.
// Footprint rule: sizeof(ChronoRate<N>) == 4*N + 4 (ts_[N] + next_ + padding).
static_assert(sizeof(ChronoRate<20>) == 84, "ChronoRate<20> must stay 4*20 + 4 bytes");
static_assert(sizeof(ChronoRate<5>) == 24, "ChronoRate<5> must stay 4*5 + 4 bytes");
static_assert(sizeof(ChronoRate<1>) == 8, "ChronoRate<1> must stay 4*1 + 4 bytes");
static_assert(std::is_trivially_copyable<ChronoRate<20>>::value,
              "ChronoRate must stay trivially copyable");

static uint32_t g_now = 0;
uint32_t chronoTimerMillis() { return g_now; }

void setUp(void) { g_now = 0; }
void tearDown(void) {}

void test_empty_limiter_counts_nothing(void) {
  ChronoRate<5> r;
  TEST_ASSERT_EQUAL_UINT8(0, r.count(1000));
}

void test_note_is_counted(void) {
  ChronoRate<5> r;
  r.note();                     // t = 0, stored as 1 (0 = empty slot)
  g_now = 999;
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));
}

void test_window_boundary(void) {
  g_now = 5;                    // a non-zero stamp keeps the 0 -> 1 trick out of this test
  ChronoRate<5> r;
  r.note();
  g_now = 1004;                 // age = 999 ms - still inside the window
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));
  g_now = 1005;                 // age = 1000 ms exactly -> expired
  TEST_ASSERT_EQUAL_UINT8(0, r.count(1000));
}

void test_expired_events_drop_out(void) {
  g_now = 100;
  ChronoRate<5> r;
  r.note();
  g_now = 1100;
  TEST_ASSERT_EQUAL_UINT8(0, r.count(1000));
}

void test_millis_zero_event_counts(void) {
  ChronoRate<5> r;              // g_now == 0
  r.note();                     // stamped 0 - used_ marks the slot, no sentinel
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));   // counted even during ms 0
  g_now = 1;
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));
}

void test_wraparound(void) {
  g_now = 0xFFFFFFF0u;
  ChronoRate<5> r;
  r.note();
  g_now = 0x00000010u;          // 32 ms later, across the wrap
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));
  g_now = 0x00000400u;          // 1040 ms later -> outside the window
  TEST_ASSERT_EQUAL_UINT8(0, r.count(1000));
}

void test_ring_rotation_keeps_the_newest(void) {
  ChronoRate<2> r;
  g_now = 10; r.note();
  g_now = 20; r.note();
  g_now = 30; r.note();         // 3rd event evicts the oldest (t = 10)
  TEST_ASSERT_EQUAL_UINT8(2, r.count(1000));
  // window 15 ms: only t = 20 and t = 30 qualify - proves the newest two are kept
  TEST_ASSERT_EQUAL_UINT8(2, r.count(15));
}

void test_count_saturates_at_n(void) {
  ChronoRate<4> r;
  for (uint8_t i = 1; i <= 10; ++i) {
    g_now = i;
    r.note();
  }
  TEST_ASSERT_EQUAL_UINT8(4, r.count(100000));   // never more than N, even with 10 events
}

void test_hit_reports_false_below_the_limit(void) {
  ChronoRate<5> r;
  for (uint8_t i = 0; i < 4; ++i) {
    TEST_ASSERT_FALSE(r.hit(5, 30000));
    g_now += 1000;
  }
  TEST_ASSERT_TRUE(r.hit(5, 30000));             // 5th event inside the window
}

void test_hit_records_the_event(void) {
  g_now = 1;                    // an event at t = 0 is only counted from ms 1 on
  ChronoRate<5> r;
  TEST_ASSERT_FALSE(r.hit(5, 30000));            // only one event so far
  TEST_ASSERT_EQUAL_UINT8(1, r.count(30000));    // ...but it was recorded
}

void test_max_count_is_clamped_to_n(void) {
  ChronoRate<3> r;               // maxCount 5 > N: the effective limit is N = 3
  TEST_ASSERT_FALSE(r.hit(5, 30000));            // 1 event so far
  g_now = 100;
  TEST_ASSERT_FALSE(r.hit(5, 30000));            // 2
  g_now = 200;
  TEST_ASSERT_TRUE(r.hit(5, 30000));             // 3 = clamped limit reached
  g_now = 300;
  TEST_ASSERT_FALSE(r.tryAcquire(5, 30000));     // gate closed at the clamped limit
  TEST_ASSERT_EQUAL_UINT8(3, r.count(30000));    // ...and the rejected event not recorded
}

void test_clear_forgets_everything(void) {
  ChronoRate<5> r;
  r.note();
  g_now = 10; r.note();
  g_now = 20; r.note();
  TEST_ASSERT_EQUAL_UINT8(3, r.count(10000));
  r.clear();
  TEST_ASSERT_EQUAL_UINT8(0, r.count(10000));
  g_now = 30; r.note();
  TEST_ASSERT_EQUAL_UINT8(1, r.count(10000));    // usable again after clear()
}

void test_window_is_an_argument(void) {
  ChronoRate<5> r;
  r.note();
  g_now = 100;                    // age = 99 ms (stamp 1)
  TEST_ASSERT_EQUAL_UINT8(0, r.count(50));
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));
}

// Construction on a dirty buffer: the constructor must not read uninitialised
// members (the lesson of the 1.1.0 flags_ bug) and must leave a usable ring.
void test_constructor_on_dirty_memory(void) {
  unsigned char storage[sizeof(ChronoRate<5>)];
  std::memset(storage, 0xFF, sizeof(storage));
  ChronoRate<5> *r = new (storage) ChronoRate<5>();
  TEST_ASSERT_EQUAL_UINT8(0, r->count(1000));
  r->note();
  g_now = 10;
  TEST_ASSERT_EQUAL_UINT8(1, r->count(1000));
  r->~ChronoRate<5>();
}

// Degenerate ring of one slot: next_ wraps on every note(), the newest event
// always overwrites the previous one.
void test_single_slot_ring_overwrites(void) {
  ChronoRate<1> r;
  g_now = 10; r.note();
  g_now = 20; r.note();
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));
  TEST_ASSERT_EQUAL_UINT8(1, r.count(5));      // holds t=20 (age 0), not the overwritten t=10
  g_now = 1000;
  TEST_ASSERT_EQUAL_UINT8(0, r.count(50));     // the newest stamp has aged out by now
}

// Zero window never counts; a limit of 0 is hit immediately (and recorded).
void test_zero_window_and_zero_max_count(void) {
  ChronoRate<5> r;
  r.note();
  TEST_ASSERT_EQUAL_UINT8(0, r.count(0));       // a 0 ms window never counts
  g_now = 10;
  TEST_ASSERT_EQUAL_UINT8(1, r.count(1000));   // the first event counts here
  TEST_ASSERT_TRUE(r.hit(0, 1000));            // limit 0: count() >= 0 always true
  TEST_ASSERT_EQUAL_UINT8(2, r.count(1000));   // ...and hit() did record its event
  TEST_ASSERT_FALSE(r.tryAcquire(0, 1000));    // a limit of 0 accepts nothing...
  TEST_ASSERT_EQUAL_UINT8(2, r.count(1000));   // ...without recording the attempt
}

// tryAcquire() is the gate: exactly maxCount events are accepted (N == maxCount
// is the documented rule) and the rejected 6th attempt is not recorded.
void test_try_acquire_allows_exactly_the_limit(void) {
  ChronoRate<5> r;
  for (uint8_t i = 0; i < 5; ++i) {
    g_now = 1000u * (i + 1);
    TEST_ASSERT_TRUE(r.tryAcquire(5, 30000));
  }
  TEST_ASSERT_FALSE(r.tryAcquire(5, 30000));   // 6th is rejected...
  TEST_ASSERT_EQUAL_UINT8(5, r.count(30000));  // ...and was NOT recorded
}

// Regression (Sonet review): rejected attempts must not extend the window -
// a client retrying every 100 ms cannot keep the limiter closed forever.
void test_try_acquire_rejects_do_not_extend_the_window(void) {
  ChronoRate<5> r;
  for (uint8_t i = 0; i < 5; ++i) {
    g_now = 1000u * (i + 1);
    TEST_ASSERT_TRUE(r.tryAcquire(5, 30000));
  }
  g_now = 20000;
  for (uint8_t i = 0; i < 20; ++i) {
    TEST_ASSERT_FALSE(r.tryAcquire(5, 30000));  // hammering client
  }
  TEST_ASSERT_EQUAL_UINT8(5, r.count(30000));   // still exactly 5 inside
  g_now = 35000;                 // all five original events are older than 30 s
  TEST_ASSERT_TRUE(r.tryAcquire(5, 30000));     // window slid - rejects did not block it
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_empty_limiter_counts_nothing);
  RUN_TEST(test_note_is_counted);
  RUN_TEST(test_window_boundary);
  RUN_TEST(test_expired_events_drop_out);
  RUN_TEST(test_millis_zero_event_counts);
  RUN_TEST(test_wraparound);
  RUN_TEST(test_ring_rotation_keeps_the_newest);
  RUN_TEST(test_count_saturates_at_n);
  RUN_TEST(test_hit_reports_false_below_the_limit);
  RUN_TEST(test_hit_records_the_event);
  RUN_TEST(test_max_count_is_clamped_to_n);
  RUN_TEST(test_clear_forgets_everything);
  RUN_TEST(test_window_is_an_argument);
  RUN_TEST(test_try_acquire_allows_exactly_the_limit);
  RUN_TEST(test_try_acquire_rejects_do_not_extend_the_window);
  RUN_TEST(test_constructor_on_dirty_memory);
  RUN_TEST(test_single_slot_ring_overwrites);
  RUN_TEST(test_zero_window_and_zero_max_count);
  return UNITY_END();
}
