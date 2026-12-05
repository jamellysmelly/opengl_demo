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
  builds — it does not run the demo).
* Dependencies are pinned as exact tarballs in `cmake/deps.cmake`; don't
  vendor source trees into the repository. Add a pin line for a new
  dependency (URL + sha256), or extend `scripts/update_deps.py` if it can be
  pulled from a GitHub release.
* Follow the existing naming and formatting. There is a `.clang-format` in the
  root — format your changes with it.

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
