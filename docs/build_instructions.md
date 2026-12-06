# Build instructions

This project pins all of its dependencies to exact release tarballs and
fetches them at configure time: SDL3, GLAD, GLM and Dear ImGui are compiled
as part of the build. The first configure of a build directory needs
internet access; afterwards the sources are cached in the build directory
and reconfigures/builds work offline.

## Tools you need

* **git** – to obtain the source (a plain export of the repository works
  too; git is only needed for `clone`/`pull`)
* **CMake** >= 3.24
* **A C++20 compiler** – GCC >= 11, Clang >= 13, or MSVC 2019+ on Windows
* **Python 3** (any recent release, standard library only — no pip
  packages) – only used by `scripts/update_deps.py` to update dependencies;
  not needed to build
* **Internet access** – for the first configure of a build directory, to
  download the pinned tarballs
* **A graphics driver** that provides an OpenGL 4.3+ core profile context
  (4.6 is requested, but 4.3 is the minimum that works) – needed to *run*
  the demo, not to build it

## System build dependencies

The pinned dependencies themselves impose these requirements on the build
host:

| Pinned dep | System packages needed to build it |
| ----------- | ---------------------------------- |
| **SDL3** | OpenGL development files, plus the X11 and Wayland video-driver development libraries (the lists below) |
| **Dear ImGui** | none – compiled from its fetched sources against SDL3/GLM/GLAD |
| **GLM** | none – header-only |
| **GLAD** | none – pre-generated loader checked in under `deps/glad` |

Audio, joystick and other SDL3 subsystems are optional: the dummy/disk
audio and virtual joystick drivers are always available, so no extra
packages are required for a working build.

### Linux (Debian/Ubuntu) system packages

Install everything in one shot (the same list the CI uses):

```sh
sudo apt-get install -y \
    cmake g++ git \
    libgl-dev libegl-dev \
    libx11-dev libx11-xcb-dev libxext-dev libxrandr-dev libxi-dev \
    libxcursor-dev libxfixes-dev libxss-dev \
    libxkbcommon-dev libwayland-dev \
    libgl1-mesa-dri
```

What each package is for:

| Package | Provides |
| --------------------- | ------------------------------------------------- |
| `libgl-dev`, `libegl-dev` | OpenGL/EGL development headers (the project's `find_package(OpenGL)`, and SDL3's GL integration) |
| `libx11-dev` | Xlib and the X11-xcb headers — SDL3's X11 video driver core |
| `libxext-dev` | Xext, and the Xdbe/shape/sync extension headers SDL3 checks for |
| `libxi-dev` | XInput2 (SDL3's mouse/touch/scroll wheel support on X11) |
| `libxrandr-dev` | Xrandr (resize/rotation; on by default in SDL3) |
| `libxcursor-dev` | Xcursor (cursor themes) |
| `libxfixes-dev` | Xfixes (pointer barriers, used with XInput2) |
| `libxss-dev` | X screensaver extension |
| `libxkbcommon-dev` | keyboard handling for the Wayland driver |
| `libwayland-dev` | the Wayland video driver |
| `libgl1-mesa-dri` | Mesa software GPU drivers (fallback when no 3D-accelerated driver is available; your real driver is fine too) |

> **Install the full set, or none at all.** SDL3 enables most X11
> extensions by default and *fails the build* (it does not degrade
> gracefully) on Linux when one of them is missing — so a partial install
> breaks configure with `Couldn't find dependency package for ...`. If you
> really want to disable an extension, configure with e.g.
> `-DSDL_X11_XCURSOR=OFF` to match the packages you have.

To run the demo on a headless machine (no display server), add `xvfb` and
`mesa-utils` and launch it under `xvfb-run` — note the Mesa software
renderer (llvmpipe) may not reach the GL 4.6 the demo requires, so in
practice a real 3D-accelerated driver is what gets tested.

### Linux (Fedora) system packages

Same set, Fedora package names (verified against the Fedora 45 repos):

```sh
sudo dnf install -y \
    cmake gcc-c++ git \
    mesa-libGL-devel mesa-libEGL-devel \
    libX11-devel libXext-devel libXi-devel libXrandr-devel \
    libXcursor-devel libXfixes-devel libXScrnSaver-devel \
    libxkbcommon-devel wayland-devel libdecor-devel
```

Notes:
* Fedora's screensaver package is named `libXScrnSaver-devel` (there is no
  `libXss-devel`), and there is no separate `libX11-xcb-devel` — the
  `X11-xcb.h` header ships inside `libX11-devel`.
* `libdecor-devel` covers SDL3's Wayland client-side decorations
  (`SDL_WAYLAND_LIBDECOR`, on by default).

### macOS / Windows (MSVC) system packages

No packages to install: on macOS OpenGL comes from the system (deprecated
by Apple but present), and on Windows the OpenGL entry point is provided
by the OS with SDL3's native video driver. On Windows use the "Developer
Command Prompt for Visual Studio" (or the equivalent) so `cmake` and `cl`
are on the `PATH`.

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

## Building

```sh
git clone https://github.com/jamellysmelly/opengl_demo.git
cd opengl_demo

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

Print the usage text and exit:

```sh
./build/demo --help      # or: ./build/demo -h
```

Exit codes: `0` on success (including `--version`/`--help`), `1` on a bad
argument or a runtime failure (the reason is printed to stderr).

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

It exits with code 0 on success (1 on failure). CI does **not** run this —
the headless runners cannot provide the GL context it needs (see above) — so
run it yourself before submitting a change, and first thing if the demo
crashes on your machine.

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
