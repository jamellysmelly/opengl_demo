# A cross platform OpenGL demo.

## Description
* Opens a window with an OpenGL rendering context and runs a tiny
  collection game — drive a cube with the keyboard or gamepad, collect the
  golden squares — rendered as a scene of 3D entities, with a GUI for
  colours, camera, shaders and debugging.

## Goals
* A proof of concept of an OpenGL program using modern tools/features.
* A template for future projects and educational use.
* As easy as possible to read and modify.

## Features
* Core profile OpenGL 4.3+ (4.6 requested) via a modern GLAD loader.
* SDL3 for windowing, input, gamepad and the OpenGL context (X11 + Wayland).
* Dear ImGui for the on-screen GUI (keyboard and gamepad navigable).
* A scene of entities (transform + mesh + material), drawn with a flat
  entity list — no scene graph.
* A fixed-timestep game loop (60 Hz simulation, interpolated rendering)
  with named actions.
* Toy physics: gravity, a ground plane and arena walls, with a jump
  (the proving game's player motion runs through it).
* Asset hot-reload: F5 re-reads the shader and sound files from disk;
  a broken edit keeps the running assets and reports why.
* The proving game: move the player cube, collect every golden square,
  press R to restart.
* Sound effects (WAV, via SDL3's built-in loader — no extra dependency):
  a pickup blip and a win arpeggio, with a GUI volume slider.
* Render a triangle, square or cube with per-vertex, solid, lit or
  textured shading, over a sky-gradient pass with mipmapped textures.
* Camera: first-person by default (F1 toggles the orbit view), with
  yaw/pitch/distance orbit, mouse-drag orbit, and wheel zoom.
* Frame limiting: vsync (default) or a software FPS cap.
* Fullscreen toggle (F11), close confirmation popup (ESC).

## Dependencies and build instructions
* Please see [build instructions](/docs/build_instructions.md).

## Supported Platforms
| Operating System | Architecture(s) | Status |
| -----------      | -----------     | ----------- |
| Linux (X11/Wayland) | x86_64       | Supported — built in CI across three Ubuntu releases; runtime self-tested on the author's hardware (Fedora 45 + Mesa, Debian 13 + NVIDIA) |
| Windows          | x86_64          | Supported — built in CI and runtime-tested on real hardware (Windows 11, Intel iGPU + NVIDIA dGPU hybrid); builds with the MSVC and Ninja generators, and picks the discrete GPU automatically on hybrid-graphics laptops |
| macOS            | arm64           | Compile-only — built in CI, not tested as a target |

Linux is the primary platform: that's where the demo is used and where the
self test is run (by the author, on real hardware). Windows is a full
target: it builds in CI and runs (with the self test and gameplay checked)
on the contributor's hardware. macOS is a compile guard — CI builds it but
never runs the demo, because the headless CI runners cannot provide the GL
context it requires.

## Controls
Every action binds on keyboard **and** gamepad; either device alone drives
the game, and both together simply combine.

| Action | Keyboard | Gamepad (Xbox layout) |
| ------------ | -------------------- | --------------------- |
| Move | WASD / arrows | Left stick (analog) / D-pad |
| Jump | Space | A |
| Restart | R | B |
| Toggle camera mode (first-person default) | F1 | Y |
| Show/hide GUI | F2 | X |
| Hot-reload assets | F5 | — |
| Quit menu (pauses the game) | ESC | Start |
| Fullscreen | F11 | — |

* **Mouse** – left-drag orbits the camera (orbit mode); mouse-look with
  pointer lock in first-person; the wheel zooms in both modes.
* **GUI gamepad navigation** – bring the GUI up (F2/X) and tab into a
  window; the stick then drives ImGui's navigation instead of the camera.

## Command line
* **`./build/demo --version`** (or `-v`) – print the version, build info, and the dependency versions it was compiled against.
* **`./build/demo --selftest`** – run the smoke test (engine, shaders, GL state) and exit; catches regressions CI cannot (the headless runners have no GL context).
* **`./build/demo --help`** (or `-h`) – print the usage text, including flag-processing order and exit codes.

On Windows use `build\Release\demo.exe` (MSVC generator) or
`build\demo.exe` (Ninja) in place of `./build/demo`.

# This software is free and open source!
* My free and open source projects can be found at
https://github.com/jamellysmelly, including
this one!