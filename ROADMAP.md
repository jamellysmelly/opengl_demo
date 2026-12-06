# Roadmap — toy game engine, forward

This project is a cross-platform OpenGL demo/template whose product is
**readability**: a new person should be able to read the whole source top to
bottom. The engine effort below inherits that as a hard constraint — every
feature must stay explainable by one reader. That rules out ECS frameworks,
job systems, reflection-based editors, and other real-engine machinery; a
*toy* engine is the intended altitude.

## Decisions made (2026-12-05, still in force)

- **Ambition ceiling:** graphics + game framework (renderer, assets, scene,
  game loop, audio), proven by one tiny game. No scripting/physics unless a
  later phase explicitly opts in.
- **Strategy:** the strangler refactor (Phases 1–3) is complete; features
  grow on top of the layer seams it created, not on top of the old coupling.

## Completed phases

Phases 1–5 (layer split, assets + lighting, scene + entities, game loop +
input + the proving game, audio PoC) shipped 2026-12-05/06 as v0.2.0–v0.5.0.
Results, rationale, and per-phase detail live in `git log` and
`TODO.md` — this file is the plan going forward, not a changelog.

## Phase 6 — engine/library split ← current (decided 2026-12-06)

Split the single `demo` executable into an `engine` static library plus a
`game` executable: the platform/renderer/scene/camera/input/audio/ImGui
layers move into the library, the main loop and the proving game become a
thin executable on top.

**Why this first.** Every earlier phase kept the demo running throughout,
so the seams were *designed* but never *proven*: today nothing stops a new
line of game code from reaching into Renderer internals, because there is no
build boundary. The split is the smallest change that makes the layering
enforceable — the compiler becomes the referee, and every later feature has
a clean place to land. It also matches the project's goal of being a
template: `engine` is the reusable half.

**Shape (proposal, to be refined when the work starts):**

- `lib/engine.a` (or `ENGINE` target): Platform, Renderer, ShaderProgram,
  shaders/texture loading, Scene/Entity, Camera, Input, Audio, ImGuiHandler.
- `game` executable: `main.cc`, Engine orchestration, the proving game —
  the "one tiny game" the ceiling names.
- No behaviour change: same CLI, same selftest, same binary layout under
  `build/` (the selftest stays runnable as `./build/demo --selftest`, or
  the target is renamed deliberately — a decision for the work, not here).
- Watch-outs already visible from the current code: the Engine↔ImGuiHandler
  wiring (SceneView, `should_run`) is the natural library boundary; the
  `DEMO_VERSION_STRING`/shaders-dir/sounds-dir defines and the POST_BUILD
  asset copies move to whichever target owns the assets.

**Acceptance:** two targets build with zero warnings, `--selftest` passes
unchanged on real hardware, and no game-specific type (Game, the proving
game's constants) leaks into the library target.

### Later Phase 6 candidates (each its own decision)

Kept from the original menu; the split is promoted to the focused item
above, the rest stay candidates:

- ~~Toy physics (AABB + gravity)~~ — done 2026-12-06 (`src/physics.{hh,cc}`:
  gravity, ground, walls, jump; the proving game's player motion runs
  through it).
- ~~Asset hot-reload (shaders and sounds re-read on a keypress)~~ — done
  2026-12-06 (F5; `Renderer::reload_shaders()` + `Audio::reload_sounds()`,
  both failure-tolerant).
- A minimal Lua scripting layer — biggest scope; must stay explainable
  top-to-bottom or it does not belong in this project.

## Governance

- Every phase boundary: bump the milestone version (tag + GitHub release)
  and note the phase here. v0.2.0 is tagged and released (2026-12-06);
  v0.3.0–v0.5.0 are tagged locally, unreleased.
- Dependency policy unchanged: pinned tarballs + `scripts/update_deps.py` +
  `check-deps` CI. New deps follow the same rule.
- Comment style and the "stale comments are bugs" rule apply to all new code.