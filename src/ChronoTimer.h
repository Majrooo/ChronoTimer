/*
 * ChronoTimer - tiny, rollover-safe millis() timers for Arduino and friends.
 *
 * Four small classes, one header, no dependencies:
 *
 *   ChronoTimer      periodic or one-shot timer, polled with due()
 *   ChronoDebounce   anti-repeat / lockout helper (buttons, IR remotes)
 *   ChronoStopwatch  elapsed-time measurement
 *   ChronoRate<N>    sliding-window rate limiter (at most N events per window)
 *
 * Everything only reads the time source: no delay(), no interrupts disabled,
 * no dynamic memory, no callbacks. That makes the classes safe to use in a
 * non-blocking loop() on AVR, ESP8266/ESP32, RP2040/RP2350, STM32, Renesas and
 * any other Arduino-compatible core where millis() is a free-running
 * millisecond counter.
 *
 * All arithmetic is 32-bit unsigned, so the timers keep working across the
 * millis() wraparound (every ~49.7 days).
 *
 * Time source: millis() by default. Define CHRONO_TIMER_USER_CLOCK and provide
 *
 *     uint32_t chronoTimerMillis();
 *
 * to inject your own clock (unit tests, simulation, RTC, micros()/1000, ...).
 *
 * Licence: MIT (see LICENSE).
 */

#ifndef CHRONO_TIMER_H
#define CHRONO_TIMER_H

#include <stdint.h>

#if defined(CHRONO_TIMER_USER_CLOCK)
// The sketch / test harness provides: uint32_t chronoTimerMillis();
uint32_t chronoTimerMillis();
#elif defined(ARDUINO)
#include <Arduino.h>
static inline uint32_t chronoTimerMillis() { return static_cast<uint32_t>(millis()); }
#else
#error "ChronoTimer: build with an Arduino core, or define CHRONO_TIMER_USER_CLOCK and provide uint32_t chronoTimerMillis()."
#endif

// ---------------------------------------------------------------------------
// ChronoTimer - periodic, N-shot or one-shot millisecond timer
// ---------------------------------------------------------------------------
//
//   ChronoTimer poll(50);                        // periodic, running forever
//   ChronoTimer wait = ChronoTimer::once(2000);  // one-shot, running
//   ChronoTimer blink = ChronoTimer::repeat(200, 5); // 5 shots, then stops
//
//   if (poll.due())  { ... }   // true once per period, re-arms itself
//   if (wait.due())  { ... }   // true once when expired, then stops
//   if (blink.due()) { ... }   // true 5 times, then stops
//
// Notes:
//   - Three states: running (counting), paused (progress frozen) and stopped
//     (idle, elapsed() == 0). isRunning() is false while paused - use
//     isPaused() to tell the two apart, or isStopped() for "neither".
//   - Repeat count: 0 = fire forever (default), 1 = one-shot, N = fire N times
//     and stop. Values above 255 are clamped to 255 (one byte of state). A
//     stopped timer (stop(), or a series that has finished) starts the whole
//     series over on start() / restart().
//   - start() / restart() start the series over (elapsed() becomes 0); use
//     resume() to continue a paused timer. ChronoStopwatch::start() is the
//     opposite: it continues from the value stop() froze.
//   - due() re-arms from "now", so a late poll never produces a burst of
//     events (there is no catch-up). setFixedRate(true) keeps the timer on its
//     original grid instead (exact average rate, phase kept, still no burst).
//   - trigger() makes the next due() return true at once, without touching the
//     period - handy to run a periodic task immediately at boot.
//   - A period of 0 ms makes the timer due on every call.
//   - Keep periods below 2^31 ms (~24.8 days) so "elapsed >= period" stays
//     unambiguous when millis() wraps around.
//   - Constructing a timer at global scope is safe: the constructor only
//     reads the time source.
//   - Not thread-safe: use one instance from one context (loop(), one task).
//
class ChronoTimer {
 public:
  /// Creates a stopped timer with a period of 0 ms.
  ChronoTimer() : period_(0), start_(0), saved_(0), total_(0), left_(0), flags_(0) {}

  /// Creates a timer that starts counting now.
  /// @param periodMs period in milliseconds
  /// @param repeats  number of firings: 0 (default) = forever, 1 = one-shot,
  ///                 N = fire N times and stop (values above 255 are clamped to 255)
  explicit ChronoTimer(uint32_t periodMs, uint32_t repeats = 0) : flags_(0) {
    begin(periodMs, repeats);
  }

  /// One-shot convenience: ChronoTimer::once(200) is a running single-shot timer.
  static ChronoTimer once(uint32_t periodMs) { return ChronoTimer(periodMs, 1); }

  /// N-shot convenience: ChronoTimer::repeat(200, 5) fires 5 times and stops.
  /// repeats = 0 means "forever" (same as the constructor); values above 255 are
  /// clamped to 255.
  static ChronoTimer repeat(uint32_t periodMs, uint32_t repeats) {
    return ChronoTimer(periodMs, repeats);
  }

  /// (Re)configures the timer and starts it now (the fixed-rate mode is kept).
  /// @param repeats number of firings: 0 = forever, 1 = one-shot, N = N times
  ///                (values above 255 are clamped to 255)
  void begin(uint32_t periodMs, uint32_t repeats = 0) {
    period_ = periodMs;
    saved_ = 0;
    start_ = chronoTimerMillis();
    total_ = clampRepeats(repeats);
    left_ = total_;
    flags_ = static_cast<uint8_t>((flags_ & kFixedRate) | kRunning);
  }

  /// Starts the whole series over from now (period and repeat count are kept).
  void start() { begin(period_, total_); }
  void restart() { start(); }

  /// Stops the timer. elapsed() becomes 0; period, repeat count and the
  /// fixed-rate mode are kept, a later start() / restart() runs the whole series
  /// again.
  void stop() {
    saved_ = 0;
    flags_ = static_cast<uint8_t>(flags_ & kFixedRate);
  }

  /// Freezes the progress. resume() continues where pause() stopped.
  void pause() {
    if (!isRunning() || isPaused()) return;
    saved_ = elapsed();
    flags_ = static_cast<uint8_t>((flags_ & ~kRunning) | kPaused);
  }

  /// Resumes a paused timer with the remaining time it had when paused.
  void resume() {
    if (isRunning() || !isPaused()) return;
    start_ = chronoTimerMillis() - saved_;
    flags_ = static_cast<uint8_t>((flags_ & ~kPaused) | kRunning);
  }

  /// Poll the timer. Returns true once per period and re-arms; a one-shot timer
  /// stops after firing, an N-shot timer stops after its last firing. Returns
  /// false while stopped or paused.
  bool due() {
    if (!isRunning() || isPaused()) return false;
    const uint32_t now = chronoTimerMillis();   // ONE clock sample for test + re-arm
    const bool armed = isTriggered();
    const uint32_t elapsed = static_cast<uint32_t>(now - start_);
    if (!armed && elapsed < period_) return false;
    if (armed) clearTriggered();
    if (total_ != 0 && --left_ == 0) {          // finite series: this was the last firing
      stop();
      return true;
    }
    if (!armed && isFixedRate() && period_ != 0) {
      start_ += period_ * (elapsed / period_);  // fixed-rate: keep the phase, no burst
    } else {
      start_ = now;                             // re-arm from now (also after a trigger())
    }
    return true;
  }

  /// Makes the next due() call return true at once, without changing the period
  /// (the next period then starts from that firing). A stopped timer is started
  /// (so it fires right away); a paused timer stays paused and is due after the
  /// next resume(). The armed state survives setPeriod() and pause()/resume().
  /// Useful to run a periodic task immediately at boot.
  void trigger() {
    if (isStopped()) start();
    flags_ = static_cast<uint8_t>(flags_ | kTriggered);
  }

  /// Same test as due() but non-consuming: it does not re-arm the timer.
  bool expired() const { return isRunning() && !isPaused() && elapsed() >= period_; }

  /// Milliseconds since the current period started (frozen value while paused,
  /// 0 while stopped). While the timer is armed by trigger() the period is
  /// reported as elapsed, so remaining() is 0 and expired() is true - a paused
  /// timer still reports expired() == false and is due right after resume().
  uint32_t elapsed() const {
    if (isTriggered()) return period_;
    if (isPaused()) return saved_;
    if (!isRunning()) return 0;
    return static_cast<uint32_t>(chronoTimerMillis() - start_);
  }

  /// Milliseconds left in the current period (0 when already expired, the full
  /// period while stopped - including a one-shot timer that has already fired,
  /// because a stopped timer discards its progress).
  uint32_t remaining() const {
    uint32_t e = elapsed();
    return (e >= period_) ? 0 : (period_ - e);
  }

  /// The configured period in milliseconds.
  uint32_t period() const { return period_; }

  /// Changes the period while keeping the current progress. A shorter period
  /// may make the timer due on the next due() call.
  void setPeriod(uint32_t periodMs) { period_ = periodMs; }

  /// Fixed-rate (drift-free) mode, off by default. By default a timer re-arms
  /// from the moment due() fired, so a late poll slides the phase (no catch-up
  /// burst). With fixed-rate mode the timer stays on its original grid: start_
  /// advances by whole periods, so the average rate is exact and the phase is
  /// kept, and missed periods are still not caught up in a burst. Ignored when
  /// the period is 0 ms. The mode survives begin()/start()/stop(); a triggered
  /// firing re-anchors the grid to that moment.
  void setFixedRate(bool on = true) {
    if (on) flags_ = static_cast<uint8_t>(flags_ | kFixedRate);
    else flags_ = static_cast<uint8_t>(flags_ & ~kFixedRate);
  }
  bool isFixedRate() const { return (flags_ & kFixedRate) != 0; }

  bool isRunning() const { return (flags_ & kRunning) != 0; }
  bool isPaused() const { return (flags_ & kPaused) != 0; }
  bool isOneShot() const { return total_ == 1; }

  /// Firings still to come; 0 means "forever" (unlimited) or "nothing left"
  /// after the last firing of a finite series. Reset to the configured count by
  /// begin(), start() and restart().
  uint8_t repeatsLeft() const { return left_; }

  /// True when the timer is neither running nor paused (idle: never started,
  /// explicitly stopped, or a one-shot / N-shot series that has finished).
  bool isStopped() const { return !isRunning() && !isPaused(); }

 private:
  enum { kRunning = 0x01, kPaused = 0x02, kTriggered = 0x04, kFixedRate = 0x08 };

  // One byte holds the repeat count: 0 = forever, 1 = one-shot, 2..255 = N times.
  static uint8_t clampRepeats(uint32_t repeats) {
    return static_cast<uint8_t>(repeats > 255u ? 255u : repeats);
  }

  bool isTriggered() const { return (flags_ & kTriggered) != 0; }
  void clearTriggered() { flags_ = static_cast<uint8_t>(flags_ & ~kTriggered); }

  uint32_t period_;  // period in milliseconds
  uint32_t start_;   // timestamp of the current period start (resume base while paused)
  uint32_t saved_;   // progress frozen by pause()
  uint8_t total_;    // configured number of firings: 0 = forever, 1 = one-shot, N
  uint8_t left_;     // firings still to come (reset from total_ by begin/start)
  uint8_t flags_;    // kRunning | kPaused | kTriggered | kFixedRate
};


// ---------------------------------------------------------------------------
// ChronoDebounce - anti-repeat / lockout helper
// ---------------------------------------------------------------------------
//
//   ChronoDebounce debounce(50);   // at most one event per 50 ms
//
//   if (digitalRead(BUTTON_PIN) == LOW && debounce.accept()) {
//     // first press, or 50 ms after the previously accepted one
//   }
//
// accept() returns true the first time and then once per lock period, and
// restarts the lock itself. ready() is the non-consuming variant.
//
class ChronoDebounce {
 public:
  /// Creates a debounce helper with a lock time of 0 ms, so accept() returns
  /// true on every call until setLock() gives it a real lock time.
  ChronoDebounce() : lock_(0), last_(0), armed_(false) {}

  /// Creates a debounce helper that accepts at most one event per lockMs.
  explicit ChronoDebounce(uint32_t lockMs) : lock_(lockMs), last_(0), armed_(false) {}

  /// True if the lock has expired (or accept() was never called); restarts the lock.
  bool accept() {
    uint32_t now = chronoTimerMillis();
    if (armed_ && static_cast<uint32_t>(now - last_) < lock_) return false;
    last_ = now;
    armed_ = true;
    return true;
  }

  /// Non-consuming check: true when the lock is not active (never accepted, or
  /// at least lock() ms since the last accepted event).
  bool ready() const {
    return !armed_ || static_cast<uint32_t>(chronoTimerMillis() - last_) >= lock_;
  }

  /// Clears the lock, so the next accept() returns true immediately.
  void reset() { armed_ = false; }

  /// Changes the lock time.
  void setLock(uint32_t lockMs) { lock_ = lockMs; }

  /// The configured lock time in milliseconds.
  uint32_t lock() const { return lock_; }

 private:
  uint32_t lock_;   // minimum time between two accepted events
  uint32_t last_;   // timestamp of the last accepted event
  bool armed_;      // false until the first accept()
};

// ---------------------------------------------------------------------------
// ChronoStopwatch - elapsed-time measurement
// ---------------------------------------------------------------------------
//
//   ChronoStopwatch phase;
//   phase.restart();                  // start from 0
//   uint32_t ms = phase.elapsed();    // keeps counting while running
//
// stop() freezes the value, start() continues from it, reset() clears it.
//
class ChronoStopwatch {
 public:
  ChronoStopwatch() : start_(0), accumulated_(0), running_(false) {}

  /// Starts (or resumes) the stopwatch; a no-op when it is already running.
  void start() {
    if (running_) return;
    start_ = chronoTimerMillis();
    running_ = true;
  }

  /// Stops the stopwatch and keeps the elapsed value; a no-op when stopped.
  void stop() {
    if (!running_) return;
    accumulated_ += static_cast<uint32_t>(chronoTimerMillis() - start_);
    running_ = false;
  }

  /// Clears the elapsed value and stops the stopwatch.
  void reset() {
    accumulated_ = 0;
    running_ = false;
  }

  /// Clears the elapsed value and starts the stopwatch.
  void restart() {
    accumulated_ = 0;
    start_ = chronoTimerMillis();
    running_ = true;
  }

  /// Milliseconds accumulated so far (0 when never started).
  uint32_t elapsed() const {
    if (!running_) return accumulated_;
    return accumulated_ + static_cast<uint32_t>(chronoTimerMillis() - start_);
  }

  bool isRunning() const { return running_; }

 private:
  uint32_t start_;        // timestamp of the current running segment
  uint32_t accumulated_;  // time collected by the finished segments
  bool running_;
};


// ---------------------------------------------------------------------------
// ChronoRate<N> - sliding-window rate limiter
// ---------------------------------------------------------------------------
//
//   ChronoRate<5> attempts;                // ring of 5 timestamp slots
//
//   if (attempts.tryAcquire(5, 30000)) {   // accept while fewer than 5 events
//     serve();                             // are inside the 30 s window
//   } else {
//     reject();                            // rejected attempts are NOT recorded
//   }
//
//   if (attempts.hit(5, 30000)) { ... }    // record an event, then report whether
//                                          // the window reached the limit
//
// Notes:
//   - ChronoDebounce limits the rate in time (a minimum of N ms between two
//     events); ChronoRate limits the count (at most maxCount events inside a
//     sliding window). Both definitions are listed side by side in the README.
//   - N = number of timestamp slots in the ring. The rule is N >= maxCount:
//     count() can never exceed N, so N == maxCount works while a maxCount > N
//     could never be reached - tryAcquire() and hit() clamp maxCount to N, so
//     the effective limit is min(maxCount, N).
//   - tryAcquire() is the gate: it checks first and records only accepted
//     events. hit() is record-and-report: it records every event, including
//     rejected ones, so as a gate it would block the last allowed attempt and
//     let a retrying client keep the window full forever.
//   - The window is an argument of every call, not stored state - the same
//     ring can be checked against different windows.
//   - Rollover-safe: ages are computed as (uint32_t)(now - ts), and events
//     recorded at millis() == 0 count like any other (used_ tracks the
//     occupied slots instead of a sentinel timestamp).
//   - Like every millis()-based history, a slot that has not been rewritten
//     for a full 2^32 ms wrap counts as fresh again - call clear() after a
//     very long idle period if that matters for your use case.
//   - Requires N >= 1 (checked at compile time). No allocations: uint32_t
//     ts_[N] lives inside the object; the footprint is 4*N + 4 bytes
//     (timestamps + two index bytes + padding) and the class stays trivially
//     copyable (checked by static_assert in the tests).
//   - Not thread-safe: use one instance from one context.
//
template <uint8_t N>
class ChronoRate {
 public:
  /// Creates an empty limiter: no slots occupied, ready to use (safe at
  /// global scope - the constructor only writes its own state).
  ChronoRate() : next_(0), used_(0) {}

  /// Records an event stamped with the current time and advances the ring.
  void note() {
    ts_[next_] = chronoTimerMillis();
    if (++next_ == N) next_ = 0;
    if (used_ < N) ++used_;
  }

  /// Number of recorded events within the last windowMs milliseconds,
  /// saturated at N. Non-consuming: the ring is left untouched. An event
  /// recorded at millis() == 0 counts like any other.
  uint8_t count(uint32_t windowMs) const {
    const uint32_t now = chronoTimerMillis();
    uint8_t n = 0;
    for (uint8_t i = 0; i < used_; ++i) {
      if (static_cast<uint32_t>(now - ts_[i]) < windowMs) ++n;
    }
    return n;
  }

  /// The gate: records the event and returns true only when fewer than
  /// maxCount events are inside the window; at the limit it returns false
  /// WITHOUT recording, so rejected attempts do not extend the window.
  /// maxCount is clamped to N (effective limit min(maxCount, N)); a
  /// maxCount of 0 accepts nothing.
  bool tryAcquire(uint8_t maxCount, uint32_t windowMs) {
    uint8_t limit = (maxCount > N) ? N : maxCount;
    if (count(windowMs) >= limit) return false;
    note();
    return true;
  }

  /// Records an event (note()) and then reports whether the window now holds
  /// at least maxCount events (maxCount clamped to N). Record-and-report,
  /// NOT a gate: it also records rejected attempts - use tryAcquire() to
  /// accept or reject requests.
  bool hit(uint8_t maxCount, uint32_t windowMs) {
    note();
    uint8_t limit = (maxCount > N) ? N : maxCount;
    return count(windowMs) >= limit;
  }

  /// Forgets every recorded event (recording starts from scratch).
  void clear() {
    next_ = 0;
    used_ = 0;
  }

 private:
  // C++98 compile-time guard: ChronoRate<0> would be a zero-length array.
  typedef char require_n_at_least_one[(N >= 1) ? 1 : -1];

  uint32_t ts_[N];  // timestamp ring; only the first used_ slots are valid
  uint8_t next_;    // index of the next slot to write
  uint8_t used_;    // occupied slots (0 .. N), grows as events are recorded
};

#endif  // CHRONO_TIMER_H
