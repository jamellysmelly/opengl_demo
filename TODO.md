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
  - [x] **Slice 2 — lighting.** Landed in `1cc2df6`: vertex layout grew
    normals (pos+normal+colour, 36 B/vertex, attribute locations 0/1/2;
    unlit shaders ignore the normal attribute); `lit` shader (per-fragment
    Lambert, directional + ambient, uniforms per draw); `Camera::
    model_view()` exposes the matrix normals are transformed by (no scale
    in the model transform, so no inverse-transpose); GUI lighting
    controls in the Colour window + "Lit shader" button; selftest covers
    the lit path. Bonus fix: the old vertex tables had inconsistent
    winding (triangle clockwise = back-facing; cube "front" wound along
    -x) — invisible with culling off, fatal for lighting; tables
    regenerated with verified CCW winding + per-face normals.
  - [ ] **Slice 3 — textures + materials (procedural, no new deps).**
    Decision 2026-12-05: no image-file loading in this phase — no image
    library ships versioned releases (stb/lodepng have no tags), so the
    pinned-tarball policy cannot cover them; file loading is a later
    explicit decision (ROADMAP.md notes the deferral). Scope: UVs in the
    vertex data; `Material` (base colour + optional texture); textured
    shader; Renderer texture upload + caching; a procedurally generated
    sample texture (checkerboard) uploaded as a GL texture; GUI toggle
    texture on/off; selftest covers the textured path.

## Known limitations (accepted, recorded so nobody "fixes" them by accident)

- **Adaptive-vsync drivers re-issue `SetSwapInterval(1)` every frame.**
  When the driver reports swap interval -1 (adaptive) instead of failing
  the query, `Engine::apply_frame_limit()` cannot distinguish "query
  failed" from "adaptive" through SDL's API, so with vsync wanted it
  re-applies every frame. Harmless (the call succeeds, state converges);
  documented inline in `apply_frame_limit()`. Distinguishing the two is
  not possible without driver-specific extensions — accepted, not a bug.

## Roadmap-adjacent (tracked in ROADMAP.md, listed here for review context)

- **Image-file texture loading deferred out of Phase 2** (decision
  2026-12-05): Phase 2's texture slice is procedural only. No image
  library fits the pinned-tarball dependency policy (stb and lodepng
  ship neither tags nor releases); if real file loading is ever wanted,
  the candidates are stb pinned by commit SHA (update_deps.py would gain
  a "commit" kind) or a hand-rolled PNG loader — each a new explicit
  decision, not an oversight.

- **ImGuiHandler still reaches `Renderer`/`Platform` directly** (shader
  selection, swap-interval readout, GL version strings). Phase 1 kept the
  tools layer's dependencies narrow (`SceneView` + a `bool*`) instead of
  an `Engine&`; full decoupling of the tools layer is Phase 3 work per
  ROADMAP.md. Not a defect — the current shape is deliberate.