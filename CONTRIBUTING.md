# Contributing

All contributions are welcome! This is a personal project kept simple and
readable on purpose, so please match the existing style when you change
something.

## General guidelines
* Keep it readable. The whole point of this project is that a new person can
  read the code top to bottom and understand what it does.
* Linux is the primary platform. If you touch windowing or GL code, make
  sure it still builds on all three CI targets (Linux, Windows, macOS) and
  that `./build/demo --selftest` passes on your Linux machine (CI only
  builds — it does not run the demo). If you have Windows or macOS
  hardware, run `--selftest` there too — both are tested targets now.
* Dependencies are pinned as exact tarballs in `cmake/deps.cmake`; don't
  vendor source trees into the repository. Add a pin line for a new
  dependency (URL + sha256), or extend `scripts/update_deps.py` if it can be
  pulled from a GitHub release.
* Follow the existing naming and formatting.

## Commenting

This project is meant to be read top to bottom and reused as a template, so
the comments are part of the product, not an afterthought. The bar:

* **Every file has a purpose header** right after the license block: two to
  four lines saying what the file does and what it owns. A reader should not
  have to grep to learn a file's role.
* **Every public declaration documents its contract**: what it does, its
  units (degrees vs. radians, seconds vs. ms, 0..1 vs. 0..255), ownership
  (who frees what), and what it throws.
* **Non-obvious statements get a *why* comment**: the reasoning, the gotcha,
  or the bug it works around. A comment that merely restates the code
  ("`// create the program`") adds no value and buries the ones that do.
* **Magic numbers are named or derived**: if a literal like `24` appears, the
  comment shows where it comes from (24 bytes = 6 floats × 4).
* **Stale comments are a bug**: if the code changes and a comment no longer
  matches, update or delete the comment in the same change.
* **Grammar and readability are part of the bar**: a comment is prose meant
  to be read — write it in complete, correct sentences, and prefer the
  shortest phrasing that carries the meaning. Re-read anything you write
  before committing it.
* **No bloat or wordsalad**: every comment earns its lines. Cut restatements
  of the code, tangents, and second chances at the same point. Historical
  justifications ("the old code did X", "this used to crash") belong in the
  commit message, not in the comment — the comment states the current
  contract and, at most, the one *why* a reader needs. When a comment grows
  past a few lines, ask whether it is explaining the code or rationalising
  it.

## Build before you submit
Make sure your change builds cleanly and the self test passes:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/demo --selftest
```

Then run the demo normally (`./build/demo`) and confirm it behaves as
expected.

## Reporting issues
Please include:
* The operating system, architecture, and graphics driver.
* The output of `./build/demo --selftest`.
* The steps to reproduce the problem.

## Licensing
This project is licensed under the GNU General Public License v3.0 or later.
By contributing you agree that your contributions are licensed under the same
terms. The pinned third-party dependencies (SDL3, GLAD, GLM, Dear ImGui)
retain their own licenses (zlib, MIT, and BSD) and are compatible with this
project's license.
