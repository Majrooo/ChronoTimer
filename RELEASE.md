# Release Process

This guide describes how to publish a new release of **ChronoTimer** (maintainers only).

> **Important:** `CHANGELOG.md` is written in **English only**. Add the changes under
> `## [Unreleased]` before releasing - the script moves that section into the new version.

## Prerequisites

- All changes for the new version are committed and pushed to `main`
- Clean git working tree, `main` up to date with `origin/main`
- GitHub CLI authenticated (`gh auth status`)
- PlatformIO account logged in (`pio account login`; a login lasts about **7 days** - the script
  checks it first, prints the login command and **waits until you are logged in**)
- `pio` does not have to be on `PATH` - the script looks on `PATH` and in
  `%USERPROFILE%\.platformio\penv\Scripts\` (`~/.platformio/penv/bin/` on Linux/macOS);
  override with `--pio <path>` or the `PIO` environment variable

## Step-by-step

### 1. Update CHANGELOG.md

Add the changes to the `## [Unreleased]` section (English only, [Keep a Changelog](https://keepachangelog.com/) style):

```markdown
## [Unreleased]

### Added
- New feature 1

### Fixed
- Bug fix 1

### Changed
- Change description 1
```

### 2. Run the release script

```sh
python scripts/release.py patch    # 1.0.0 -> 1.0.1 (bug fixes, metadata, documentation)
python scripts/release.py minor    # 1.0.0 -> 1.1.0 (new API / features)
python scripts/release.py major    # 1.0.0 -> 2.0.0 (breaking changes)
python scripts/release.py 1.2.0    # explicit version
```

What it does:

1. **preflight** - clean tree, on `main`, not behind `origin/main`, `gh` logged in, PlatformIO
   logged in (if not: prints the `pio account login` command and waits for you)
2. **tests** - `pio test -e native` (skip with `--skip-tests`)
3. **bump** - `library.properties`, `library.json` and `CHANGELOG.md` (`[Unreleased]` becomes
   `## [X.Y.Z] - <date>`, a fresh empty `[Unreleased]` is added, the compare/tag links are updated)
4. **commit + tag** - `chore: bump version to X.Y.Z` and annotated tag `vX.Y.Z`
5. **push** - `origin main` and the tag
6. **CI** - waits for the CI run on the tag (native tests, 5 example boards, `arduino-lint`); stops on failure
7. **GitHub release** - `gh release create` with the CHANGELOG section as the release notes
8. **PlatformIO registry** - `pio pkg publish` + `pio pkg show` verification (skip with `--no-publish`)

Flags: `--dry-run` (preflight + prints the diff, changes nothing), `--yes` (no confirmation prompt),
`--no-publish`, `--no-ci-wait`, `--ci-timeout <min>`, `--skip-tests`, `--pio <path>`.

### 3. Verify

- `gh release view vX.Y.Z` - the release exists with the notes
- `pio pkg show -t library <owner>/ChronoTimer` - the new version is listed in the registry
- **Arduino Library Manager** picks the new tag up automatically (about a day); the indexer log lives at
  `https://downloads.arduino.cc/libraries/logs/github.com/<owner>/<repo>/`
  A `arduino/library-registry` PR is only needed when the repository URL or the library name changes
  (see [maintenance requests](https://github.com/arduino/library-registry/blob/main/maintenance-requests.md))
- Projects using `^1.0.0` get the new version with `pio pkg update`

## Quick summary

```sh
# 1. add the changes to CHANGELOG.md -> [Unreleased]

# 2. do everything else (preflight, bump, commit, tag, push, CI, release, publish)
python scripts/release.py patch
```

## Other modes

```sh
python scripts/release.py --check          # version consistency (runs in CI on every push and tag)
python scripts/release.py --notes v1.0.0   # print the CHANGELOG section of a version
python scripts/release.py --dry-run patch  # preflight + what would change
```

## Troubleshooting

### "PlatformIO: NOT LOGGED IN"
Run `pio account login` in another terminal - the script waits and continues by itself.
A login lasts about 7 days (the short-lived access token is refreshed automatically).

### "the git working tree is not clean" / "not on main" / "behind origin/main"
Commit or stash your changes, switch to `main` and `git pull` first.

### CI failed on the tag
The script stops and prints the run URL. Fix the problem on `main` and release again - the failed
tag stays where it is, so bump the patch version again.

### "pio pkg publish" says the version already exists
`library.json` / `library.properties` must carry a version that is not in the registry yet - bump again.

### Something was published by mistake
A PlatformIO package version can be unpublished for 72 hours after publishing; after that, release a
fixed version instead. **Never amend or force-push a published tag** - Arduino Library Manager and the
PlatformIO registry index exactly that commit.
