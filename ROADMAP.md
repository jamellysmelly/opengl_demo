# Roadmap — toy game engine, forward

This project is a cross-platform OpenGL demo/template whose product is
**readability**: a new person should be able to read the whole source top to
bottom. The engine effort below inherits that as a hard constraint — every
feature must stay explainable by one reader. That rules out ECS frameworks,
job systems, reflection-based editors, and other real-engine machinery; a
*toy* engine is the intended altitude.

## Decisions made (2026-12-05/06, still in force)

- **Ambition ceiling:** graphics + game framework (renderer, assets, scene,
  game loop, audio), proven by one tiny game. No scripting unless a later
  phase explicitly opts in. Physics was the one exception the owner opted
  into on 2026-12-06 — the toy layer shipped the same day (see below).
- **Strategy:** the strangler refactor (Phases 1–3) is complete; features
  grow on top of the layer seams it created, not on top of the old coupling.

## Completed phases

Phases 1–5 (layer split, assets + lighting, scene + entities, game loop +
input + the proving game, audio PoC) shipped 2026-12-05/06 as v0.2.0–v0.5.0
(CMake versions; only v0.2.0 and v0.3.0 carry git tags so far — see
Governance), and the two first feature candidates off the Phase 6 menu — toy
physics (`d5b8391`) and asset hot-reload (`b7c148c`) — shipped 2026-12-06
(unversioned; the owner tags at phase boundaries). Results, rationale, and
per-phase detail live in `git log` — this file is the plan going forward,
not a changelog.

## Phase 6 — engine/library split (planned, not started)

> **Current focus is camera work + game features, not this split.** The
> camera feature in flight (click-drag orbit + FPS/third-person modes on a
> yaw/pitch/distance reshape — 2026-12-06) and the remaining game-feel
> additions decided 2026-12-06 (textured grid floor ✓, full gamepad +
> unified bindings) are the active work and are tracked — with their design
> decisions and in-flight state — in `TODO.md`'s In-focus section, per the
> freshness rule. They are feature-tier, so they do not get a ROADMAP
> section; this split stays the next *structural* phase, to be picked up
> after the features land. (The camera reshape is the one with structural
> reach — Camera, the GUI, and the selftest all change — but it is still
> feature-tier: no layer moves.)

Split the single `demo` executable into an `engine` static library plus a
`game` executable: the platform/renderer/scene/camera/input/audio/ImGui
layers move into the library, the main loop and the proving game become a
thin executable on top.

**Why this phase.** Every earlier phase kept the demo running throughout,
so the seams were *designed* but never *proven*: today nothing stops a new
line of game code from reaching into Renderer internals, because there is no
build boundary. The split is the smallest change that makes the layering
enforceable — the compiler becomes the referee, and every later feature has
a clean place to land. It also matches the project's goal of being a
template: `engine` is the reusable half. The game features now in flight
exercise those seams further; once they settle, the split locks the
layering in.

**Shape (proposal, to be refined when the work starts):**

- `lib/engine.a` (or `ENGINE` target): Platform, Renderer, ShaderProgram,
  shaders/texture loading, Scene/Entity (including Body), Physics, Camera,
  Input, Audio, ImGuiHandler.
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

### Later candidates (each its own decision)

- A minimal Lua scripting layer — biggest scope; must stay explainable
  top-to-bottom or it does not belong in this project.

(Toy physics and asset hot-reload were the other two candidates; the owner
picked them ahead of the split on 2026-12-06 and both shipped — see the
completed-phases note above and `git log`.)

## Governance

- Every phase boundary: bump the milestone version (tag + GitHub release)
  and note the phase here. v0.2.0 is tagged and released (2026-12-06);
  v0.3.0 is tagged locally, unreleased — v0.4.0/v0.5.0 exist only as CMake
  versions (no tags yet).
- Dependency policy unchanged: pinned tarballs + `scripts/update_deps.py` +
  `check-deps` CI. New deps follow the same rule.
- Comment style and the "stale comments are bugs" rule apply to all new code.