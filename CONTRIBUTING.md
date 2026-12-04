# Contributing

All contributions are welcome! This is a personal project kept simple and
readable on purpose, so please match the existing style when you change
something.

## General guidelines
* Keep it readable. The whole point of this project is that a new person can
  read the code top to bottom and understand what it does.
* Keep it cross platform. If you touch windowing or GL code, make sure it
  still works on both Linux and Windows.
* Don't add a dependency that can't be vendored under `deps/`. Everything the
  build needs lives in the repository.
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
terms. The vendored dependencies under `deps/` retain their own licenses
(zlib, MIT, and BSD) and are compatible with this project's license.
