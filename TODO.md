# TODO — open follow-ups

Topics deliberately *not* done yet, with the reasoning. Anything here is a
candidate for a later change; nothing on this list is a known breakage.
Fixed findings live in `git log`, not here.

**Lifecycle:** a topic in focus gets *expanded* here (design notes,
sub-steps) while it is being worked; when it is finished it is *removed*
from this file (its history stays in `git log`). The file holds only what
is open — never a changelog.

## In focus

_(Nothing in progress — the list is empty by definition; if this section
ever holds more than one topic, one of them should be finished or
parked.)_

## Next up

- **Phase 2 — assets + lighting** (the next ROADMAP.md milestone; start
  here when picking the project back up). Scope per ROADMAP.md: texture
  loading (single-header loader, pinned via `cmake/deps.cmake` +
  `scripts/update_deps.py` like the other deps), materials, directional +
  ambient lighting, and shaders moving from C++ strings to files on disk
  with a clear error when missing (no hot-reload yet). Ground rules that
  carry over from Phase 1: readability first, zero-warning builds, rebuild
  + `--selftest` after every change, commit early and often. First step
  when starting: read ROADMAP.md's Phase 2 section, then pick the smallest
  slice (likely: the pinned texture-loader dependency + one textured mesh)
  and expand it into sub-steps here before writing code.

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