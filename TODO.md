# TODO — open follow-ups

Topics deliberately *not* done yet, with the reasoning. Anything here is a
candidate for a later change; nothing on this list is a known breakage.
Fixed findings live in `git log`, not here.

**Lifecycle:** a topic in focus gets *expanded* here (design notes,
sub-steps) while it is being worked; when it is finished it is *removed*
from this file (its history stays in `git log`). The file holds only what
is open — never a changelog.

## In focus

- **Visual-bug fix: floor-aware camera clamp + back-face culling + far
  plane** (in flight 2026-12-06; owner directive from the 13:29 video:
  "get rid of these visual bugs — the user should not be able to see
  underneath the floor"). **Pickup point for the next session.** Design
  settled with the owner (options A+B+C discussed; owner picked all
  three; no code written yet). What the video shows and what the code
  confirms:
  1. **Under-floor camera** (~32 s mark): pitch can go to -89°, so at
     distance the eye sinks below the floor (y = -0.5) and the grid
     renders from below. Fix: floor-aware dynamic pitch clamp in
     `Camera::clamp_parameters()` — eye height is
     `target.y - sin(pitch)*distance`, so require
     `eye.y >= floor_y + margin` (margin ~0.1). Pure math, no GL/SDL
     knowledge. **Verified numerically**: the feasible-pitch set can be
     TWO disjoint intervals within ±89° for GUI-reachable parameters
     (e.g. target y = 0.4, z = 1.2, distance 1.5 → feasible spans
     [-89°, -73.7°] and [0°, 89°]) — the clamp must pick the
     horizon-adjacent interval (the one containing the current pitch if
     it's feasible, else the one nearest 0), not just asin() the ratio.
     A naive `asin((target.y - floor_y - margin)/distance)` is WRONG for
     those cases (it would lock the camera to looking straight up).
  2. **GUI write paths bypass the clamp**: the Camera window's pitch and
     target sliders write `scene.camera->pitch`/`->target` directly
     (imgui_handler.cc), and `clamp_parameters()` is never called after
     them — that is the path the owner used to dive under the floor.
     Every write path must land clamped: either clamp in the slider
     callbacks, or clamp once per frame in the Engine before
     update_matrix(). Decide when implementing; the Engine-side clamp is
     simpler and covers future write paths too.
  3. **Back-face culling** (option B): enable `GL_CULL_FACE` +
     `glCullFace(GL_BACK)` in `Renderer::init()`. **Verified safe**:
     cube winding is outward (all 12 triangles' normals face away from
     the mesh centre), plane normal is +Y (CCW from above → culling
     GL_BACK hides the floor seen from below), and the pinned ImGui
     OpenGL3 backend disables culling during its own render and restores
     the previous state (imgui_impl_opengl3.cpp SetupRenderState +
     RenderDrawData save/restore), so the GUI is unaffected. **The sky
     pass's full-screen triangle is wound CW** (clip-space
     (-1,-1),(3,-1),(-1,3) — clockwise seen from +Z) — with culling on
     it would be culled and the sky would vanish. Flip the winding in
     the sky_vertices table (renderer.cc init()) as part of this change,
     or the sky breaks the first frame after the change.
  4. **Far plane** (the "edges disappear when zooming out" artifact):
     the floor spans ±4 but the projection's far plane is 10
     (camera.cc update_matrix()). At max zoom-out (distance 9) the
     floor's corners sit ~13.6 units from the eye (verified) → far-plane
     clipping cuts them off. Raise the far plane to ~20 (near 0.1 →
     200:1 ratio, fine for a 24-bit depth buffer). Update the stale
     comment in update_matrix() ("anything beyond 10 is irrelevant")
     and the distance_max comment in camera.hh that references it.
  5. Verification: rebuild + `./build/demo --selftest` (owner runs it on
     real hardware), and per the AGENTS.md regression rule, dump the
     framebuffer with the probe (`/tmp/opencode/sky_dump.cc` pattern,
     still on this machine) for any camera/render change — a green
     selftest says nothing about rendered content. Also re-check the
     selftest's camera sweep (main.cc step 3: pitch ±0.3, target y = 0)
     still passes with the new clamp (it should: those parameters are
     far above the floor limit).
  After it lands: remove this entry (lifecycle rule), record the commit
  in AGENTS.md's history, and check whether the camera feature entry
  below still needs its "remaining work" note (this fix supersedes part
  of it).

- **Camera: click-drag orbit + FPS/third-person modes** (in focus
  2026-12-06; design decided with the owner, to be executed and removed
  as it lands — lifecycle rule). Camera is reshaped from
  axis+angle+translation to **yaw / pitch / distance** (`T · Rx(pitch) ·
  Ry(yaw)`), so orbit, auto-rotate, and mouse-look all speak one language;
  the GUI Camera window's axis buttons/angle slider become yaw/pitch/
  distance controls; the selftest's axis usage follows. Two view modes
  toggled in-game (key binding to pick — F1 or C, decide when implementing):
  - **Orbit (default):** mouse drag turns the view (yaw + pitch, clamped
    so it cannot flip over); mouse wheel zooms distance. Surface mouse
    motion/buttons/wheel in `Platform` (it owns the poll loop and F11);
    gate on `ImGui::GetIO().WantCaptureMouse` so a GUI drag does not also
    spin the camera; auto-rotate suppresses while dragging (and while the
    mode is FPS).
  - **FPS (first-person, on the player):** the camera rides the player
    cube's head looking along its yaw; mouse-look sets the view yaw/pitch
    (clamped); WASD already moves the player (physics layer — unchanged),
    so the collect-the-ring game becomes playable in first person. Mouse
    look needs **pointer lock** (`SDL_SetRelativeMouseMode`, owned by
    Platform) released whenever the GUI has focus (`WantCaptureMouse`), or
    ImGui becomes unclickable — the trickiest bit; build and test it first
    in this feature. Wheel still zooms (pulls the camera back behind the
    player = third-person view at larger distances; one distance parameter
    covers both — decide the exact blend rule when implementing).
  - Pure math stays pure: Camera keeps no SDL/GL knowledge; the Engine
    wires Platform's mouse state into it (same shape as Input).
  - **Reverses/absorbs:** the "Click-drag orbit camera" item below
    (superseded by this expanded entry — remove when done).

  **In-flight state (2026-12-06, slices 1–5 shipped — owner's
  interactive check + a visual-bug discussion remain):** decisions locked
  with the owner: **F1** toggles
  FPS, **left-drag** orbits, camera rides the player, slice-by-slice
  commits. Shipped: slice 1 camera reshape (`a9ea98f` — incl. the
  `Camera::Mode` enum, `clamp_parameters()`, pitch ±89°, distance 1.5..9,
  GUI yaw/pitch/distance/target sliders), slice 2 Platform mouse surface
  (`ea00a8a` — per-cycle `MouseState`: motion/wheel/left-button edges +
  `set_relative_mouse_mode()`), slice 3 orbit wiring (`29e845d` — drag +
  wheel, `WantCaptureMouse` gate, auto-rotate suppressed while dragging),
  the black-screen sign fix (`476a4d5` — see the regression note below),
  and slice 4 first-person (`615958e` — `InputAction::ToggleViewMode`
  (F1), `update_camera_first_person()` (camera rides the player's head,
  mouse-look, `rotation_y = -camera.yaw`), `toggle_view_mode()`,
  `apply_wheel_zoom()` shared by both modes, pointer-lock policy gated
  on `WantCaptureMouse`, `pointer_lock_held_`; plus `Input::pressed()` —
  the press-edge query discrete actions need, because `down()` stays true
  for the whole hold and a held F1/F5 would repeat every frame; F1 and F5
  now use it) and the eye-placement fix (`2f380ca` — the first draft put
  the eye *below the floor* staring at the player's back: the orbit
  expression places the eye at `R^-1*((0,0,distance) - target)`, so the
  fix solves for the target instead — `target = (0,0,distance) - R*eye`,
  eye at the head + lift, pulled back by `distance - distance_min`;
  distance_min = eye at the head, larger = chase view), slice 5 docs
   (`6af9453` — README controls, stale-comment fixes) and **camera-relative
   movement** (`5c4db3a` — owner request from the 12-04 video: WASD was
   scene-fixed; the Engine now passes `camera.yaw` into `Game::update()`
   and the Game rotates the input direction by `Ry(-yaw)` before the
   physics step — same convention as the facing sign; verified
   numerically, dot 1.0 at every yaw tested, opposite sign gives 0.17 —
   don't flip it back; Input and Camera stay pure). The owner ran the
   demo on GNOME successfully (the Xwayland-cookie fix, dotfiles
   `20d8287` — see AGENTS.md gotchas) and the 12-04 video shows orbit +
   FPS both working. The FPS mouse-look signs were flipped to standard
   non-inverted (2026-12-06, owner: "up seems down, left seems right" —
   the path had inherited the orbit's grab-world signs; orbit stays
   grab-the-world, FPS steers the camera, so the two modes deliberately
   use opposite signs; the owner confirmed the corrected look feels
   right, 2026-12-06). **Remaining:** the owner's *interactive*
   feel-check — F1 toggle, GUI clickability, WASD-now-camera-relative
   in both modes, wheel chase view (mouse-look feel: confirmed). The
   visual-bug discussion is
   settled and shipped (2026-12-06): the checkerboard is softened
   (`138caf3`), mipmaps + a linear min filter kill the grazing-angle
   aliasing (`caa50c4`), and a sky gradient pass grounds the scene
   (`e8c79a4`); all three verified with the framebuffer dump probe.
   Everything
   verifiable headlessly has been done (framebuffer probe: first-person +
   chase views render correctly, facing dot 1.0, toggle hand-off state
   correct; lock probe: SDL relative mode engages). **Verified
   convention (throwaway glm check, 2026-12-06):**
  the player must face `rotation_y = -camera.yaw` to match the view
  direction (dot 1.0; the opposite sign gives 0.36) — engine.cc carries
  the corrected sign; don't "simplify" it back. When the interactive
  check passes: remove this entry (feature done), update AGENTS.md.

- **REGRESSION NOTE (fixed `476a4d5`, kept here as a lesson):** the
  camera reshape committed a model-view sign error
  (`T(target)·T(0,0,+distance)·R` puts the scene at view-space z = +4.5,
  *behind* the -Z-looking camera → black screen). The selftest could not
  catch it (pixel check = viewport + clear colour only). **The
  framebuffer-dump probe is the tool for camera/render changes:**
  `/tmp/opencode/scene_dump.cc` (build: link the demo's .cc.o files
  except main.cc.o against `_deps/sdl3-build/libSDL3.a libglad.a
  libimgui.a` + the GLX/OpenGL .so's; include paths: src, glm-src,
  sdl3-src/include, imgui-src + imgui-src/backends, deps/glad/include).
  If /tmp was cleared, recreate it from the pattern in AGENTS.md's
  `a2bb60f` history entry.

- **Game features (decided 2026-12-06):** small game-feel additions on top
  of the proving game. Design decisions settled with the owner; executed and
  removed from this file as each lands (lifecycle rule).
  - ~~**Click-drag orbit camera**~~ — superseded by the camera entry above
    (merged into it 2026-12-06); removed when that lands.
  - **Full gamepad support + unified bindings** — every action (current and
    future) binds on keyboard *and* gamepad. Refactor `Input`'s binding
    table so each `InputAction` maps to a list of bindings (scancode *or*
    gamepad button); `update()` samples both devices and ORs into action
    state. Add `SDL_INIT_GAMECONTROLLER` (update the now-stale platform.cc
    comment), open the first gamepad, handle connect/disconnect. Add an
    analog move axis (left stick, deadzoned) feeding `move_direction()`;
    right stick → camera orbit. Same ImGui `WantCaptureGame` gate. Reverses
    the "gamepad deferred" decision below (removed when this lands). Note:
    the camera reshape above changes what "right stick → camera orbit"
    targets (yaw/pitch, not axis+angle).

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