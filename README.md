# ChronoTimer

*single-header - zero dependencies - no allocations - C++98 - host-tested with a fake clock - honest limits*

**English** | [Slovenčina](README.sk.md)

[![CI](https://github.com/Majrooo/ChronoTimer/actions/workflows/ci.yml/badge.svg)](https://github.com/Majrooo/ChronoTimer/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PlatformIO Registry](https://badges.registry.platformio.org/packages/majrooo/library/ChronoTimer.svg)](https://registry.platformio.org/libraries/majrooo/ChronoTimer)
[![Arduino Library Manager](https://img.shields.io/badge/Arduino%20Library%20Manager-ChronoTimer-00979D.svg)](https://www.arduino.cc/reference/en/libraries/chronotimer/)

Tiny, rollover-safe `millis()` timers for Arduino and friends — periodic timers, one-shots,
N-shot series, debounce, a sliding-window rate limiter and a stopwatch in a single header, with no
dependencies.

```cpp
#include <ChronoTimer.h>

ChronoTimer poll(50);                            // periodic, running from boot
ChronoTimer wait = ChronoTimer::once(2000);      // one-shot
ChronoTimer blink = ChronoTimer::repeat(200, 5); // 5 shots, then stops

void loop() {
  if (poll.due())  { /* every 50 ms */ }
  if (wait.due())  { /* once after 2 s, then stops */ }
  if (blink.due()) { /* 5 times, then stops */ }
}
```

## Why another timer library?

* **Rollover-safe** — all arithmetic is 32-bit unsigned
  (`(uint32_t)(now - start) >= period`), so the timers keep working when `millis()` wraps
  around after ~49.7 days. No `if (millis() > deadline)` traps.
* **Non-blocking, no surprises** — `due()` re-arms from *now*, so a late poll never produces a
  burst of catch-up events. `expired()` gives you the same test without consuming the event.
* **No dependencies, no allocations, no callbacks** — one header, `inline` functions, ~16 bytes
  of RAM per timer, 0 bytes if you do not use it. Interrupts are never disabled.
* **Complete** — periodic, one-shot and N-shot modes, `pause()`/`resume()`, `trigger()` (fire
  now), fixed-rate (drift-free) mode, runtime `setPeriod()`, `elapsed()`/`remaining()`, plus
  `ChronoDebounce` (anti-repeat lockout), `ChronoRate<N>` (events per sliding window) and
  `ChronoStopwatch`.
* **Testable** — define `CHRONO_TIMER_USER_CLOCK` and provide `uint32_t chronoTimerMillis()`
  to run the full unit-test suite on a host with a fake clock.

## Which helper for what?

| I need… | Use | Notes |
|---|---|---|
| something every N ms | `ChronoTimer` | `due()` once per period, no catch-up |
| a single delayed event | `ChronoTimer::once(ms)` | fires once, then stops |
| a fixed number of events | `ChronoTimer::repeat(ms, n)` | fires `n` times, then stops |
| a periodic task to run right now | `ChronoTimer::trigger()` | next `due()` is `true`, period unchanged |
| at most one press per N ms (buttons, IR) | `ChronoDebounce` | a rate limiter — pair it with edge detection; for contact bounce use Bounce2 |
| at most N events per time window (login, API limits) | `ChronoRate<N>` | sliding-window counter — rule `N >= maxCount` |
| how long something took | `ChronoStopwatch` | start / stop / restart, accumulates across stops |

## Installation

**Arduino IDE** — *Sketch → Include Library → Manage Libraries…*, search for **ChronoTimer**.

**PlatformIO** — add it to `platformio.ini`:

```ini
lib_deps = majrooo/ChronoTimer@^1.0.0
```

**Manual** — copy `src/ChronoTimer.h` into your project (it is the whole library).

## Usage

### Periodic timer

```cpp
ChronoTimer heartbeat(1000);   // 1 s period, starts counting at construction

void loop() {
  if (heartbeat.due()) {
    toggleLed();
  }
}
```

### One-shot timer

```cpp
ChronoTimer timeout;                       // stopped

timeout.begin(5000, 1);                    // 1 shot: fire once after 5 s
if (timeout.due()) {
  Serial.println(F("timeout"));
}
```

`begin(5000, true)` still means "one shot" — `true` converts to the repeat count `1`.

### N times, then stop

```cpp
ChronoTimer blink = ChronoTimer::repeat(200, 5);   // 5 shots, 200 ms apart

void loop() {
  if (blink.due()) {           // true 5 times in total
    toggleLed();
  }
  // after the 5th firing blink.isStopped() is true and due() stays false
  // blink.repeatsLeft() counts down 5 -> 0
}
```

The repeat count is the second argument everywhere:

```cpp
ChronoTimer t(200, 5);        // 5 shots
t.begin(200, 0);              // 0 = forever (default)
t.begin(200, 1);              // 1 = one-shot
```

`stop()` keeps the period and the count: a later `start()` / `restart()` runs the whole series
again. `pause()` / `resume()` freeze only the time, the count is untouched.

### Run a periodic task right now (`trigger()`)

```cpp
ChronoTimer poll(1000);       // every second

poll.trigger();               // the first due() fires immediately

void loop() {
  if (poll.due()) {           // now, then 1000 ms, 2000 ms, ...
    doTheWork();
  }
}
```

`trigger()` does not change the period — it only makes the next `due()` return `true`. A stopped
timer is started by `trigger()`; a paused timer stays paused and is due right after `resume()`.
In a finite series the triggered firing counts as one of the N. The armed state is a flag, so
`setPeriod()` cannot lose it.

### Fixed-rate (drift-free) timer

```cpp
ChronoTimer clock(1000);
clock.setFixedRate(true);      // stay on the original grid

// polled every 7 ms: 3600 firings per hour (default mode: ~3596)
if (clock.due()) {
  advanceTheSecondHand();
}
```

The default mode re-arms from the moment `due()` fired, so a late poll slides the phase by a few
ms (documented "no catch-up"). With `setFixedRate(true)` the start stays on the original grid:
`start_ += period * (elapsed / period)` — the average rate is exact, the phase is kept, and
missed periods are still not caught up in a burst. It is a mode, not a state (`begin()` /
`start()` / `stop()` keep it), ignored when the period is 0 ms, and a triggered firing re-anchors
the grid to that moment.

### Pause / resume and progress

```cpp
ChronoTimer t(10000);
t.pause();                    // freezes the progress
uint32_t left = t.remaining();
t.resume();                   // continues with the remaining time
uint32_t done = t.elapsed();
```

### Debounce (rate limiter)

```cpp
ChronoDebounce debounce(50);   // at most one event per 50 ms
static bool wasDown = false;   // edge detection: one event per press

bool down = (digitalRead(BUTTON_PIN) == LOW);
if (down && !wasDown && debounce.accept()) {
  handlePress();
}
wasDown = down;
```

`ChronoDebounce` is a **rate limiter**, not a signal debouncer: a held button keeps returning
`true` every lock period, and contact bounce can still sneak through. For real button debouncing
use a dedicated library ([Bounce2](https://github.com/thomasfredericks/Bounce2) and friends) and
keep `ChronoDebounce` for IR remotes, sensors and cheap repeat limiting.

### Stopwatch

```cpp
ChronoStopwatch sw;
sw.restart();                  // start from 0
uint32_t ms = sw.elapsed();    // keeps counting
sw.stop();                     // freezes; start() resumes, reset() clears
```

### Rate limit (sliding window)

```cpp
ChronoRate<8> attempts;                     // ring of 8 timestamps

if (attempts.tryAcquire(5, 30000)) {        // accepted: fewer than 5 events in 30 s
  serve();
} else {
  reject();                                 // rejected attempts are NOT recorded
}

attempts.hit(5, 30000);                     // alternative: record first, then report
                                            // whether the limit was reached
```

`ChronoDebounce` asks *may I react again yet?* (a minimum time between two events);
`ChronoRate` asks *have there been too many already?* (a maximum number of events inside a
sliding window) - the classic too-many-requests / login-attempt pattern.

## API reference

### `ChronoTimer`

| Member | Description |
|---|---|
| `ChronoTimer()` | Stopped timer, period 0 ms. |
| `ChronoTimer(periodMs, repeats = 0)` | Configures and starts the timer now. `repeats`: 0 = forever, 1 = one-shot, N = N times (**values above 255 are clamped to 255**). |
| `static ChronoTimer::once(periodMs)` | Running one-shot timer (`repeats` = 1). |
| `static ChronoTimer::repeat(periodMs, n)` | Running N-shot timer. `n = 0` means forever (like the constructor); values above 255 are clamped. |
| `begin(periodMs, repeats = 0)` | Reconfigures and starts now (resets the series; the fixed-rate mode is kept). |
| `start()` / `restart()` | Starts the whole series over from now (keeps period and repeat count). Both names are the same call: `start()` pairs with `stop()`, `restart()` reads better after `due()`. It is **not** a resume — a paused timer stays paused until `resume()`, and `ChronoStopwatch::start()` is the opposite (it continues from the stopped value). |
| `stop()` | Stops; `elapsed()` becomes 0, period, repeat count and the fixed-rate mode are kept. |
| `pause()` / `resume()` | Freezes the progress / continues with the remaining time. The repeat count is not touched. |
| `due()` | `true` once per period and re-arms; a one-shot stops after firing, an N-shot stops after its last firing. `false` while stopped or paused. |
| `trigger()` | Makes the next `due()` return `true` at once; the period is unchanged. Starts a stopped timer, keeps a paused one paused, counts as one firing of a finite series. The armed state survives `setPeriod()` and `pause()`/`resume()`. |
| `expired()` | Non-consuming test: `true` when the period has elapsed (or the timer is armed by `trigger()`). |
| `elapsed()` / `remaining()` | Progress in ms / time left in ms (frozen while paused). While armed by `trigger()` the period is reported as elapsed. |
| `period()` / `setPeriod(ms)` | Read / change the period; the phase is kept. |
| `setFixedRate(on = true)` / `isFixedRate()` | Drift-free mode: stay on the original period grid instead of re-arming from the moment `due()` fired (see Notes). Off by default. |
| `repeatsLeft()` | Firings still to come (0 = forever, or nothing left after the last one). |
| `isRunning()` / `isPaused()` / `isOneShot()` / `isStopped()` | State queries. A paused timer is **not** running; `isStopped()` is true only when it is neither running nor paused. `isOneShot()` is `repeats == 1`. |

### `ChronoDebounce`

| Member | Description |
|---|---|
| `ChronoDebounce()` | No lock time (0 ms): `accept()` is `true` on every call until `setLock()` is used. |
| `ChronoDebounce(lockMs)` | Lock time between two accepted events. |
| `accept()` | `true` the first time and then once per lock period; restarts the lock. |
| `ready()` | Non-consuming check (`true` when the lock is not active). |
| `reset()` | Clears the lock (the next `accept()` is `true`). |
| `setLock(ms)` / `lock()` | Change / read the lock time. |

### `ChronoStopwatch`

| Member | Description |
|---|---|
| `start()` / `stop()` | Start/resume, stop (value is kept). Idempotent. |
| `reset()` / `restart()` | Clear and stop / clear and start. |
| `elapsed()` | Milliseconds accumulated so far. |
| `isRunning()` | State query. |

### `ChronoRate<N>`

Template over the number of timestamp slots (footprint `4*N + 4` bytes; the rule is
`N >= maxCount` - a larger `maxCount` is clamped to `N`).

| Member | Description |
|---|---|
| `ChronoRate<N>()` | Empty limiter: every slot cleared, ready to use (safe at global scope). |
| `note()` | Records an event stamped with the current time and advances the ring. |
| `count(windowMs)` | Events recorded within the last `windowMs` ms, saturated at `N`. Non-consuming. |
| `tryAcquire(maxCount, windowMs)` | **The gate.** Records the event and returns `true` only when fewer than `maxCount` events are in the window; at the limit it returns `false` *without* recording (rejected attempts do not extend the window). `maxCount` is clamped to `N`. |
| `hit(maxCount, windowMs)` | Record-and-report: records the event, then returns `true` when the window now holds at least `maxCount` events (clamped to `N`). Not a gate - use `tryAcquire()`. |
| `clear()` | Forgets every recorded event. |

## Notes and limits

* **Wraparound** — the comparison is `(uint32_t)(now - start) >= period`, so it works across the
  `millis()` rollover. Keep periods below 2^31 ms (~24.8 days) so the result stays unambiguous.
* **Three states** — running (counting), paused (progress frozen) and stopped (idle). A paused
  timer reports `isRunning() == false`; use `isPaused()` to tell the two apart, or `isStopped()`
  for "neither".
* **Stopped means progress discarded** — `stop()` (and the last firing of a one-shot / N-shot
  series) leaves `elapsed() == 0` and `remaining() == period()`. Use `pause()` when you want to
  keep the progress.
* **Repeat count** — 0 = forever (default), 1 = one-shot, N = N times (one byte of state:
  **values above 255 are clamped to 255**, they never wrap). The count is restored by `begin()`,
  `start()` and `restart()`, not by `resume()`. `repeat(ms, 0)` means forever, exactly like the
  constructor.
* **`start()` is not `resume()`** — `start()` / `restart()` begin the series again from 0 (even a
  paused timer is restarted); `resume()` continues a paused timer with the time it had left.
  `ChronoStopwatch::start()` does the opposite of `ChronoTimer::start()`: it continues from the
  value `stop()` froze.
* **`trigger()` fires, it does not re-phase** — the armed state is a flag: it survives
  `setPeriod()` and `pause()`/`resume()`, while `stop()`, `begin()` and `start()` clear it. While
  armed, `elapsed()` reports the period (`remaining()` is `0`, `expired()` is `true` — a paused
  timer still reports `expired() == false` and is due right after `resume()`); the triggered event
  counts as the next firing and the next period starts from that moment.
* **No catch-up** — if you poll less often than the period, `due()` fires once and restarts from
  *now*. Read `elapsed()` if you need to know how late you were.
* **Fixed-rate (drift-free) mode** — with 7 ms polling a 1 s timer fires ~3596 times per hour in
  the default mode (each firing re-arms from the late poll). `setFixedRate(true)` keeps the timer
  on its original grid (`start_ += period * (elapsed / period)`): exactly 3600 firings per hour,
  the phase is kept and missed periods are still not caught up in a burst. It is a mode, not a
  state (survives `begin()`/`start()`/`stop()`), ignored while the period is 0 ms, and a
  triggered firing re-anchors the grid to that moment.
* **A period of 0 ms** makes `due()` return `true` on every call.
* **`ChronoRate<N>` rule: `N >= maxCount`** - `count()` can never exceed the number of ring
  slots, so `N == maxCount` works fine while a `maxCount > N` could never be reached;
  `tryAcquire()` and `hit()` clamp `maxCount` to `N`, so the effective limit is
  `min(maxCount, N)`. Gate requests with `tryAcquire()`: it checks first and records only
  accepted events (rejected attempts cannot keep the window full), while `hit()` records every
  event and reports afterwards. The window is an argument of every call (the ring remembers
  only timestamps); events recorded at `millis() == 0` count like any other. Like every
  `millis()`-based history, a slot that was not rewritten for a full wrap of 2^32 ms counts as
  fresh again - call `clear()` after a very long idle period if that matters for you.
* **ISRs** — the classes only read `millis()`; do not expect `millis()` to advance inside an ISR
  (the timer interrupt cannot run while your ISR is active).
* **Multicore** (ESP32 / RP2040 / RP2350) — not thread-safe; use one instance from one context
  (a single `loop()`, or one task).
* **Custom clock** — define `CHRONO_TIMER_USER_CLOCK` and provide
  `uint32_t chronoTimerMillis();` to use a different time base (fake clock in tests, RTC,
  `micros() / 1000`, ...).

## Examples

| Sketch | Shows |
|---|---|
| `BlinkWithoutDelay` | the classic blink with a periodic timer |
| `PeriodicTasks` | several independent tasks in one `loop()` |
| `OneShot` | one-shot timer with pause/resume and `elapsed()`/`remaining()` |
| `RepeatNTimes` | `repeat()` + `trigger()`: blink 5 times after a button press |
| `Debounce` | edge detection + `ChronoDebounce` rate limiting on a button |
| `RateLimit` | sliding-window limit: 5 button attempts per 30 s (`ChronoRate<N>`) |

## Migrating from hand-written timers

```cpp
// before
static uint32_t last = 0;
if (millis() - last >= 500) {
  last = millis();
  doTheWork();
}

// after
ChronoTimer poll(500);
...
if (poll.due()) {
  doTheWork();
}
```

`millis() - last >= period` is exactly what `due()` does — rollover-safe and without the extra
`last` variable. If you used `elapsedMillis` to measure a duration, use `ChronoStopwatch`; if you
used a `lastPress` comparison to rate-limit a button or an IR remote, use `ChronoDebounce`.

## Tests

The unit tests run on the host with a fake clock (PlatformIO + Unity, 89 cases, built with
`-Wall -Wextra -Werror`):

```sh
pio test -e native
```

and the examples are compiled for real targets, e.g.:

```sh
pio ci --lib="." --board=uno examples/BlinkWithoutDelay
pio ci --lib="." --board=esp32dev examples/PeriodicTasks
pio ci --lib="." --board=pico examples/RepeatNTimes
pio ci --lib="." --board=uno_r4_minima examples/OneShot
```

CI builds the tests plus all examples for AVR (`uno`), ESP32 (`esp32dev`), ESP8266 (`nodemcuv2`),
RP2040 (`pico`) and Renesas (`uno_r4_minima`), and runs `arduino-lint`.

## Portability

The library only needs `millis()` (32-bit) and `<stdint.h>`. Compiled in CI for AVR (Uno), ESP8266
(NodeMCU v2), ESP32 (esp32dev), RP2040 (`pico`) and Renesas RA4M1 (Uno R4 Minima). RP2350
(Pico 2) was compiled earlier with an older `raspberrypi` platform (`rpipico2` board ID, which is
no longer in the PlatformIO board index) — it is not part of CI. The header is plain C++98 with no
core-specific code, so it should work on any other Arduino-compatible core as well.

## License

MIT — see [LICENSE](LICENSE).

