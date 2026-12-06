# A cross platform OpenGL demo.

## Description:
* Opens a window with an OpenGL rendering context and runs a tiny
  collection game — drive a cube with the keyboard, collect the golden
  squares — rendered as a scene of 3D entities, with a GUI for colours,
  camera, shaders and debugging.

## Goals:
* A proof of concept of an OpenGL program using modern tools/features.
* A template for future projects and educational use.
* As easy as possible to read and modify.
* Limited benchmarking capabilities.

## Features:
* Core profile OpenGL 4.3+ (4.6 requested) via a modern GLAD loader.
* SDL3 for windowing, input and the OpenGL context (X11 + Wayland).
* Dear ImGui for the on-screen GUI (keyboard navigable; gamepad navigation
  is provided by ImGui's SDL3 backend).
* A scene of entities (transform + mesh + material), drawn with a flat
  entity list — no scene graph.
* A fixed-timestep game loop (60 Hz simulation, interpolated rendering)
  with named keyboard actions.
* Toy physics: gravity, a ground plane and arena walls, with a jump
  (the proving game's player motion runs through it).
* Asset hot-reload: F5 re-reads the shader and sound files from disk;
  a broken edit keeps the running assets and reports why.
* The proving game: move the player cube, collect every golden square,
  press R to restart.
* Sound effects (WAV, via SDL3's built-in loader — no extra dependency):
  a pickup blip and a win arpeggio, with a GUI volume slider.
* Render a triangle, square or cube with per-vertex, solid, lit or
  textured shading.
* Rotating camera with yaw/pitch/distance parameters, mouse-drag orbit,
  and a first-person mode (F1) that rides the player.
* Frame limiting: vsync (default) or a software FPS cap.
* Fullscreen toggle (F11), close confirmation popup (ESC).

## Dependencies and build instructions:
* Please see [build instructions](/docs/build_instructions.md).

## Supported Platforms:
| Operating System | Architecture(s) | Status |
| -----------      | -----------     | ----------- |
| Linux (X11/Wayland) | x86_64       | Supported — built in CI across three Ubuntu releases; runtime self-tested on the author's hardware (Fedora 45 + Mesa, Debian 13 + NVIDIA) |
| Windows          | x86_64          | Compile-only — built in CI, not tested as a target |
| macOS            | arm64           | Compile-only — built in CI, not tested as a target |

Linux is the primary platform: that's where the demo is used and where the
self test is run (by the author, on real hardware). CI builds on all three
operating systems but never runs the demo, because the headless CI runners
cannot provide the GL context it requires. The Windows and macOS jobs are
compile guards, not tested targets.

## Controls:
* **WASD / arrows** – move the player cube (the game).
* **Space** – jump (the game).
* **R** – restart the game.
* **F1** – toggle the camera between orbit and first person (mouse-look
  with pointer lock; the wheel zooms in both modes).
* **F2** – show/hide the ImGui GUI (it starts hidden so you see the game
  first; ESC still works to quit while it is hidden).
* **F5** – hot-reload the shaders and sounds from disk.
* **ESC** – show the close confirmation popup.
* **F11** – toggle fullscreen.
* **Mouse / GUI** – everything else is driven from the ImGui windows
  (left-drag orbits the camera in orbit mode).
* **Gamepad** – full support: the left stick walks (analog, deadzoned),
  the right stick looks (analog, deadzoned), A jumps, B restarts, X toggles
  the GUI, Y toggles the view mode, Start reloads assets, and the D-pad
  walks. Every action the keyboard has, the pad has too; either device alone
  drives the game, and both together simply OR. The GUI's gamepad navigation
  (ImGui's SDL3 backend) also works: bring the GUI up, tab into a window, and
  the stick hands over to ImGui's navigation.

## Command line:
* **`./build/demo --version`** (or `-v`) – print the version, build info, and the dependency versions it was compiled against.
* **`./build/demo --selftest`** – run the smoke test (engine, shaders, GL state) and exit; catches regressions CI cannot (the headless runners have no GL context).
* **`./build/demo --help`** (or `-h`) – print the usage text, including flag-processing order and exit codes.

# This software is free and open source!
* My free and open source projects can be found at
https://github.com/jamellysmelly, including
this one!
