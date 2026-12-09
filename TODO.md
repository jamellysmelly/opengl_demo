# TODO — everything open

Open work only: what is in flight, what is planned next, and what is
deliberately not done. Fixed findings live in `git log`; a topic leaves
this file when it lands. (Reset 2026-12-06 after the gamepad milestone;
re-populated 2026-12-06 from the quick code review — findings 1-8
below are its open items.)

## Project direction (standing decisions)

- **Ambition ceiling:** graphics + game framework (renderer, assets,
  scene, game loop, audio), proven by one tiny game. No ECS, no
  scripting unless a later phase explicitly opts in.
- **Readability is the product:** every feature must stay explainable by
  one reader, top to bottom. A *toy* engine is the intended altitude.
- **Dependency policy:** pinned, sha256-verified tarballs
  (`cmake/deps.cmake` + `scripts/update_deps.py` + the `check-deps` CI
  job). New deps follow the same rule.
- **Versioning:** bump the milestone version (tag + release) at each
  phase boundary. v0.5.2 is the current tag (the Windows runtime-support
  milestone on top of the v0.5.1 gamepad + input-fix milestone).
- **Regression rule:** any camera/render change is verified with a
  throwaway framebuffer-dump probe (link the demo's .cc.o files except
  main.cc.o against the built SDL3/glad/imgui libs; pattern in the
  `a2bb60f` history entry) — a green selftest says nothing about
  rendered content.

## In focus

- **Code-review findings (2026-12-06, quick pass).** Verified against
  the tree at `dbcfafd`; each is its own small commit.

  1. **`Scene::interpolate()` is a no-op** (`entity.cc`): the blend is
     written to `translation` and then restored *before* the renderer
     reads it (`engine.cc` order: interpolate → draw_scene), so the
     render always draws the exact simulated position and
     `previous_translation` is never observed. At 144 Hz render vs 60 Hz
     sim that is visible judder. Fix: split the pass — blend before the
     draw, restore after it (or pass the blend into the draw and leave
     `translation` untouched). Wrong since `4abb5e6`.
  2. **Held keys auto-repeat through the event path** (`platform.cc`):
     Escape and F11 act on every `SDL_EVENT_KEY_DOWN`, including OS
     auto-repeat (`event.key.repeat` is never read anywhere). Holding
     Escape strobes the quit menu; holding F11 thrashes fullscreen.
     Fix: gate both on `!event.key.repeat` — the same pressed()-not-
     down() discipline `e0929c6` applied to the pad's Start.
  3. **Held Restart rebuilds the level every fixed step** (`game.cc`):
     `down(Restart)` → `start()` → full `build_game_level()` 60×/s while
     held, pinning the player at spawn. Use `pressed()` like every
     other discrete action.
  4. **The pad-gate comment overclaims** (`input.hh` header): it says
     the Engine gates the game's pad use on `io.NavActive`, but only
     the right-stick look is gated — with the GUI focused, the D-pad
     walks the player *and* navigates the GUI at once. Either gate the
     button actions on NavActive too, or correct the comment to describe
     what is actually gated.
  5. **`Body::dynamic` is write-only** (`entity.hh`/`game.cc`): set on
     the player, documented as "only the moving ones ... get stepped",
     but `physics_step()` never reads it. Delete the field or make the
     step honour it.
  6. **Hardcoded vertex stride** (`renderer.cc`): `vertex_count * 44`
     next to `11 * sizeof(float)` strides — one named constant
     (`vertex_stride_bytes`) so a layout change cannot desync them.
  7. **`advance_simulation()`'s `last` is a function-local static**
     (`engine.cc`): hidden state that survives across Engine
     instances. Harmless with one Engine per process; make it a member.
  8. **Misc nits**: TODO's own "Three parts" list has four items (fixed
     in this edit); Escape+Start in the same frame double-toggles the
     popup to net zero (make the Engine's `||` an `else if`); holding A
     auto-bunny-hops (document or edge-gate); the single-slot mesh
     upload cache ping-pongs on alternating mesh types (fine for the
     current levels — note it if the scene ever grows).

- **MSVC warning C4996 for `sscanf`** (`platform.cc`'s GL-version parse):
  MSVC marks the `sscanf` family deprecated. `glGetIntegerv(GL_MAJOR_VERSION
  / GL_MINOR_VERSION)` reads the version without the string parse at all —
  the portable fix (found during the Windows runtime testing, PR #1).

- **Visual-bug fix: floor-aware camera clamp + back-face culling + far
  plane.** Design settled, no code written. Four parts:
  1. **Floor-aware pitch clamp** in `Camera::clamp_parameters()`: keep
     the eye (`target.y - sin(pitch)*distance`) at least ~0.1 above the
     floor. Gotcha (verified numerically): the feasible-pitch set can be
     TWO disjoint intervals — pick the horizon-adjacent one (containing
     the current pitch if feasible, else nearest 0). A naive asin() is
     wrong for those cases.
  2. **Clamp every write path**: the Camera window's sliders write
     pitch/target directly and never clamp. Simplest: clamp once per
     frame in the Engine before update_matrix().
  3. **Back-face culling** (`GL_CULL_FACE` + `GL_BACK` in
     `Renderer::init()`): cube winding is outward and the plane is CCW
     from above, and ImGui's backend saves/restores culling state — but
     the **sky's full-screen triangle is wound CW** and would be culled;
     flip its winding in the sky_vertices table as part of this change.
  4. **Far plane 10 → ~20** (floor corners sit ~13.6 from the eye at max
     zoom-out). Update the stale comments in camera.cc update_matrix()
     and camera.hh distance_max.
  Verify: selftest + framebuffer probe on real hardware.

## Planned next

- **Engine/library split** (the next structural phase): split `demo`
  into an `engine` static library (Platform, Renderer, shaders/textures,
  Scene/Entity, Physics, Camera, Input, Audio, ImGuiHandler) plus a
  `game` executable (main.cc, Engine orchestration, the proving game).
  No behaviour change: same CLI, same selftest, same build/ layout.
  Open points to settle in flight: binary name (keep `demo` or rename
  `game`), where the Engine orchestrator lives (probably with the
  executable), and moving the DEMO_* defines + POST_BUILD asset copies
  to the target that owns the assets.
  **Acceptance:** two targets build warning-free, `--selftest` passes
  unchanged, no game-specific type leaks into the library.

- **Later candidates** (each its own decision): a minimal Lua
  scripting layer — biggest scope; must stay explainable top-to-bottom
  or it does not belong.

## Known limitations (accepted — do not "fix" by accident)

- **Adaptive-vsync drivers re-issue `SetSwapInterval(1)` every frame**
  (the driver reports -1 for both "query failed" and "adaptive"; SDL
  cannot distinguish them). Harmless; documented inline in
  `Engine::apply_frame_limit()`.

## Deliberately not done (decisions recorded so they are not re-litigated)

- **Audio scope:** PoC only — two sfx, one stream, master volume. No
  music/looping channels, no per-sound volume. `Audio` is the seam if
  ever wanted.
- **Image-file texture loading:** procedural textures only. No image
  library fits the pinned-tarball policy (stb/lodepng ship no tagged
  releases); candidates if ever wanted: stb pinned by commit SHA, or a
  hand-rolled PNG loader — each a new explicit decision.
- **ImGuiHandler reaches `Renderer`/`Platform` directly** (shader
  selection, driver readouts). Deliberate: those have no other source;
  everything else goes through `SceneView`.