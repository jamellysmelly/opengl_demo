# Build instructions

This project vendors all of its dependencies under `deps/`, so building it
only requires CMake and a C/C++ compiler. Nothing else needs to be installed
or configured: SDL3, GLAD, GLM and Dear ImGui are compiled as part of the
build.

## External dependencies (vendored)
* **SDL3** v3.4.22 (https://github.com/libsdl-org/SDL/)
* **GLAD** v2.0.8 (generated for the OpenGL 4.6 core profile, from
  https://github.com/Dav1dde/glad)
* **GLM** v1.0.3 (https://github.com/g-truc/glm/)
* **Dear ImGui** v1.93.1 (https://github.com/ocornut/imgui/)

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

The executable is produced at `build/demo`.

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
