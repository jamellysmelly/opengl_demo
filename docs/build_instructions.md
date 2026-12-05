# Build instructions

This project pins all of its dependencies to exact release tarballs and
fetches them at configure time, so building it only requires CMake and a
C/C++ compiler. Nothing else needs to be installed or configured: SDL3, GLAD,
GLM and Dear ImGui are compiled as part of the build. The first configure of a
build directory needs internet access; afterwards the sources are cached in
the build directory and reconfigures/builds work offline.

## External dependencies (pinned)
* **SDL3** v3.4.22 (https://github.com/libsdl-org/SDL/)
* **GLAD** v2.0.8 (generated for the OpenGL 4.6 core profile, from
  https://github.com/Dav1dde/glad)
* **GLM** v1.0.3 (https://github.com/g-truc/glm/)
* **Dear ImGui** v1.93.1 (https://github.com/ocornut/imgui/)

SDL3, GLM and Dear ImGui are pinned in `cmake/deps.cmake` as a URL plus a
sha256 hash, so a build always compiles exactly the bytes the hash
describes. GLAD is the exception: `deps/glad` is generated code that stays in
the repository and changes rarely (regenerate it with the `glad` command
shown at the top of `cmake/deps.cmake`).

## Updating dependencies
Bump a dependency to a newer release (or any exact tag) with:

```sh
python3 scripts/update_deps.py                 # update everything to the latest releases
python3 scripts/update_deps.py imgui=v1.94.0   # or pin one dep to a specific tag
python3 scripts/update_deps.py --check         # just report which pins are stale
```

The script rewrites the pin lines in `cmake/deps.cmake` (URL + sha256) and,
with `--build`, reconfigures and rebuilds so any breaking changes surface
immediately. Reconfigure an existing build directory afterwards
(`cmake -B build`) so the new tarball is fetched. Then commit
`cmake/deps.cmake`.

## Build tools you need
* CMake >= v3.24
* A C++20 compiler (GCC >= 11 or Clang >= 13; MSVC 2019 or newer on Windows)
* A graphics driver that provides an OpenGL 4.3+ core profile context
  (4.6 is requested, but 4.3 is the minimum that works)

On Linux, SDL3's X11 and Wayland video drivers are enabled automatically when
the matching development packages are present (libx11, libxkbcommon,
libwayland, libxext, libxrandr, ...). They are optional at build time, so the
build still succeeds without them.

## Building

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

The executable is produced at `build/demo`. SDL3 is linked statically into
it, so `build/demo` is a single file: copy it to another machine of the
same architecture and it runs as long as that machine has a working X11 or
Wayland desktop (SDL's windowing support loads the system's libX11/libwayland
at run time). No SDL installation and no libraries copied alongside it.

**Copying the binary between machines with different glibc versions:** a
binary only runs on machines whose glibc is the same or *newer* than the
one it was built with (e.g. one built on Fedora 45 / glibc 2.44 will fail on
Debian 13 / glibc 2.41 with `version 'GLIBC_2.xx' not found`). Since this
repository is a complete build recipe, the portable approach is to build on
your *oldest* target machine — that binary then runs on all of them.

## Running

```sh
./build/demo
```

Print the version and exit:

```sh
./build/demo --version   # or: ./build/demo -v
```

* **ESC** shows the close confirmation popup.
* **F11** toggles fullscreen.
* Everything else is driven from the ImGui windows. The main window also
  reports the swap interval the driver is actually using, so you can confirm
  vsync really is on.

## Self test

A short smoke test boots the engine, renders a few frames across every
polygon, shader and camera axis combination, checks for GL errors, and shuts
down cleanly:

```sh
./build/demo --selftest
```

It exits with code 0 on success. This is what the CI workflow runs, and it is
the first thing to try if the demo crashes on your machine.

## Troubleshooting
* **`OpenGL core profile 4.3 or newer is required`** – your driver only
  exposes an older context. Update the graphics driver, or (on Linux) make
  sure the proprietary driver rather than a fallback is in use.
* **Window opens but nothing renders / immediate crash** – run
  `./build/demo --selftest` and read the output; it reports the GL version,
  the renderer, and any GL error it encounters.
* **SDL cannot find a video driver** – on Linux install the X11/Wayland
  development packages listed above, or build under WSL/Windows where the
  native driver is used.
