#!/usr/bin/env python3
"""Update the pinned dependency tarballs in cmake/deps.cmake.

The build pins each dependency to an exact GitHub release tarball plus its
sha256 (see cmake/deps.cmake). This script looks up the latest upstream
release for each dependency, downloads the new tarball, and rewrites the pin
lines so the build fetches and verifies the new bytes.

GLAD is not managed here: deps/glad is generated code kept in the
repository, and it changes rarely. Regenerate it manually with:
  glad --api "gl:core=4.6" --out-path deps/glad --quiet --reproducible c

Usage:
  scripts/update_deps.py                 # update everything to the latest releases
  scripts/update_deps.py --check         # only report which pins are stale (exit 1 if any)
  scripts/update_deps.py --only imgui    # consider/update a single dependency
  scripts/update_deps.py imgui=v1.93.0   # pin a specific tag instead of the latest

Any dependency can be forced to a specific tag by passing name=tag arguments;
with no arguments the latest release of each (selected) dependency is used.

If GITHUB_TOKEN is set it is used for the GitHub API, which raises the
unauthenticated rate limit. Only the Python standard library is used.
"""

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEPS_FILE = os.path.join(REPO, "cmake", "deps.cmake")
GITHUB_API = "https://api.github.com"
CHUNK = 1024 * 1024

# How each dependency's release tarball is obtained.
#   repo  - the GitHub repository
#   kind  - "asset":   release asset named f"{asset}-{version}.tar.gz"
#           "archive": tag archive at /archive/refs/tags/<tag>.tar.gz
# For "asset" repos the release tag carries a prefix (e.g. release-3.4.22)
# while the asset file name uses the bare version (3.4.22).
DEPS = {
    "sdl3": {"repo": "libsdl-org/SDL", "kind": "asset", "asset": "SDL3", "tag_prefix": "release-"},
    "imgui": {"repo": "ocornut/imgui", "kind": "archive"},
    "glm": {"repo": "g-truc/glm", "kind": "archive"},
}

# Pin lines look like:  "sdl3|https://...|<64-hex-sha>"
# The leading whitespace is not fixed (the DEPS block could legitimately be
# re-indented), so any amount of leading space is accepted; the capture
# groups are what matter.
PIN_RE = re.compile(r'^\s*"([a-z0-9]+)\|([^|"]+)\|([0-9a-f]{64})"\s*$')


def github_get(url):
    """GET a GitHub API URL and return the raw body, or exit with the error.

    Uses GITHUB_TOKEN if set (higher rate limits); the 403/rate-limit body is
    printed so a failed run says why.
    """
    headers = {"User-Agent": "opengl_demo-update-deps", "Accept": "application/vnd.github+json"}
    token = os.environ.get("GITHUB_TOKEN")
    if token:
        headers["Authorization"] = f"Bearer {token}"
    req = urllib.request.Request(url, headers=headers)
    try:
        with urllib.request.urlopen(req) as resp:
            return resp.read()
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", "replace")
        raise SystemExit(f"error: GitHub API request failed ({e.code}): {url}\n{body}")
    except urllib.error.URLError as e:
        raise SystemExit(f"error: could not reach {url} ({e.reason})")


def latest_release(name):
    """The tag of the newest GitHub release for a dependency (e.g. 'v1.93.1').

    Uses the /releases/latest endpoint, which points at the most recent
    *published* release (drafts and pre-releases are excluded).
    """
    repo = DEPS[name]["repo"]
    data = json.loads(github_get(f"{GITHUB_API}/repos/{repo}/releases/latest"))
    tag = data.get("tag_name")
    if not tag:
        raise SystemExit(f"error: no tag_name in the latest release of {repo}")
    return tag


def tag_to_url(name, tag):
    """The download URL for a dependency's release tag.

    'archive' deps use the tag archive; 'asset' deps use a release asset
    whose file name uses the bare version (without the tag prefix, e.g.
    SDL3's release tag is 'release-3.4.22' but the asset is SDL3-3.4.22.tar.gz).
    """
    info = DEPS[name]
    if info["kind"] == "archive":
        return f"https://github.com/{info['repo']}/archive/refs/tags/{tag}.tar.gz"
    prefix = info.get("tag_prefix", "")
    version = tag[len(prefix):] if prefix and tag.startswith(prefix) else tag
    return f"https://github.com/{info['repo']}/releases/download/{tag}/{info['asset']}-{version}.tar.gz"


def tag_to_version(name, tag):
    """Version string for display (drops the SDL3 'release-' tag prefix)."""
    prefix = DEPS[name].get("tag_prefix", "")
    return tag[len(prefix):] if prefix and tag.startswith(prefix) else tag


def url_to_tag(name, url):
    """The tag a pinned URL corresponds to (for comparison, not display)."""
    m = re.search(r"tags/([^/]+)\.tar\.gz$", url)
    if m:
        return m.group(1)
    m = re.search(r"download/([^/]+)/", url)
    return m.group(1) if m else "?"


def download_hashed(url):
    """Download a tarball (streaming in chunks, not all into memory) and
    return its sha256 hex digest — the value that goes into the pin line."""
    req = urllib.request.Request(url, headers={"User-Agent": "opengl_demo-update-deps"})
    try:
        with urllib.request.urlopen(req) as resp:
            h = hashlib.sha256()
            while True:
                chunk = resp.read(CHUNK)
                if not chunk:
                    break
                h.update(chunk)
            return h.hexdigest()
    except urllib.error.HTTPError as e:
        raise SystemExit(f"error: could not download {url} ({e.code})")
    except urllib.error.URLError as e:
        raise SystemExit(f"error: could not download {url} ({e.reason})")


def read_pins():
    """Return the pin lines of cmake/deps.cmake as an ordered list of (name, url, sha256)."""
    pins = []
    with open(DEPS_FILE, encoding="utf-8") as f:
        for line in f:
            m = PIN_RE.match(line)
            if m:
                pins.append((m.group(1), m.group(2), m.group(3)))
    names = [p[0] for p in pins]
    missing = set(DEPS) - set(names)
    if missing:
        raise SystemExit(f"error: no pins for {', '.join(sorted(missing))} in {DEPS_FILE}")
    return pins


def write_pins(pins):
    block = "\n".join(f'    "{n}|{u}|{s}"' for n, u, s in pins)
    with open(DEPS_FILE, encoding="utf-8") as f:
        content = f.read()
    # The DEPS block is rewritten with the canonical 4-space indent above;
    # the match tolerates any existing indentation so a re-indented block is
    # still found (and normalised back) rather than reported as missing.
    new_content, count = re.subn(
        r'set\(DEPS\n(?:\s+"[a-z0-9]+\|[^"]*"\n?)+\)',
        f"set(DEPS\n{block}\n)",
        content,
    )
    if count != 1:
        raise SystemExit(f"error: could not find the DEPS block in {DEPS_FILE}")
    with open(DEPS_FILE, "w", encoding="utf-8") as f:
        f.write(new_content)


def build():
    """Reconfigure and rebuild the project (used with --build).

    This is where a dependency bump that breaks the API surfaces: the pins
    changed, the build now uses the new sources, and it either compiles or
    it does not.
    """
    print("\nReconfiguring and rebuilding (this is where breaking changes surface):")
    subprocess.run(["cmake", "-B", "build", "-DCMAKE_BUILD_TYPE=Release"], cwd=REPO, check=True)
    nproc = os.cpu_count() or 2
    subprocess.run(["cmake", "--build", "build", f"-j{nproc}"], cwd=REPO, check=True)


def main():
    """CLI entry point: parse arguments, build the update plan, print it,
    then (unless --check) download the new tarballs, hash them, and rewrite
    the pin lines in cmake/deps.cmake. Exits 1 under --check when any pin
    is stale."""
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("overrides", nargs="*", metavar="name=tag",
                        help="pin a dependency to a specific tag instead of the latest release")
    parser.add_argument("--check", action="store_true",
                        help="only report which pins are stale (exit 1 if any)")
    parser.add_argument("--only", action="append", default=[], metavar="NAME",
                        help="restrict to this dependency (repeatable)")
    parser.add_argument("--build", action="store_true",
                        help="reconfigure and rebuild after updating")
    args = parser.parse_args()

    overrides = {}
    for override in args.overrides:
        name, sep, tag = override.partition("=")
        if name not in DEPS or not sep or not tag:
            parser.error(f"invalid override {override!r} (want name=tag, name one of: {', '.join(DEPS)})")
        overrides[name] = tag

    if set(args.only) - set(DEPS):
        parser.error(f"unknown dependency in --only (valid: {', '.join(DEPS)})")
    selected = [n for n in DEPS if not args.only or n in args.only]

    pins = read_pins()
    pinned = {n: (u, s) for n, u, s in pins}
    by_name = {n: [i for i, p in enumerate(pins) if p[0] == n] for n, _, _ in pins}

    print(f"{'dependency':<12} {'pinned':<12} {'target':<12} status")
    plan = {}  # name -> target tag
    for name in selected:
        current_tag = url_to_tag(name, pinned[name][0])
        target_tag = overrides.get(name, latest_release(name))
        status = "up to date" if target_tag == current_tag else "stale"
        if name in overrides and target_tag != current_tag:
            status = "forced"
        plan[name] = target_tag
        print(f"{name:<12} {tag_to_version(name, current_tag):<12} "
              f"{tag_to_version(name, target_tag):<12} {status}")

    to_update = [n for n in selected if url_to_tag(n, pinned[n][0]) != plan[n]]

    if args.check:
        stale = [n for n in to_update if n not in overrides]
        if stale:
            print("\nStale pins (run without --check to update):")
            for n in stale:
                print(f"  {n}: pinned to {tag_to_version(n, url_to_tag(n, pinned[n][0]))}, "
                      f"latest is {tag_to_version(n, plan[n])}")
        sys.exit(1 if stale else 0)

    if not to_update:
        print("\nAll selected dependencies are already at their target versions.")
        if args.build:
            build()
        return

    for name in to_update:
        tag = plan[name]
        url = tag_to_url(name, tag)
        print(f"\n{name}: pinning {tag_to_version(name, tag)} -> {url}")
        print("downloading and hashing (this can take a minute for SDL3)...")
        sha = download_hashed(url)
        idx = by_name[name][0]
        pins[idx] = (name, url, sha)

    write_pins(pins)
    print(f"\nUpdated {os.path.relpath(DEPS_FILE, REPO)}")
    for name in to_update:
        print(f"  {name}: now pinned to {tag_to_version(name, plan[name])}")
    print("\nAn existing build directory keeps its old sources until you")
    print("reconfigure it (cmake -B build).")
    if args.build:
        build()


if __name__ == "__main__":
    main()
