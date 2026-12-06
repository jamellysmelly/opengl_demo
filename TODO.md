# TODO — open follow-ups

Topics deliberately *not* done yet, with the reasoning. Anything here is a
candidate for a later change; nothing on this list is a known breakage.
Fixed findings live in `git log`, not here.

**Lifecycle:** a topic in focus gets *expanded* here (design notes,
sub-steps) while it is being worked; when it is finished it is *removed*
from this file (its history stays in `git log`). The file holds only what
is open — never a changelog.

## In focus

- **Phase 2 — assets + lighting** (the ROADMAP.md milestone; scope below).
  Decided 2026-12-05: slice order **shaders → lighting → textures +
  materials**; asset resolution **exe-dir first, build-time source-tree
  fallback**; texture loader **stb_image** (nothings/stb), pinned like the
  other deps. Ground rules: readability first, zero-warning builds,
  rebuild + `--selftest` after every change, commit early and often.

  - [x] **Slice 1 — shaders to disk.** Landed in `2d6f7dc`: `shaders/`
    directory with the two existing programs as `.vert`/`.frag` files;
    `#version 430 core` inside each file; `src/shaders.{hh,cc}` resolves
    `<exe-dir>/shaders/` first, then `DEMO_SHADERS_DIR` (baked by CMake);
    missing file throws naming every path tried; CMake copies `shaders/`
    next to the binary (POST_BUILD). Verified: zero warnings, selftest
    PASSED, missing-file path exits 1. Gotcha found: SDL3's
    `SDL_GetBasePath()` returns SDL's internal cache — never `SDL_free()`
    it (verified against SDL_filesystem.c in the pinned 3.4.22 source).
  - [ ] **Slice 2 — lighting.** Vertex layout grows normals (decide:
    extend to pos+normal+colour, or per-shader layouts); new lit shader
    (directional + ambient, uniform light direction/colour) as files from
    slice 1; GUI toggles lighting on/off. Mesh tables gain normals.
  - [ ] **Slice 3 — textures + materials.** Pin stb_image in
    `cmake/deps.cmake` + `scripts/update_deps.py`; UVs in the vertex
    data; `Material` (base colour, optional texture); textured shader +
    texture upload/caching in Renderer; one sample texture shipped in
    `assets/textures/` (copied next to the binary by CMake); selftest
    covers texture load failure path.

## Known limitations (accepted, recorded so nobody "fixes" them by accident)

- **Adaptive-vsync drivers re-issue `SetSwapInterval(1)` every frame.**
  When the driver reports swap interval -1 (adaptive) instead of failing
  the query, `Engine::apply_frame_limit()` cannot distinguish "query
  failed" from "adaptive" through SDL's API, so with vsync wanted it
  re-applies every frame. Harmless (the call succeeds, state converges);
  documented inline in `apply_frame_limit()`. Distinguishing the two is
  not possible without driver-specific extensions — accepted, not a bug.

## Roadmap-adjacent (tracked in ROADMAP.md, listed here for review context)

- **ImGuiHandler still reaches `Renderer`/`Platform` directly** (shader
  selection, swap-interval readout, GL version strings). Phase 1 kept the
  tools layer's dependencies narrow (`SceneView` + a `bool*`) instead of
  an `Engine&`; full decoupling of the tools layer is Phase 3 work per
  ROADMAP.md. Not a defect — the current shape is deliberate.