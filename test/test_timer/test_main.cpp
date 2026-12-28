// Unit tests for ChronoTimer (periodic / one-shot timer).
// Built for the host with a fake clock: -D CHRONO_TIMER_USER_CLOCK (see platformio.ini).

#include <unity.h>

#include <cstring>
#include <new>
#include <type_traits>

#include "ChronoTimer.h"

// The classes are plain value types: small, POD-like, no hidden ownership.
static_assert(sizeof(ChronoTimer) <= 16, "ChronoTimer grew beyond 16 bytes");
static_assert(std::is_trivially_copyable<ChronoTimer>::value,
              "ChronoTimer must stay trivially copyable");

static uint32_t g_now = 0;
uint32_t chronoTimerMillis() { return g_now; }

void setUp(void) { g_now = 0; }
void tearDown(void) {}

// --- construction ---------------------------------------------------------

void test_default_ctor_is_stopped(void) {
  ChronoTimer t;
  TEST_ASSERT_FALSE(t.isRunning());
  TEST_ASSERT_FALSE(t.isPaused());
  TEST_ASSERT_FALSE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT32(0, t.period());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  TEST_ASSERT_FALSE(t.due());
  TEST_ASSERT_FALSE(t.expired());
}

void test_ctor_starts_running(void) {
  g_now = 1000;
  ChronoTimer t(50);
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_FALSE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT32(50, t.period());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(50, t.remaining());
  TEST_ASSERT_FALSE(t.expired());
}

// --- periodic behaviour ---------------------------------------------------

void test_due_at_exact_period(void) {
  ChronoTimer t(50);
  g_now = 49;
  TEST_ASSERT_FALSE(t.due());
  g_now = 50;
  TEST_ASSERT_TRUE(t.due());
}

void test_due_fires_once_and_rearms(void) {
  ChronoTimer t(50);
  g_now = 50;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.due());   // same millisecond: already re-armed
  g_now = 99;
  TEST_ASSERT_FALSE(t.due());
  g_now = 100;
  TEST_ASSERT_TRUE(t.due());
}

void test_late_poll_gives_a_single_event(void) {
  ChronoTimer t(50);
  g_now = 500;                  // 10 periods late
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.due());   // no burst of catch-up events
  g_now = 549;
  TEST_ASSERT_FALSE(t.due());
  g_now = 550;
  TEST_ASSERT_TRUE(t.due());
}

void test_expired_does_not_consume(void) {
  ChronoTimer t(50);
  g_now = 60;
  TEST_ASSERT_TRUE(t.expired());
  TEST_ASSERT_TRUE(t.expired());
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.expired());
}

void test_elapsed_and_remaining(void) {
  ChronoTimer t(100);
  g_now = 30;
  TEST_ASSERT_EQUAL_UINT32(30, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(70, t.remaining());
  g_now = 250;
  TEST_ASSERT_EQUAL_UINT32(250, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(0, t.remaining());   // clamped at 0
}

// --- one-shot -------------------------------------------------------------

void test_one_shot_fires_once_then_stops(void) {
  ChronoTimer t = ChronoTimer::once(100);
  TEST_ASSERT_TRUE(t.isOneShot());
  g_now = 99;
  TEST_ASSERT_FALSE(t.due());
  g_now = 100;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.isRunning());
  g_now = 1000;
  TEST_ASSERT_FALSE(t.due());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
}

void test_begin_with_one_shot_flag(void) {
  ChronoTimer t;
  t.begin(20, true);
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_TRUE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT32(20, t.period());
  g_now = 20;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.isRunning());
}

// --- stop / start / restart ----------------------------------------------

void test_stop_and_start(void) {
  ChronoTimer t(50);
  g_now = 1000;
  t.stop();
  TEST_ASSERT_FALSE(t.isRunning());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(50, t.remaining());
  g_now = 5000;
  TEST_ASSERT_FALSE(t.due());
  t.start();                    // restart the period from now
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_EQUAL_UINT32(50, t.period());
  g_now = 5049;
  TEST_ASSERT_FALSE(t.due());
  g_now = 5050;
  TEST_ASSERT_TRUE(t.due());
}

void test_restart_resets_progress(void) {
  ChronoTimer t(100);
  g_now = 60;
  t.restart();
  g_now = 100;
  TEST_ASSERT_FALSE(t.due());
  g_now = 160;
  TEST_ASSERT_TRUE(t.due());
}

// --- pause / resume -------------------------------------------------------

void test_pause_freezes_progress(void) {
  ChronoTimer t(100);
  g_now = 40;
  t.pause();
  TEST_ASSERT_TRUE(t.isPaused());
  TEST_ASSERT_FALSE(t.isRunning());
  g_now = 4000;
  TEST_ASSERT_EQUAL_UINT32(40, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(60, t.remaining());
  TEST_ASSERT_FALSE(t.due());
  TEST_ASSERT_FALSE(t.expired());
}

void test_resume_continues_from_the_frozen_value(void) {
  ChronoTimer t(100);
  g_now = 40;
  t.pause();
  g_now = 4000;
  t.resume();
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_FALSE(t.isPaused());
  g_now = 4059;
  TEST_ASSERT_EQUAL_UINT32(99, t.elapsed());
  TEST_ASSERT_FALSE(t.due());
  g_now = 4060;
  TEST_ASSERT_TRUE(t.due());
}

void test_resume_of_an_expired_timer_is_due(void) {
  ChronoTimer t(100);
  g_now = 150;
  t.pause();
  t.resume();
  TEST_ASSERT_TRUE(t.due());
}

void test_pause_and_resume_are_idempotent(void) {
  ChronoTimer t(100);
  g_now = 10;
  t.pause();
  t.pause();                    // second pause keeps the first value
  g_now = 500;
  TEST_ASSERT_EQUAL_UINT32(10, t.elapsed());
  t.resume();
  t.resume();                   // second resume keeps the base
  g_now = 590;
  TEST_ASSERT_EQUAL_UINT32(100, t.elapsed());
  TEST_ASSERT_TRUE(t.due());
}

// --- setPeriod ------------------------------------------------------------

void test_set_period_keeps_phase(void) {
  ChronoTimer t(100);
  g_now = 30;
  t.setPeriod(20);
  TEST_ASSERT_EQUAL_UINT32(20, t.period());
  TEST_ASSERT_EQUAL_UINT32(30, t.elapsed());   // progress kept
  TEST_ASSERT_TRUE(t.due());                   // 30 >= 20 -> due now
}

// --- edge cases -----------------------------------------------------------

void test_zero_period_is_always_due(void) {
  ChronoTimer t(0);
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_TRUE(t.due());
}

void test_one_millisecond_period(void) {
  ChronoTimer t(1);
  TEST_ASSERT_FALSE(t.due());
  g_now = 1;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.due());
  g_now = 2;
  TEST_ASSERT_TRUE(t.due());
}


// --- millis() wraparound (32-bit unsigned rollover) -----------------------

void test_wraparound_periodic(void) {
  g_now = 0xFFFFFFF0u;          // 16 ms before the 32-bit wrap
  ChronoTimer t(50);
  g_now = 0x00000010u;          // 32 ms later, across the wrap
  TEST_ASSERT_EQUAL_UINT32(32, t.elapsed());
  TEST_ASSERT_FALSE(t.due());
  g_now = 0xFFFFFFF0u + 49u;    // 49 ms after the start
  TEST_ASSERT_FALSE(t.due());
  g_now = 0xFFFFFFF0u + 50u;    // 50 ms after the start (wrapped value)
  TEST_ASSERT_TRUE(t.due());
}

void test_wraparound_one_shot(void) {
  g_now = 0xFFFFFF00u;
  ChronoTimer t = ChronoTimer::once(300);
  g_now = 0x0000002Cu;          // 300 ms later, across the wrap
  TEST_ASSERT_TRUE(t.expired());
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.isRunning());
}

void test_wraparound_pause_resume(void) {
  g_now = 0xFFFFFFE0u;
  ChronoTimer t(100);
  g_now = 0x00000000u;          // 32 ms elapsed across the wrap
  t.pause();
  TEST_ASSERT_EQUAL_UINT32(32, t.elapsed());
  g_now = 0x00000100u;          // long pause
  TEST_ASSERT_EQUAL_UINT32(32, t.elapsed());
  t.resume();
  g_now = 0x00000100u + 67u;    // 99 ms in total
  TEST_ASSERT_FALSE(t.due());
  g_now = 0x00000100u + 68u;    // 100 ms in total
  TEST_ASSERT_TRUE(t.due());
}

// --- state queries --------------------------------------------------------

void test_is_stopped_reflects_all_three_states(void) {
  ChronoTimer t;                    // stopped
  TEST_ASSERT_TRUE(t.isStopped());

  t.begin(50);                      // running
  TEST_ASSERT_FALSE(t.isStopped());
  TEST_ASSERT_TRUE(t.isRunning());

  g_now = 10;
  t.pause();                        // paused: neither running nor stopped
  TEST_ASSERT_TRUE(t.isPaused());
  TEST_ASSERT_FALSE(t.isRunning());
  TEST_ASSERT_FALSE(t.isStopped());

  t.resume();
  TEST_ASSERT_FALSE(t.isStopped());

  t.stop();
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_FALSE(t.isPaused());
}

void test_start_on_paused_timer_discards_the_pause(void) {
  ChronoTimer t(100);
  g_now = 40;
  t.pause();
  g_now = 900;
  t.start();                        // start() is a fresh period, not a resume
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_FALSE(t.isPaused());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  g_now = 999;
  TEST_ASSERT_FALSE(t.due());
  g_now = 1000;
  TEST_ASSERT_TRUE(t.due());
}

void test_stop_on_paused_timer_clears_the_pause(void) {
  ChronoTimer t(100);
  g_now = 40;
  t.pause();
  g_now = 500;
  t.stop();
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(100, t.remaining());
  t.resume();                       // nothing to resume any more
  TEST_ASSERT_TRUE(t.isStopped());
  g_now = 1000;
  TEST_ASSERT_FALSE(t.due());
}

void test_set_period_while_stopped(void) {
  ChronoTimer t;                    // stopped, period 0
  t.setPeriod(30);
  TEST_ASSERT_EQUAL_UINT32(30, t.period());
  TEST_ASSERT_EQUAL_UINT32(30, t.remaining());   // full period while stopped
  g_now = 500;
  TEST_ASSERT_FALSE(t.due());
  t.start();
  g_now = 529;
  TEST_ASSERT_FALSE(t.due());
  g_now = 530;
  TEST_ASSERT_TRUE(t.due());
}

void test_start_and_restart_are_equivalent(void) {
  ChronoTimer a(100);
  ChronoTimer b(100);
  g_now = 60;
  a.restart();
  b.start();
  TEST_ASSERT_EQUAL_UINT32(0, a.elapsed());
  TEST_ASSERT_EQUAL_UINT32(0, b.elapsed());
  g_now = 159;
  TEST_ASSERT_FALSE(a.due());
  TEST_ASSERT_FALSE(b.due());
  g_now = 160;
  TEST_ASSERT_TRUE(a.due());
  TEST_ASSERT_TRUE(b.due());
}

void test_once_zero_period_fires_immediately(void) {
  ChronoTimer t = ChronoTimer::once(0);
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_FALSE(t.due());       // the one-shot is spent
}

// A fired one-shot is a stopped timer: it keeps its one-shot flag and its
// period, reports 0 elapsed and the full period as remaining (documented).
void test_one_shot_after_firing_reports_stopped_state(void) {
  ChronoTimer t = ChronoTimer::once(100);
  g_now = 100;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_TRUE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  TEST_ASSERT_EQUAL_UINT32(100, t.remaining());
  g_now = 5000;
  TEST_ASSERT_FALSE(t.due());
}

// --- repeat count (N-shot) ------------------------------------------------

void test_n_shot_fires_exactly_n_times(void) {
  ChronoTimer t(100, 5);
  TEST_ASSERT_FALSE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT8(5, t.repeatsLeft());
  for (int i = 1; i <= 5; i++) {
    g_now += 100;
    TEST_ASSERT_TRUE(t.due());
    if (i < 5) TEST_ASSERT_TRUE(t.isRunning());
  }
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_EQUAL_UINT8(0, t.repeatsLeft());
  g_now += 1000;
  TEST_ASSERT_FALSE(t.due());       // the series is over
}

void test_repeat_factory_is_a_running_n_shot(void) {
  ChronoTimer t = ChronoTimer::repeat(50, 3);
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_FALSE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT32(50, t.period());
  TEST_ASSERT_EQUAL_UINT8(3, t.repeatsLeft());
}

void test_begin_with_bool_true_is_a_one_shot(void) {
  ChronoTimer t;
  t.begin(50, true);                // bool -> 1 repeat: source compatible with 0.x
  TEST_ASSERT_TRUE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT8(1, t.repeatsLeft());
  g_now = 50;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_EQUAL_UINT8(0, t.repeatsLeft());
}

void test_n_shot_pause_resume_keeps_the_count(void) {
  ChronoTimer t(100, 3);
  g_now = 100;
  TEST_ASSERT_TRUE(t.due());        // 1st
  TEST_ASSERT_EQUAL_UINT8(2, t.repeatsLeft());
  g_now = 150;
  t.pause();
  g_now = 9999;
  t.resume();
  TEST_ASSERT_EQUAL_UINT8(2, t.repeatsLeft());
  g_now += 50;                      // 100 ms after the 1st firing
  TEST_ASSERT_TRUE(t.due());        // 2nd
  TEST_ASSERT_EQUAL_UINT8(1, t.repeatsLeft());
  g_now += 100;
  TEST_ASSERT_TRUE(t.due());        // 3rd, last
  TEST_ASSERT_TRUE(t.isStopped());
}

void test_stop_then_start_restarts_the_whole_series(void) {
  ChronoTimer t(100, 3);
  g_now = 100;
  TEST_ASSERT_TRUE(t.due());        // 1st
  TEST_ASSERT_EQUAL_UINT8(2, t.repeatsLeft());
  t.stop();
  TEST_ASSERT_TRUE(t.isStopped());
  t.start();
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_EQUAL_UINT8(3, t.repeatsLeft());   // whole series again
  g_now += 100;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_EQUAL_UINT8(2, t.repeatsLeft());
}

void test_max_repeats_is_supported(void) {
  ChronoTimer t(1, 255);
  TEST_ASSERT_EQUAL_UINT8(255, t.repeatsLeft());
  for (int i = 0; i < 255; i++) {
    g_now += 1;
    TEST_ASSERT_TRUE(t.due());
  }
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_EQUAL_UINT8(0, t.repeatsLeft());
}

// --- trigger() (fire now, keep the period) --------------------------------

void test_trigger_makes_the_next_due_immediate(void) {
  g_now = 5000;
  ChronoTimer t(1000);
  g_now += 10;                      // 10 ms into the period
  TEST_ASSERT_FALSE(t.due());
  t.trigger();
  TEST_ASSERT_TRUE(t.expired());
  TEST_ASSERT_TRUE(t.due());
  g_now += 999;
  TEST_ASSERT_FALSE(t.due());       // the period is unchanged
  g_now += 1;
  TEST_ASSERT_TRUE(t.due());
}

void test_trigger_starts_a_stopped_timer(void) {
  ChronoTimer t(1000);
  t.stop();
  TEST_ASSERT_TRUE(t.isStopped());
  t.trigger();
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_TRUE(t.due());
  g_now += 1000;
  TEST_ASSERT_TRUE(t.due());
}

void test_trigger_keeps_a_paused_timer_paused(void) {
  ChronoTimer t(1000);
  g_now = 300;
  t.pause();
  t.trigger();
  TEST_ASSERT_TRUE(t.isPaused());
  TEST_ASSERT_FALSE(t.due());       // still paused
  t.resume();
  TEST_ASSERT_TRUE(t.due());        // due right after the resume
}

void test_trigger_counts_as_a_firing_in_a_finite_series(void) {
  ChronoTimer t(1000, 3);
  t.trigger();                      // 1st shot right now
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_EQUAL_UINT8(2, t.repeatsLeft());
  g_now += 1000;
  TEST_ASSERT_TRUE(t.due());        // 2nd
  g_now += 1000;
  TEST_ASSERT_TRUE(t.due());        // 3rd, last
  TEST_ASSERT_TRUE(t.isStopped());
  TEST_ASSERT_EQUAL_UINT8(0, t.repeatsLeft());
}

void test_trigger_twice_does_not_double_fire(void) {
  ChronoTimer t(1000);
  t.trigger();
  t.trigger();
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_FALSE(t.due());
}

// --- repeats are clamped, not truncated -----------------------------------

void test_repeats_are_clamped_not_truncated(void) {
  ChronoTimer a(1, 300);                  // used to wrap to 44 (uint8_t)
  ChronoTimer b = ChronoTimer::repeat(1, 1000);
  ChronoTimer c(1, 256);                  // used to wrap to 0 = forever
  TEST_ASSERT_EQUAL_UINT8(255, a.repeatsLeft());
  TEST_ASSERT_EQUAL_UINT8(255, b.repeatsLeft());
  TEST_ASSERT_EQUAL_UINT8(255, c.repeatsLeft());
  ChronoTimer d;
  d.begin(1, 100000);
  TEST_ASSERT_EQUAL_UINT8(255, d.repeatsLeft());
}

void test_repeats_over_255_stop_after_255(void) {
  ChronoTimer t(1, 300);
  for (int i = 0; i < 255; i++) {
    g_now += 1;
    TEST_ASSERT_TRUE(t.due());
  }
  TEST_ASSERT_TRUE(t.isStopped());
  g_now += 1;
  TEST_ASSERT_FALSE(t.due());
}

void test_repeat_zero_is_forever_like_the_ctor(void) {
  ChronoTimer t = ChronoTimer::repeat(10, 0);
  TEST_ASSERT_FALSE(t.isOneShot());
  TEST_ASSERT_EQUAL_UINT8(0, t.repeatsLeft());
  for (int i = 0; i < 10; i++) {
    g_now += 10;
    TEST_ASSERT_TRUE(t.due());
  }
  TEST_ASSERT_TRUE(t.isRunning());
}

// --- trigger() is a flag: setPeriod() / pause() cannot lose it ------------

void test_trigger_survives_set_period(void) {
  ChronoTimer t(100);
  t.trigger();
  t.setPeriod(10000);                     // used to swallow the trigger
  TEST_ASSERT_TRUE(t.expired());
  TEST_ASSERT_EQUAL_UINT32(0, t.remaining());
  TEST_ASSERT_TRUE(t.due());
  g_now += 9999;
  TEST_ASSERT_FALSE(t.due());             // the new period starts at the firing
  g_now += 1;
  TEST_ASSERT_TRUE(t.due());
}

void test_trigger_while_paused_survives_set_period_and_resume(void) {
  ChronoTimer t(100);
  g_now = 40;
  t.pause();
  t.trigger();
  t.setPeriod(5000);
  TEST_ASSERT_TRUE(t.isPaused());
  TEST_ASSERT_FALSE(t.due());             // still paused
  t.resume();
  TEST_ASSERT_TRUE(t.due());              // due right after the resume
  g_now += 4999;
  TEST_ASSERT_FALSE(t.due());
  g_now += 1;
  TEST_ASSERT_TRUE(t.due());
}

void test_trigger_is_cleared_by_stop_and_start(void) {
  ChronoTimer t(1000);
  t.trigger();
  t.stop();
  TEST_ASSERT_FALSE(t.expired());
  t.start();                              // a fresh series is not armed
  TEST_ASSERT_FALSE(t.due());
  g_now += 1000;
  TEST_ASSERT_TRUE(t.due());
}

// --- fixed-rate (drift-free) mode -----------------------------------------

void test_fixed_rate_keeps_the_average_rate(void) {
  const uint32_t step = 7;
  const uint32_t hour = 3600UL * 1000UL;
  int events;

  ChronoTimer fixed(1000);
  fixed.setFixedRate(true);
  TEST_ASSERT_TRUE(fixed.isFixedRate());
  events = 0;
  for (uint32_t ms = step;; ms += step) {
    g_now = ms;
    if (fixed.due()) events++;
    if (ms >= hour) break;
  }
  TEST_ASSERT_EQUAL_INT(3600, events);    // exactly one per second

  g_now = 0;
  ChronoTimer drifting(1000);
  events = 0;
  for (uint32_t ms = step;; ms += step) {
    g_now = ms;
    if (drifting.due()) events++;
    if (ms >= hour) break;
  }
  TEST_ASSERT_EQUAL_INT(3596, events);    // the default mode drifts (~1001 ms)
  TEST_ASSERT_FALSE(drifting.isFixedRate());
}

void test_fixed_rate_wraps_around(void) {
  g_now = 0xFFFFFF00u;                    // 256 ms before the 32-bit wrap
  ChronoTimer t(100);
  t.setFixedRate(true);
  int events = 0;
  for (int i = 0; i < 100; i++) {         // 1300 ms in 13 ms polls
    g_now += 13;
    if (t.due()) events++;
  }
  TEST_ASSERT_EQUAL_INT(13, events);
  TEST_ASSERT_EQUAL_UINT32(0, t.elapsed());
  g_now += 100;
  TEST_ASSERT_TRUE(t.due());
}

void test_fixed_rate_with_zero_period_is_always_due(void) {
  ChronoTimer t(0);
  t.setFixedRate(true);
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_TRUE(t.due());
  g_now = 12345;
  TEST_ASSERT_TRUE(t.due());
}

void test_fixed_rate_mode_survives_stop_and_begin(void) {
  ChronoTimer t(100);
  t.setFixedRate(true);
  t.stop();
  TEST_ASSERT_TRUE(t.isFixedRate());      // a mode, not a state
  t.begin(100);
  TEST_ASSERT_TRUE(t.isFixedRate());
  t.setFixedRate(false);
  TEST_ASSERT_FALSE(t.isFixedRate());
}

void test_fixed_rate_n_shot_and_trigger_reanchor(void) {
  ChronoTimer t(1000, 3);
  t.setFixedRate(true);
  g_now = 500;                            // 500 ms into the first period
  t.trigger();                            // fires now and re-anchors the grid
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_EQUAL_UINT8(2, t.repeatsLeft());
  g_now = 1499;
  TEST_ASSERT_FALSE(t.due());
  g_now = 1501;                           // 1001 ms after the trigger
  TEST_ASSERT_TRUE(t.due());
  g_now = 2501;
  TEST_ASSERT_TRUE(t.due());
  TEST_ASSERT_TRUE(t.isStopped());
}

// --- construction on uninitialised memory ---------------------------------

// The 2-argument constructor must initialise flags_ before begin() reads it
// (begin() keeps the fixed-rate bit). Constructing on a dirty buffer used to
// leave random flags, so a local or heap timer could start in fixed-rate mode.
void test_constructor_initialises_flags_on_dirty_memory(void) {
  unsigned char storage[sizeof(ChronoTimer)];

  std::memset(storage, 0xFF, sizeof(storage));
  ChronoTimer *plain = new (storage) ChronoTimer(100);
  TEST_ASSERT_FALSE(plain->isFixedRate());
  TEST_ASSERT_TRUE(plain->isRunning());
  TEST_ASSERT_FALSE(plain->isOneShot());
  TEST_ASSERT_EQUAL_UINT32(100, plain->period());
  plain->~ChronoTimer();

  std::memset(storage, 0xFF, sizeof(storage));
  ChronoTimer *series = new (storage) ChronoTimer(ChronoTimer::repeat(100, 2));
  TEST_ASSERT_FALSE(series->isFixedRate());
  TEST_ASSERT_EQUAL_UINT8(2, series->repeatsLeft());
  series->~ChronoTimer();
}

void test_paused_armed_timer_reports_zero_remaining(void) {
  ChronoTimer t(1000);
  g_now = 300;
  t.pause();
  t.trigger();
  TEST_ASSERT_TRUE(t.isPaused());
  TEST_ASSERT_EQUAL_UINT32(1000, t.elapsed());   // armed: the period counts as elapsed
  TEST_ASSERT_EQUAL_UINT32(0, t.remaining());
  TEST_ASSERT_FALSE(t.expired());                // a paused timer is never expired
  TEST_ASSERT_FALSE(t.due());
  g_now = 9000;
  t.resume();
  TEST_ASSERT_TRUE(t.isRunning());
  TEST_ASSERT_FALSE(t.isPaused());
  TEST_ASSERT_TRUE(t.due());                     // fires right after the resume
  g_now = 9999;
  TEST_ASSERT_FALSE(t.due());                    // the next period starts at the firing
  g_now = 10000;
  TEST_ASSERT_TRUE(t.due());
}

// --- footprint / value semantics ------------------------------------------
// (checked at compile time by the static_asserts at the top of this file)

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_default_ctor_is_stopped);
  RUN_TEST(test_ctor_starts_running);
  RUN_TEST(test_due_at_exact_period);
  RUN_TEST(test_due_fires_once_and_rearms);
  RUN_TEST(test_late_poll_gives_a_single_event);
  RUN_TEST(test_expired_does_not_consume);
  RUN_TEST(test_elapsed_and_remaining);
  RUN_TEST(test_one_shot_fires_once_then_stops);
  RUN_TEST(test_begin_with_one_shot_flag);
  RUN_TEST(test_stop_and_start);
  RUN_TEST(test_restart_resets_progress);
  RUN_TEST(test_pause_freezes_progress);
  RUN_TEST(test_resume_continues_from_the_frozen_value);
  RUN_TEST(test_resume_of_an_expired_timer_is_due);
  RUN_TEST(test_pause_and_resume_are_idempotent);
  RUN_TEST(test_set_period_keeps_phase);
  RUN_TEST(test_zero_period_is_always_due);
  RUN_TEST(test_one_millisecond_period);
  RUN_TEST(test_wraparound_periodic);
  RUN_TEST(test_wraparound_one_shot);
  RUN_TEST(test_wraparound_pause_resume);
  RUN_TEST(test_is_stopped_reflects_all_three_states);
  RUN_TEST(test_start_on_paused_timer_discards_the_pause);
  RUN_TEST(test_stop_on_paused_timer_clears_the_pause);
  RUN_TEST(test_set_period_while_stopped);
  RUN_TEST(test_start_and_restart_are_equivalent);
  RUN_TEST(test_once_zero_period_fires_immediately);
  RUN_TEST(test_one_shot_after_firing_reports_stopped_state);
  RUN_TEST(test_n_shot_fires_exactly_n_times);
  RUN_TEST(test_repeat_factory_is_a_running_n_shot);
  RUN_TEST(test_begin_with_bool_true_is_a_one_shot);
  RUN_TEST(test_n_shot_pause_resume_keeps_the_count);
  RUN_TEST(test_stop_then_start_restarts_the_whole_series);
  RUN_TEST(test_max_repeats_is_supported);
  RUN_TEST(test_trigger_makes_the_next_due_immediate);
  RUN_TEST(test_trigger_starts_a_stopped_timer);
  RUN_TEST(test_trigger_keeps_a_paused_timer_paused);
  RUN_TEST(test_trigger_counts_as_a_firing_in_a_finite_series);
  RUN_TEST(test_trigger_twice_does_not_double_fire);
  RUN_TEST(test_repeats_are_clamped_not_truncated);
  RUN_TEST(test_repeats_over_255_stop_after_255);
  RUN_TEST(test_repeat_zero_is_forever_like_the_ctor);
  RUN_TEST(test_trigger_survives_set_period);
  RUN_TEST(test_trigger_while_paused_survives_set_period_and_resume);
  RUN_TEST(test_trigger_is_cleared_by_stop_and_start);
  RUN_TEST(test_fixed_rate_keeps_the_average_rate);
  RUN_TEST(test_fixed_rate_wraps_around);
  RUN_TEST(test_fixed_rate_with_zero_period_is_always_due);
  RUN_TEST(test_fixed_rate_mode_survives_stop_and_begin);
  RUN_TEST(test_fixed_rate_n_shot_and_trigger_reanchor);
  RUN_TEST(test_constructor_initialises_flags_on_dirty_memory);
  RUN_TEST(test_paused_armed_timer_reports_zero_remaining);
  return UNITY_END();
}

