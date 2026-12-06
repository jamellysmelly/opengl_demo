# Roadmap — from demo to toy game engine

This project is a cross-platform OpenGL demo/template whose product is
**readability**: a new person should be able to read the whole source top to
bottom. The engine effort below inherits that as a hard constraint — every
feature must stay explainable by one reader. That rules out ECS frameworks,
job systems, reflection-based editors, and other real-engine machinery; a
*toy* engine is the intended altitude.

The work proceeds as a **strangler refactor**: each phase keeps the demo
running, `./build/demo --selftest` passing, and zero compiler warnings. No
phase breaks the repo. Each phase boundary bumps a milestone version and
records what changed.

## Decisions made (2026-12-05)

- **Ambition ceiling:** graphics + game framework (renderer, assets, scene,
  game loop, audio), proven by one tiny game. No scripting/physics unless a
  later phase explicitly opts in.
- **Strategy:** refactor first (Phase 1), then grow features. Features are
  not added on top of the current `Engine*` coupling.
- **First milestone:** Phase 1 (layer split, no behaviour change).

## Phases

### Phase 1 — Layer split (no new features)  ✓ done (`72249f4`, v0.2.0)

Split the monolithic `Engine` into layers, changing no observable behaviour:

- `Platform` — SDL init/quit, window, GL context, GLAD loading, GL version
  query, event polling, swap-interval primitives, fullscreen, window size.
- `Renderer` — GL resources (VAO/VBO, the two shader programs), mesh upload
  cache, draw calls, buffer clears.
- `Engine` — stays as the thin orchestrator (owns Platform, Renderer, Camera,
  Polygon, ImGuiHandler; runs the frame loop). Renaming it is deferred to a
  later phase so Phase 1 stays a pure structural change.
- `Camera` / `Polygon` — stop taking `Engine*`; receive the narrow inputs
  they actually need (viewport size, shader id, mesh data).
- `ImGuiHandler` (tools layer) — keeps an `Engine&` for now; decoupling it is
  Phase 3 work.

Acceptance: identical CLI + selftest behaviour, zero warnings, no `Engine*`
passed to Camera/Polygon. Milestone version **v0.2.0**.

Result (2026-12-05, `72249f4`): all criteria met. One deviation from the
plan above: ImGuiHandler does *not* keep an `Engine&` — it takes
`Platform*`/`Renderer*` at init, a `SceneView{polygon, camera}` per frame,
and `should_run` as an out-pointer, so the tools layer has no dependency on
the orchestrator at all (the Phase 3 decoupling work is already subsumed).

### Phase 2 — Assets + lighting  ✓ done (`3d482eb`)

Directional + ambient lighting, materials, and a texture pipeline in the
renderer. Shaders moved from C++ strings to files on disk with a clear
error when missing (done, no hot-reload yet). The jump from "coloured
triangles" to "lit scene" is what starts to *feel* like an engine.

**Image-file loading deferred (2026-12-05):** the original plan pinned a
single-header texture loader (stb_image), but no image library in this
space ships versioned releases (stb and lodepng have neither tags nor
releases), which does not fit the pinned-tarball dependency policy.
Decision: the texture pipeline ships with a **procedurally generated**
sample texture (no new dependency); loading real image files (stb
SHA-pinned, or a hand-rolled PNG loader) is a later explicit decision —
tracked in TODO.md.

Result (2026-12-05/06): all criteria met, in three slices — shaders to
disk (`2d6f7dc`), lighting + normals (`1cc2df6`, which also fixed
inconsistent winding in the old vertex tables), procedural textures +
materials (`3d482eb`). Selftest covers every polygon/shader/axis
combination; zero warnings throughout.

### Phase 3 — Scene + entities  ✓ done (`939cbe0`)

Flat entity list (transform + mesh + material); no scene graph initially
(parent-transform math is the top readability killer in toy engines). A
hardcoded level first, then optionally a tiny data file. Decouple the tools
layer (ImGui) from the game/scene state.

Result (2026-12-06, `939cbe0`): all criteria met. The Scene is a flat
`std::vector<Entity>` (one entity per polygon type in the hardcoded level);
`Renderer::draw_scene()` composes each entity's MVP from the camera and the
entity transform, and the lit shader moved to an explicit normal matrix
(inverse-transpose) so per-entity scale stays correct. The Polygon class is
gone — polygon.hh is the mesh table only, and Material/selection live with
the entities. The tools layer's SceneView carries the Scene (the GUI's
Scene window selects an entity and edits its transform); the decoupling
Phase 1 deferred is subsumed. Camera keeps its rotation (the demo's
rotating-camera behaviour), re-framed for the wider level. Deferred on
purpose (recorded in TODO.md): per-entity shaders, data-file levels,
dynamic entities, scene graph. Selftest gained a scene check; zero warnings
throughout; `--selftest` PASSED on the owner's hardware.

### Phase 4 — Game loop + input + the proving game  ✓ done

Fixed/variable timestep, named keyboard actions, and the proving game —
the smallest package that exercises input, update, scene mutation and
rendering together. (Audio moved entirely to Phase 5; the game is silent
for now — one SDL3 beep is the planned Phase 5 proof.)

Result (2026-12-06): all criteria met, in five slices — the input layer
(`c2b59d9`, named actions from polled SDL3 keyboard state; gamepad
deliberately deferred, recorded in TODO.md), the fixed timestep
(`e7b5e36`, 1/60 s accumulator with a 5-step catch-up cap), the game
(`e18786b`: `Game` + `build_game_level()` — player cube driven by the
input actions, a ring of six collectibles, XZ-distance pickup, win
state, R restarts; the game level is the default scene and the demo
level stays the selftest's render fixture), the GUI's Game debug window
(`c39a215`, auto-rotate defaults off), and the selftest + docs. Render
interpolation blends entity translations between fixed steps (Scene
carries the previous/current pair; the blend is draw-time only).
Selftest drives the simulation directly (scripted movement, pickup,
win) with no input or GL dependency. Zero warnings throughout.

### Phase 5 — Audio  ✓ done (PoC)

SDL3 audio (already a pinned dependency): WAV loading, simple sfx.

Result (2026-12-06, `7a4e541`): the PoC shipped as planned — two
generated WAVs (`assets/sounds/`, mono 16-bit, loaded with SDL3's
built-in `SDL_LoadWAV()`, so **no new dependency**), played through one
`SDL_AudioStream` on the default playback device
(`SDL_OpenAudioDeviceStream`). `src/audio.{hh,cc}` follows the Input/Game
layering (no GL/Engine knowledge); `init()` degrades gracefully (no
device → warning + silent `play()`, so the demo and selftest run
everywhere). The Game plays a pickup blip per collectible and a win
arpeggio on the win transition; the GUI's Game window carries the audio
status, a test button per sound, and a master volume slider (PCM scaled
at playback time). Sound files resolve next to the executable first, then
the CMake-baked source dir — the shaders.cc pattern. Selftest passes the
real Audio through its scripted-sim check (no-op on silent machines).
Deferred: music/looping channels, per-sound volume, hot-reload.

### Phase 6 — Optional ceiling raisers (each its own decision)

Toy physics (AABB + gravity), asset hot-reload, a Lua scripting layer, or
splitting into an `engine` lib + `game` executable to make the seam explicit.

## Governance

- Every phase boundary: bump the milestone version (tag + GitHub release)
  and note the phase here. v0.2.0 is tagged and released (2026-12-06).
- Dependency policy unchanged: pinned tarballs + `scripts/update_deps.py` +
  `check-deps` CI. New deps (e.g. a texture loader) follow the same rule.
- Comment style and the "stale comments are bugs" rule apply to all new code.