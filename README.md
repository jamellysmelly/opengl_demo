# A cross platform OpenGL demo.

## Description:
* Opens a window with an OpenGL rendering context, presents a small scene
  of 3D entities, and provides a GUI to manipulate the colours, camera,
  shaders and more.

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
* Render a triangle, square or cube with per-vertex, solid, lit or
  textured shading.
* Rotating camera with adjustable axis, angle and position.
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
* **ESC** – show the close confirmation popup.
* **F11** – toggle fullscreen.
* **Mouse / GUI** – everything else is driven from the ImGui windows.
* **Gamepad** – navigate the GUI (handled by ImGui's SDL3 backend).

## Command line:
* **`./build/demo --version`** (or `-v`) – print the version, build info, and the dependency versions it was compiled against.
* **`./build/demo --selftest`** – run the smoke test (engine, shaders, GL state) and exit; catches regressions CI cannot (the headless runners have no GL context).
* **`./build/demo --help`** (or `-h`) – print the usage text, including flag-processing order and exit codes.

## Screenshots
![image](https://github.com/jamellysmelly/opengl_demo/assets/112916146/e4746ba1-e552-4a47-a18f-39f5be4f8746)

# This software is free and open source!
* My free and open source projects can be found at
https://github.com/jamellysmelly, including
this one!
