# TODO — open follow-ups

Topics deliberately *not* done yet, with the reasoning. Anything here is a
candidate for a later change; nothing on this list is a known breakage.
Fixed findings live in `git log`, not here.

**Lifecycle:** a topic in focus gets *expanded* here (design notes,
sub-steps) while it is being worked; when it is finished it is *removed*
from this file (its history stays in `git log`). The file holds only what
is open — never a changelog.

## In focus

**Phase 3 — Scene + entities** (ROADMAP). Flat entity list (transform +
mesh + material), no scene graph; hardcoded level first; decouple the
tools layer from the scene. Slices, each a build + selftest + commit:

1. Entity + Scene layer (`src/entity.hh/.cc`): `Entity {transform, mesh
   pointer, material}`; `Scene {vector, add, build hardcoded level}`.
   Pure data, no GL — like Polygon today. The mesh table lookup moves
   out of Polygon.
2. Renderer draws a Scene: `renderer.draw_scene(scene, camera_matrix,
   camera_model_view, lighting)` computes each entity's MVP = camera
   projection * model-view * entity.transform and draws it. The camera
   keeps its rotation/translation (the demo's headline "rotating camera"
   behaviour is preserved — entities compose on top of it). The lit shader
   gets an explicit normal matrix (inverse-transpose of the model-view
   3x3) so per-entity scale stays correct. The light stays eye-space as
   today.
3. Engine + GUI follow the Scene (SceneView carries the Scene; the
   Polygon window becomes a scene window showing the entities; the solid
   colour and material base colour move onto the selected entity).
4. Selftest: entity-count check + full level render; docs + ROADMAP
   result.

Deferred on purpose (recorded so they are not "re-forgotten"): per-entity
shaders (current_shader stays a global render setting), data-file levels,
dynamic entities, scene graph.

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