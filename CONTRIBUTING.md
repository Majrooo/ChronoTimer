# Contributing to ChronoTimer

Thanks for taking the time to help! ChronoTimer is deliberately small: **one header, no
dependencies, no allocations, no callbacks**. Every change is judged by whether it keeps that
promise.

## Reporting a bug

Open an issue with the *Bug report* template and include:

* what you expected and what happened instead,
* a **minimal sketch** (10 lines are usually enough),
* the ChronoTimer version (or the commit hash), the board and the Arduino core / PlatformIO
  platform version.

If you can reproduce it on the host, a failing unit test is even better than a sketch.

## Proposing a feature

Please open an issue *before* writing code. Feature requests are welcome as long as they do not
add a second header, dynamic memory, callbacks or a build dependency. Adding a method costs
flash on every AVR that links the header, so "can the sketch do this in one line?" is always
the first question.

## Development

Requirements: [PlatformIO](https://platformio.org/) (CLI `pio` or the VS Code extension).

```sh
pio test -e native                              # host unit tests (Unity + fake clock)
pio ci --lib="." --board=uno examples/OneShot   # compile one example for a board
```

The CI runs the tests, compiles all examples for `uno`, `esp32dev`, `nodemcuv2`, `pico`
(RP2040) and `uno_r4_minima`, and runs `arduino-lint` with the Arduino Library Manager
submission checks.

### Rules for a change

1. **`src/ChronoTimer.h` stays C++98-clean** — no STL, no `auto`, no `constexpr`, no lambdas.
   The tests may use C++11 (`-std=gnu++11` is set for the `native` env only).
2. **Footprint** — `sizeof(ChronoTimer) <= 16`, `sizeof(ChronoDebounce) <= 12`,
   `sizeof(ChronoStopwatch) <= 12`, `sizeof(ChronoRate<N>) == 4*N + 4`, and all four stay
   trivially copyable (checked by `static_assert` in the tests).
3. **Every behaviour change gets a unit test** (and a wraparound test if time arithmetic is
   involved).
4. **API changes touch all of**: `src/ChronoTimer.h`, the unit tests, `README.md`,
   `README.sk.md` (the Slovak version must stay in sync), `keywords.txt` and `CHANGELOG.md`.
5. **`CHANGELOG.md`** — add an entry under `[Unreleased]` (Keep a Changelog style, imperative
   mood, one bullet per user-visible change).
6. **Versioning** — semantic versioning; releases are made by the maintainers, see
   [RELEASE.md](RELEASE.md). The version lives in `library.properties`, `library.json` and the
   git tag — `scripts/release.py` bumps them together.
7. **Line endings** — LF (`.gitattributes` takes care of it); 2-space indent, `///` doc comments
   on every public member.

## Pull requests

Keep the change focused and fill in the checklist in the PR template. Commits: imperative
subject, e.g. `feat: add N-shot repeat count`, `fix: ...`, `docs: ...`.

By contributing you agree that your work is released under the MIT licence (see `LICENSE`).
