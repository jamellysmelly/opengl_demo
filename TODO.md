# TODO — open follow-ups

Topics deliberately *not* done yet, with the reasoning. Anything here is a
candidate for a later change; nothing on this list is a known breakage.
Fixed findings live in `git log`, not here.

**Lifecycle:** a topic in focus gets *expanded* here (design notes,
sub-steps) while it is being worked; when it is finished it is *removed*
from this file (its history stays in `git log`). The file holds only what
is open — never a changelog.

## In focus

- **Game features (decided 2026-12-06, four commits, in this order):**
  small game-feel additions on top of the proving game. Design decisions
  settled with the owner; to be executed and removed from this file as each
  lands (lifecycle rule).
  - **Rotating collectibles** — the collectibles spin about Y so they read
    from every angle (today they are flat `mesh_data_square` quads that go
    edge-on at 90°). Pure logic in `Game::update()` (advance `rotation_y`),
    matching how the player moves; no interpolation (60 Hz spin is smooth,
    and rotation is deliberately not interpolated — see entity.hh). Open
    sub-decision: keep flat squares (they edge-on) or switch collectibles to
    cubes (read from every angle; cube mesh already exists) — owner leans
    cubes.
  - **Textured grid floor** — a large quad at y≈0 so the player is not
    floating in space. A new `Plane` mesh in polygon.hh's table + a
    procedural grid texture in texture.hh (a variation on the checkerboard
    generator), added as a normal scene entity drawn with the existing
    textured shader (zero renderer changes). Visual only; the physics ground
    plane stays a `PhysicsWorld` constant. Decide whether it also goes in
    `build_demo_level()` or the game level only.
  - **Click-drag orbit camera** — mouse drag turns the view (orbit, not
    FPS). Surface mouse motion/buttons in `Platform` (it owns the poll loop
    and F11); drive the camera's yaw (existing `current_rotate_angle`) plus
    a new pitch axis. Gate on `ImGui::GetIO().WantCaptureMouse` so a GUI
    drag does not also spin the camera; auto-rotate suppresses while
    dragging.
  - **Full gamepad support + unified bindings** — every action (current and
    future) binds on keyboard *and* gamepad. Refactor `Input`'s binding
    table so each `InputAction` maps to a list of bindings (scancode *or*
    gamepad button); `update()` samples both devices and ORs into action
    state. Add `SDL_INIT_GAMECONTROLLER` (update the now-stale platform.cc
    comment), open the first gamepad, handle connect/disconnect. Add an
    analog move axis (left stick, deadzoned) feeding `move_direction()`;
    right stick → camera orbit. Same ImGui `WantCaptureGame` gate. Reverses
    the "gamepad deferred" decision below (removed when this lands).

- **Phase 6: engine/library split** (decision 2026-12-06, plan in
  ROADMAP.md): split `demo` into an `engine` library + `game` executable so
  the layer seams become build-enforced. This is the next focused item: the
  other two candidates off the Phase 6 menu (toy physics `d5b8391`, asset
  hot-reload `b7c148c`) shipped first, on the owner's pick. Open design
  points, to be settled while the work is in flight:
  - Binary name: keep the executable as `demo` (selftest/docs unchanged) or
    rename to `game` (clearer, but touches README/build docs/CI).
  - Where the Engine orchestrator lives: it is engine-shaped (owns every
    layer) but constructs the game; probably stays with the executable,
    with the library exposing the layers it composes.
  - Define/asset plumbing (DEMO_VERSION_STRING, DEMO_SHADERS_DIR,
    DEMO_SOUNDS_DIR, POST_BUILD copies) moves to the target that owns the
    assets — check both targets still find shaders/sounds.
  - Physics (`src/physics.{hh,cc}`) and `Body` (entity.hh) are pure logic
    with no GL/SDL — they belong in the library with no reshaping.

## Known limitations (accepted, recorded so nobody "fixes" them by accident)

- **Adaptive-vsync drivers re-issue `SetSwapInterval(1)` every frame.**
  When the driver reports swap interval -1 (adaptive) instead of failing
  the query, `Engine::apply_frame_limit()` cannot distinguish "query
  failed" from "adaptive" through SDL's API, so with vsync wanted it
  re-applies every frame. Harmless (the call succeeds, state converges);
  documented inline in `apply_frame_limit()`. Distinguishing the two is
  not possible without driver-specific extensions — accepted, not a bug.

## Roadmap-adjacent (tracked in ROADMAP.md, listed here for review context)

- **Audio PoC scope (decision 2026-12-06):** Phase 5 shipped as a PoC —
  two sfx, one stream, master volume. Deliberately *not* here: music or
  looping channels (the stream API supports them; the toy engine does not
  need them yet), and per-sound volume. Audio hot-reload landed 2026-12-06
  (`Audio::reload_sounds()`, F5). If any of the others is ever wanted,
  `Audio` is the seam — nothing else changes shape.

- **Gamepad input deferred out of Phase 4** (decision 2026-12-06): the
  input layer is keyboard-only (named actions from polled SDL3 keyboard
  state). Not a dependency issue — SDL3 gamepad support is already in the
  pinned SDL — purely scope: the proving game does not need it, and the
  round-1 review deleted a half-built gamepad path once already. If it is
  ever wanted, it extends `Input` with a gamepad-button binding table;
  nothing else changes. **Being reversed 2026-12-06:** full gamepad support
  is now in focus (see above); this entry is removed when that lands.

- **Image-file texture loading deferred out of Phase 2** (decision
  2026-12-05): Phase 2's texture slice is procedural only. No image
  library fits the pinned-tarball dependency policy (stb and lodepng
  ship neither tags nor releases); if real file loading is ever wanted,
  the candidates are stb pinned by commit SHA (update_deps.py would gain
  a "commit" kind) or a hand-rolled PNG loader — each a new explicit
  decision, not an oversight.

- **ImGuiHandler still reaches `Renderer`/`Platform` directly** (shader
  selection, swap-interval readout, GL version strings). Phase 3 kept the
  tools layer's dependencies narrow (`SceneView` + a `bool*`) instead of
  an `Engine&`, and the scene side is fully decoupled (the GUI edits the
  Scene through the view); the remaining Renderer/Platform touches are
  deliberate (the shader-selection buttons and the driver readouts have no
  other source). Not a defect — the current shape is deliberate.