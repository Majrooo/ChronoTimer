## What does this change?

<!-- One or two sentences: the problem and the fix. Link the issue if there is one. -->

## Checklist

- [ ] `pio test -e native` passes
- [ ] all examples still compile (`pio ci --lib="." --board=uno examples/<x>`)
- [ ] `CHANGELOG.md` has an entry under `[Unreleased]`
- [ ] API changes are reflected in `README.md`, `README.sk.md` and `keywords.txt`
- [ ] `src/ChronoTimer.h` stays C++98-clean, header-only and within the size limits
      (`sizeof(ChronoTimer) <= 16`, `ChronoDebounce` / `ChronoStopwatch` <= 12)
