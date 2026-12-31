# Changelog

All notable changes to ChronoTimer are documented in this file.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and the project uses [semantic versioning](https://semver.org/).

## [Unreleased]

## [1.2.0] - 2026-12-31

### Added

- `ChronoRate<N>` - sliding-window rate limiter: at most `maxCount` events per
  `windowMs` window, counted over a ring of `N` timestamps (`note()`, `count()`,
  `hit()`, `clear()`). Check-then-record friendly, rollover-safe, no allocations;
  footprint `4*N + 4` bytes, constraint `N > maxCount` documented.

## [1.1.1] - 2026-12-28

### Fixed

- The `ChronoTimer(periodMs, repeats)` constructor left `flags_` uninitialised before `begin()`
  read it (to keep the fixed-rate bit). A global timer was fine (zero-initialised), but a local
  or heap-allocated one could start in fixed-rate mode by chance - `once()` and `repeat()` too.
  Found in a review of 1.1.0; the constructor now initialises `flags_(0)`.
- `elapsed()` checked the paused state before the trigger flag, so a paused + triggered timer
  reported a non-zero `remaining()` although it was armed. An armed timer now always reports the
  period as elapsed (`remaining() == 0`; a paused timer still reports `expired() == false` and is
  due right after `resume()`).

### Changed

- The native test build uses `-Wall -Wextra -Werror` (it would have caught the uninitialised
  read); 69 -> 71 tests (placement new on a 0xFF buffer, paused + armed).

## [1.1.0] - 2026-12-28

### Added

- Fixed-rate (drift-free) mode: `ChronoTimer::setFixedRate(true)` / `isFixedRate()`. The timer
  stays on its original period grid (`start_ += period * (elapsed / period)`) instead of
  re-arming from the moment `due()` fired: with a 7 ms poll a 1 s timer fires exactly 3600 times
  per hour (the default mode drifts to ~3596). The phase is kept and missed periods are still not
  caught up in a burst; it is a mode (survives `begin()`/`start()`/`stop()`), ignored for a 0 ms
  period, and a `trigger()` firing re-anchors the grid.

### Fixed

- `repeats` (constructor, `begin()`, `repeat()`) is now `uint32_t` and clamped to 255: values
  above 255 used to wrap silently (`ChronoTimer(10, 300)` fired 44 times, `256` meant "forever").
- `trigger()` is a flag (`kTriggered`) instead of a shifted start time, so `setPeriod()` (and
  `pause()`/`resume()`) can no longer swallow an armed trigger. While armed, `elapsed()` reports
  the period (`expired()` is true, `remaining()` is 0); `stop()`, `begin()` and `start()` clear it.

### Changed

- `examples/Debounce`: falling-edge detection, so a held button gives one event per press; the
  README now says plainly that `ChronoDebounce` is a rate limiter (use e.g. Bounce2 for contact
  bounce).
- Documentation: `start()`/`restart()` is not a resume and differs from `ChronoStopwatch::start()`;
  `repeat(ms, 0)` means forever; repeat counts are clamped; the portability note no longer claims
  RP2350 in CI.

## [1.0.1] - 2026-12-28

### Added

- `scripts/release.py` - one-command release for maintainers: preflight checks (clean tree, `main`
  not behind `origin`, `gh` login, PlatformIO login with a wait for `pio account login`,
  `pio test -e native`), version bump in `library.properties` / `library.json` / `CHANGELOG.md`,
  commit + annotated tag, push, wait for CI on the tag, GitHub release from the CHANGELOG section
  and `pio pkg publish`. Modes: `--dry-run`, `--check`, `--notes`, `--skip-tests`, `--no-publish`,
  `--no-ci-wait`; `RELEASE.md` documents the process.
- CI runs `scripts/release.py --check`: `library.properties`, `library.json` and (on a tag build)
  the tag name have to agree.

### Changed

- Metadata: the `library.properties` sentence/paragraph and the `library.json` description now
  mention the N-shot mode and `trigger()`; `library.json` keywords add `n-shot` and `trigger`.
  No code changes.
- `LICENSE`: copyright name `Majroo` -> `Majrooo`.

## [1.0.0] - 2026-12-27

### Added

- `ChronoTimer` - periodic, one-shot or N-shot millisecond timer:
  `due()` / `expired()`, `elapsed()`, `remaining()`, `start()` / `restart()` / `stop()`,
  `pause()` / `resume()`, `trigger()` (fire the next `due()` at once), `setPeriod()`,
  `period()`, `repeatsLeft()`, `ChronoTimer::once()` and `ChronoTimer::repeat()` factories,
  state queries `isRunning()` / `isPaused()` / `isOneShot()` / `isStopped()`.
  The repeat count is the second argument of the constructor and `begin()`:
  0 = forever (default), 1 = one-shot, N = N firings (max 255).
- `ChronoDebounce` - anti-repeat / lockout helper: `accept()`, `ready()`, `reset()`,
  `setLock()` / `lock()`, plus a default constructor (no lock time until `setLock()`).
- `ChronoStopwatch` - elapsed-time measurement: `start()`, `stop()`, `reset()`, `restart()`,
  `elapsed()`, `isRunning()`.
- 32-bit unsigned arithmetic everywhere, so the timers survive the `millis()` wraparound
  (about every 49.7 days).
- `CHRONO_TIMER_USER_CLOCK` build switch to inject a custom time source (unit tests,
  simulation, RTC, ...).
- Native unit tests (PlatformIO Unity + fake clock, 58 cases including wraparound for all
  three classes and compile-time size / trivially-copyable checks) and five examples
  (`BlinkWithoutDelay`, `PeriodicTasks`, `OneShot`, `RepeatNTimes`, `Debounce`).
- Documentation: English `README.md` and Slovak `README.sk.md`, `CONTRIBUTING.md`, issue and
  pull-request templates.
- Metadata for both registries: `library.properties` (Arduino Library Manager) and
  `library.json` (PlatformIO Registry).

[Unreleased]: https://github.com/Majrooo/ChronoTimer/compare/v1.2.0...HEAD
[1.2.0]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.2.0
[1.1.1]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.1.1
[1.1.0]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.1.0
[1.0.1]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.0.1
[1.0.0]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.0.0
