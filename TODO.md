# TODO — open follow-ups

Topics surfaced by code review that are deliberately *not* fixed yet, with
the reasoning. Anything here is a candidate for a later change; nothing on
this list is a known breakage. Fixed findings live in `git log`, not here.

## Test hardening

- **Selftest is blind to pixel-level regressions.** `--selftest` verifies
  construction, GL state, and swap-interval behaviour, but never checks
  what actually landed in the framebuffer. The `glViewport` call dropped
  by the Phase 1 split (`6a7dad6` restored it) was exactly this class of
  bug and would have passed CI and the selftest alike. A `glReadPixels`
  sanity check — e.g. after `begin_frame()`, the corner pixel should equal
  the clear colour, and the framebuffer should match the drawable size —
  would close the gap. Deferred: it is a new feature, and Phase 1 had to
  stay a pure structural change (ROADMAP.md).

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