#!/usr/bin/env python3
"""Release helper for ChronoTimer.

One command for a release (local, interactive):

    python scripts/release.py patch|minor|major|X.Y.Z

    preflight -> bump library.properties / library.json / CHANGELOG.md
             -> commit + annotated tag -> push main + tag
             -> wait for CI on the tag -> GitHub Release from CHANGELOG
             -> pio pkg publish -> verify in the registry

Other modes:

    python scripts/release.py --dry-run patch   # preflight + show the diff, change nothing
    python scripts/release.py --check           # version consistency (used by CI)
    python scripts/release.py --notes [TAG]     # print the CHANGELOG section of a version

Options: --yes (no prompt), --skip-tests, --no-publish, --no-ci-wait, --pio PATH

The script carries no identity of its own: the PlatformIO owner comes from
`pio account show` and the GitHub owner/name from the `origin` remote.
"""

import argparse
import difflib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROPS = ROOT / "library.properties"
JSON_FILE = ROOT / "library.json"
CHANGELOG = ROOT / "CHANGELOG.md"


def out(msg=""):
    sys.stdout.write(str(msg) + "\n")
    sys.stdout.flush()


def ascii_only(text):
    return text.encode("ascii", "replace").decode("ascii")


def die(msg):
    out("[error] " + msg)
    sys.exit(1)


def run(cmd, check=True):
    r = subprocess.run(
        cmd,
        cwd=str(ROOT),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if check and r.returncode != 0:
        die(
            "command failed (%d): %s\n%s%s"
            % (
                r.returncode,
                " ".join(cmd),
                ascii_only(r.stdout.strip()),
                ascii_only(r.stderr.strip()),
            )
        )
    return r


def git(*args, **kwargs):
    return run(["git", "-c", "core.pager=cat"] + list(args), **kwargs)


def gh(*args, **kwargs):
    return run(["gh"] + list(args), **kwargs)


def find_pio(explicit=None):
    candidates = []
    if explicit:
        candidates.append(explicit)
    if os.environ.get("PIO"):
        candidates.append(os.environ["PIO"])
    on_path = shutil.which("pio")
    if on_path:
        candidates.append(on_path)
    home = Path.home() / ".platformio" / "penv"
    candidates += [
        str(home / "Scripts" / "pio.exe"),
        str(home / "Scripts" / "pio"),
        str(home / "bin" / "pio"),
    ]
    for cand in candidates:
        if cand and Path(cand).exists():
            return cand
    die("PlatformIO CLI not found - install PlatformIO or set the PIO env variable")


def pio_login_hint():
    """The command to log in, written with %USERPROFILE% / ~ instead of a real path."""
    if os.name == "nt":
        return "%USERPROFILE%\\.platformio\\penv\\Scripts\\pio.exe account login"
    return "~/.platformio/penv/bin/pio account login"


# --- versions ---------------------------------------------------------------

SEMVER = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")


def parse_version(text):
    m = SEMVER.match(text.strip())
    if not m:
        die("not a semantic version: %r (expected X.Y.Z)" % text)
    return tuple(int(g) for g in m.groups())


def bump_version(current, spec):
    cur = parse_version(current)
    if spec in ("major", "minor", "patch"):
        major, minor, patch = cur
        if spec == "major":
            return "%d.0.0" % (major + 1)
        if spec == "minor":
            return "%d.%d.0" % (major, minor + 1)
        return "%d.%d.%d" % (major, minor, patch + 1)
    new = parse_version(spec)
    if new <= cur:
        die("new version %s is not greater than the current %s" % (spec, current))
    return spec


def read_versions():
    props = PROPS.read_text(encoding="utf-8")
    m = re.search(r"^version=(.+)$", props, re.M)
    if not m:
        die("library.properties: no 'version=' line")
    props_version = m.group(1).strip()
    data = json.loads(JSON_FILE.read_text(encoding="utf-8"))
    json_version = str(data.get("version", "")).strip()
    return props_version, json_version, data


def set_version_props(text, version):
    return re.sub(r"^version=.*$", "version=" + version, text, count=1, flags=re.M)


def set_version_json(text, version):
    return re.sub(r'("version"\s*:\s*")[^"]*(")', r"\g<1>" + version + r"\g<2>", text, count=1)


# --- CHANGELOG.md (Keep a Changelog) ---------------------------------------

def changelog_unreleased_body(text):
    m = re.search(r"^## \[Unreleased\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.M | re.S)
    return m.group(1) if m else None


def changelog_section(text, version):
    """The body of '## [version]' (without the heading and the link references)."""
    marker = "## [%s]" % version
    idx = text.find(marker)
    if idx < 0:
        return None
    rest = text[idx:]
    nxt = rest.find("\n## [", 1)
    if nxt >= 0:
        rest = rest[:nxt]
    lines = rest.splitlines()[1:]
    while lines and (not lines[-1].strip() or lines[-1].startswith("[")):
        lines.pop()
    return "\n".join(lines).strip("\n")


def changelog_bump(text, old_version, new_version, today, slug):
    body = changelog_unreleased_body(text)
    if body is None:
        die("CHANGELOG.md: no '## [Unreleased]' section")
    if not body.strip():
        die("CHANGELOG.md: '[Unreleased]' is empty - describe the changes first")
    text = text.replace(
        "## [Unreleased]", "## [Unreleased]\n\n## [%s] - %s" % (new_version, today), 1
    )
    old_ref = "compare/v%s...HEAD" % old_version
    if old_ref not in text:
        die("CHANGELOG.md: no '[Unreleased]: ...%s' link reference at the bottom" % old_ref)
    text = text.replace(old_ref, "compare/v%s...HEAD" % new_version, 1)
    tag_url = "https://github.com/%s/releases/tag/v%s" % (slug, new_version)
    text = re.sub(
        r"(^\[Unreleased\]:[^\n]*\n)",
        lambda m: m.group(1) + "[%s]: %s\n" % (new_version, tag_url),
        text,
        count=1,
        flags=re.M,
    )
    return text


# --- misc helpers -----------------------------------------------------------

def repo_slug():
    url = git("remote", "get-url", "origin").stdout.strip()
    m = re.search(r"github\.com[:/]([^/]+)/([^/]+?)(?:\.git)?$", url)
    if not m:
        die("cannot parse the GitHub slug from the origin remote: %s" % url)
    return "%s/%s" % (m.group(1), m.group(2))


def pio_username(pio):
    r = run([pio, "account", "show", "--json-output"], check=False)
    if r.returncode != 0:
        return None
    try:
        return (json.loads(r.stdout).get("profile") or {}).get("username")
    except Exception:
        return None


def wait_for_pio_login(pio, dry_run):
    user = pio_username(pio)
    if user:
        out("      PlatformIO: logged in as %s" % user)
        return user
    out("      PlatformIO: NOT LOGGED IN (a login lasts about 7 days)")
    out("                  run in another terminal:")
    out("                      " + pio_login_hint())
    if dry_run:
        out("                  [dry-run] the real run would wait here for the login")
        return None
    out("                  waiting for the login ... (Ctrl+C to abort)")
    started = time.time()
    while True:
        time.sleep(5)
        user = pio_username(pio)
        if user:
            out("      PlatformIO: logged in as %s (waited %ds)" % (user, int(time.time() - started)))
            return user
        pending = int(time.time() - started)
        sys.stdout.write("\r                  still waiting ... %ds " % pending)
        sys.stdout.flush()


def show_diff(label, old, new):
    diff = difflib.unified_diff(
        old.splitlines(True), new.splitlines(True), fromfile="a/" + label, tofile="b/" + label, n=1
    )
    text = "".join(diff)
    if text:
        out(text.rstrip("\n"))


def cmd_check():
    props_version, json_version, _ = read_versions()
    out("library.properties: %s" % props_version)
    out("library.json:       %s" % json_version)
    if props_version != json_version:
        die("version mismatch: library.properties=%s, library.json=%s" % (props_version, json_version))
    ref = os.environ.get("GITHUB_REF", "")
    if ref.startswith("refs/tags/"):
        tag = ref[len("refs/tags/"):]
        out("git tag:            %s" % tag)
        if tag != "v" + props_version:
            die("tag %s does not match the version %s (expected v%s)" % (tag, props_version, props_version))
    section = changelog_section(CHANGELOG.read_text(encoding="utf-8"), props_version)
    if not section:
        die("CHANGELOG.md has no section '## [%s]' for the current version" % props_version)
    out("CHANGELOG.md:       section [%s] present" % props_version)
    out("OK")
    return 0


def cmd_notes(tag):
    if not tag:
        ref = os.environ.get("GITHUB_REF", "")
        if ref.startswith("refs/tags/"):
            tag = ref[len("refs/tags/"):]
        else:
            tag = "v" + read_versions()[0]
    version = tag[1:] if tag.startswith("v") else tag
    section = changelog_section(CHANGELOG.read_text(encoding="utf-8"), version)
    if not section:
        die("CHANGELOG.md has no section '## [%s]'" % version)
    out(section)
    return 0


# --- release steps ----------------------------------------------------------

def write_lf(path, text):
    with open(str(path), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)


def wait_for_ci(tag, sha, timeout_min):
    out("      waiting for CI on %s (up to %d min) ..." % (tag, timeout_min))
    started = time.time()
    deadline = started + timeout_min * 60
    last_print = 0
    while time.time() < deadline:
        proc = gh(
            "run", "list", "--workflow", "ci.yml", "--limit", "20",
            "--json", "databaseId,headSha,headBranch,status,conclusion,url",
            check=False,
        )
        runs = []
        if proc.returncode == 0:
            try:
                runs = json.loads(proc.stdout)
            except Exception:
                runs = []
        for item in runs:
            if item.get("headSha") != sha or item.get("headBranch") != tag:
                continue
            if item.get("status") != "completed":
                break
            if item.get("conclusion") == "success":
                out("      CI passed: %s" % item.get("url"))
                return
            die("CI failed on %s: %s" % (tag, item.get("url")))
        elapsed = int(time.time() - started)
        if elapsed - last_print >= 30:
            out("      ... %ds" % elapsed)
            last_print = elapsed
        time.sleep(10)
    die("CI on %s did not finish within %d min - check the Actions tab" % (tag, timeout_min))


def create_release(name, tag, version):
    section = changelog_section(CHANGELOG.read_text(encoding="utf-8"), version)
    if not section:
        die("CHANGELOG.md has no section '## [%s]'" % version)
    fd, path = tempfile.mkstemp(prefix="ct-notes-", suffix=".md")
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as fh:
            fh.write(section + "\n")
        gh("release", "create", tag, "--title", "%s %s" % (name, version), "--notes-file", path)
    finally:
        try:
            os.unlink(path)
        except OSError:
            pass


def registry_versions(username, name):
    """Version names of the package in the PlatformIO registry (None when unavailable)."""
    import urllib.request

    url = "https://api.registry.platformio.org/v3/packages/%s/library/%s" % (username, name)
    try:
        with urllib.request.urlopen(url, timeout=15) as resp:
            data = json.loads(resp.read().decode("utf-8"))
    except Exception:
        return None
    return [str(v.get("name")) for v in data.get("versions", [])]


def publish(pio, username, name, version, timeout_s=180):
    run([pio, "pkg", "publish", "--owner", username, "--no-interactive"])
    # 'pio pkg show' caches the registry response, so ask the registry API directly
    out("      waiting for the registry to list %s (up to %d min) ..." % (version, timeout_s // 60))
    started = time.time()
    last_print = 0
    while time.time() - started < timeout_s:
        versions = registry_versions(username, name)
        if versions and version in versions:
            out("      registry: %s/%s %s (versions: %s)" % (username, name, version, ", ".join(versions)))
            return
        elapsed = int(time.time() - started)
        if elapsed - last_print >= 15:
            out("      ... %ds" % elapsed)
            last_print = elapsed
        time.sleep(5)
    die("published, but the registry does not list %s after %ds - check "
        "https://registry.platformio.org/libraries/%s/%s" % (version, timeout_s, username, name))


def main():
    ap = argparse.ArgumentParser(description="Release helper for ChronoTimer.")
    ap.add_argument("version", nargs="?", help="patch | minor | major | X.Y.Z")
    ap.add_argument("--check", action="store_true", help="verify the version metadata (CI)")
    ap.add_argument("--notes", nargs="?", const="", default=None, metavar="TAG",
                    help="print the CHANGELOG section (default: current version / tag)")
    ap.add_argument("--dry-run", action="store_true", help="preflight + show the diff, change nothing")
    ap.add_argument("--yes", action="store_true", help="do not ask for confirmation")
    ap.add_argument("--skip-tests", action="store_true", help="skip 'pio test -e native'")
    ap.add_argument("--no-publish", action="store_true", help="skip 'pio pkg publish'")
    ap.add_argument("--no-ci-wait", action="store_true", help="do not wait for the CI run on the tag")
    ap.add_argument("--ci-timeout", type=int, default=15, help="minutes to wait for CI (default 15)")
    ap.add_argument("--pio", default=None, help="path to the pio executable")
    args = ap.parse_args()

    os.chdir(str(ROOT))

    if args.check:
        return cmd_check()
    if args.notes is not None:
        return cmd_notes(args.notes)
    if not args.version:
        ap.error("give a version: patch | minor | major | X.Y.Z  (or use --check / --notes)")

    slug = repo_slug()
    pio = find_pio(args.pio)
    props_version, json_version, meta = read_versions()
    if props_version != json_version:
        die("library.properties (%s) and library.json (%s) disagree" % (props_version, json_version))
    new_version = bump_version(props_version, args.version)
    name = meta.get("name") or "library"
    tag = "v" + new_version
    today = date.today().isoformat()

    out("[1/8] preflight")
    if git("status", "--porcelain").stdout.strip():
        die("the git working tree is not clean - commit or stash your changes first")
    branch = git("rev-parse", "--abbrev-ref", "HEAD").stdout.strip()
    if branch != "main":
        die("releases are made from 'main' (current branch: %s)" % branch)
    git("fetch", "origin")
    counts = git("rev-list", "--left-right", "--count", "HEAD...origin/main").stdout.split()
    if len(counts) == 2 and int(counts[1]) > 0:
        die("local 'main' is %s commit(s) behind origin/main - pull first" % counts[1])
    if gh("auth", "status", check=False).returncode != 0:
        die("GitHub CLI is not authenticated - run 'gh auth login'")
    out("      git: clean, on main, up to date with origin/main")
    out("      GitHub CLI: ok")
    username = wait_for_pio_login(pio, args.dry_run)
    out("      target: %s -> %s (tag %s)" % (props_version, new_version, tag))

    out("[2/8] tests")
    if args.skip_tests:
        out("      skipped (--skip-tests)")
    else:
        run([pio, "test", "-e", "native"])
        out("      pio test -e native: passed")

    out("[3/8] bump")
    props_old = PROPS.read_text(encoding="utf-8")
    json_old = JSON_FILE.read_text(encoding="utf-8")
    cl_old = CHANGELOG.read_text(encoding="utf-8")
    props_new = set_version_props(props_old, new_version)
    json_new = set_version_json(json_old, new_version)
    cl_new = changelog_bump(cl_old, props_version, new_version, today, slug)
    out("      library.properties %s -> %s" % (props_version, new_version))
    out("      library.json       %s -> %s" % (props_version, new_version))
    out("      CHANGELOG.md       [Unreleased] -> [%s] - %s" % (new_version, today))
    if args.dry_run:
        out("")
        show_diff("library.properties", props_old, props_new)
        show_diff("library.json", json_old, json_new)
        show_diff("CHANGELOG.md", cl_old, cl_new)
        out("")
        out("[dry-run] nothing was written, committed or pushed")
        return 0
    if not args.yes:
        answer = input("proceed with commit, tag, push, release and publish? [y/N] ")
        if answer.strip().lower() not in ("y", "yes"):
            out("aborted")
            return 1
    write_lf(PROPS, props_new)
    write_lf(JSON_FILE, json_new)
    write_lf(CHANGELOG, cl_new)

    out("[4/8] commit + tag")
    git("add", "library.properties", "library.json", "CHANGELOG.md")
    git("commit", "-m", "chore: bump version to %s" % new_version)
    git("tag", "-a", tag, "-m", "%s %s" % (name, new_version))
    out("      commit 'chore: bump version to %s' + annotated tag %s" % (new_version, tag))

    out("[5/8] push")
    git("push", "origin", "main")
    git("push", "origin", tag)
    out("      pushed main and %s" % tag)

    sha = git("rev-parse", tag + "^{commit}").stdout.strip()
    out("[6/8] CI on %s" % tag)
    if args.no_ci_wait:
        out("      skipped (--no-ci-wait)")
    else:
        wait_for_ci(tag, sha, args.ci_timeout)

    out("[7/8] GitHub release")
    create_release(name, tag, new_version)
    out("      https://github.com/%s/releases/tag/%s" % (slug, tag))

    out("[8/8] PlatformIO registry")
    if args.no_publish:
        out("      skipped (--no-publish) - run 'pio pkg publish --owner %s --no-interactive' later" % username)
    else:
        publish(pio, username, name, new_version)

    out("")
    out("done: %s %s" % (name, new_version))
    out("  - Arduino Library Manager picks the new tag up automatically (about a day)")
    out("  - projects on '%s/%s@^%s' get it with the next 'pio pkg update'" % (username, name, props_version))
    return 0


if __name__ == "__main__":
    sys.exit(main())
