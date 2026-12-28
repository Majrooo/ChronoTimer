# Changelog

All notable changes to ChronoTimer are documented in this file.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and the project uses [semantic versioning](https://semver.org/).

## [Unreleased]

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

[Unreleased]: https://github.com/Majrooo/ChronoTimer/compare/v1.0.1...HEAD
[1.0.1]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.0.1
[1.0.0]: https://github.com/Majrooo/ChronoTimer/releases/tag/v1.0.0
