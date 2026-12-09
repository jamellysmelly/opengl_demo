/*
 * Copyright (C) 2022-2026 Jamal Royce Smith <smellyjamelly@shaw.ca>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

// The program's entry point: argument parsing (--version, --selftest),
// Engine construction, and the main loop. main.cc also holds the self test,
// which is the smoke test that CI cannot run (the headless runners have no
// GL 4.6 context) — see CONTRIBUTING.md.

#include "engine.hh"

#include <cmath> // std::lround
#include <cstring>
#include <ctime>
#include <filesystem> // std::filesystem::path (the hot-reload selftest)
#include <fstream>    // std::ifstream/ofstream (the hot-reload selftest)
#include <iomanip> // std::get_time
#include <sstream>
#include <string>

// glibc version reporting. gnu_get_libc_version() exists only on glibc
// systems (Linux): Windows and macOS have no glibc — they link the MSVC
// runtime DLLs / libSystem instead — so the "Requires: glibc" line is
// simply never printed there. The header is included whenever __GLIBC__ is
// defined; whether the line actually prints depends on CMake's probe (see
// DEMO_GLIBC_VERSION below).
#ifdef __GLIBC__
#include <gnu/libc-version.h>
#endif

// The build type for the --version output (set by CMakeLists.txt; the
// fallback keeps the file compilable outside the CMake build).
#ifndef DEMO_BUILD_TYPE
#define DEMO_BUILD_TYPE "unspecified"
#endif

// The glibc version the binary was built against, baked in by CMake. The
// fallback keeps the file compilable outside the CMake build; the empty
// string means "version unknown" and tells the reporting block below to
// skip the line (this also covers cross-compiling, where CMake's probe
// compiles but cannot run).
#ifndef DEMO_GLIBC_VERSION
#define DEMO_GLIBC_VERSION ""
#endif

// The compiler that built this binary, as a string.
static std::string compiler_id() {
#if defined(_MSC_VER)
    return "MSVC " + std::to_string(_MSC_FULL_VER);
#elif defined(__clang__)
    return std::string("Clang ") + __VERSION__;
#elif defined(__GNUC__)
    return std::string("GCC ") + __VERSION__;
#else
    // Any other compiler that defines __VERSION__.
    return __VERSION__;
#endif
}

// The C++ standard the compiler was invoked with, as a string.
static std::string cpp_standard() {
#if __cplusplus >= 202302L
    return "C++23";
#elif __cplusplus >= 202002L
    return "C++20";
#elif __cplusplus >= 201703L
    return "C++17";
#else
    return "C++ (unknown)";
#endif
}

// The operating system and architecture this binary was built for.
static std::string platform_id() {
#if defined(__linux__)
    const char *os = "Linux";
#elif defined(__APPLE__)
    const char *os = "macOS";
#elif defined(_WIN32)
    const char *os = "Windows";
#else
    const char *os = "unknown OS";
#endif
#if defined(__x86_64__) || defined(_M_X64)
    const char *arch = "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    const char *arch = "arm64";
#elif defined(__i386__) || defined(_M_IX86)
    const char *arch = "x86";
#else
    const char *arch = "unknown arch";
#endif
    return std::string(os) + " " + arch;
}

// The full --version output: the demo version, how the binary was built,
// and the exact dependency versions it was compiled against. The dependency
// versions come from the dependencies' own headers, so this reports what
// actually got built (it follows scripts/update_deps.py automatically).
static void print_version() {
    std::cout << demo_version << std::endl;
    // Format the build date cleanly (raw __DATE__ has a double space before
    // single-digit days). If the format is unrecognised, fall back to the raw
    // string rather than printing a zeroed date.
    std::tm build_time{};
    std::istringstream date_stream(__DATE__);
    date_stream >> std::get_time(&build_time, "%b %d %Y");
    char build_date[32] = {};
    if (!date_stream.fail()) {
        std::strftime(build_date, sizeof(build_date), "%b %e %Y", &build_time);
    }
    std::cout << "Built with: " << compiler_id() << " (" << cpp_standard()
              << ", " << DEMO_BUILD_TYPE << ") on " << platform_id()
              << " built " << (build_date[0] != '\0' ? build_date : __DATE__)
              << std::endl;
    // The glibc version the binary was built against is its minimum (a
    // binary runs only on glibc >= its build host). Show the running
    // machine's glibc only when it differs — the common case is identical.
    // Two gates: __GLIBC__ (Windows/macOS have no glibc) and a non-empty
    // DEMO_GLIBC_VERSION (CMake only *runs* its probe where the probe binary
    // can execute; empty means "unknown", so skip). The check is runtime,
    // not #if: the preprocessor cannot index a string literal.
#if defined(__GLIBC__)
    if (DEMO_GLIBC_VERSION[0] != '\0') {
        const char *running = gnu_get_libc_version();
        std::cout << "Requires: glibc " DEMO_GLIBC_VERSION;
        if (std::strcmp(running, DEMO_GLIBC_VERSION) != 0) {
            std::cout << " (this machine has " << running << ")";
        }
        std::cout << std::endl;
    }
#endif
    std::cout << "Dependencies: SDL3 " << SDL_MAJOR_VERSION << "."
              << SDL_MINOR_VERSION << "." << SDL_MICRO_VERSION << ", GLAD "
              << GLAD_GENERATOR_VERSION << ", GLM " << GLM_VERSION_MAJOR << "."
              << GLM_VERSION_MINOR << "." << GLM_VERSION_PATCH
              << ", Dear ImGui " << IMGUI_VERSION << std::endl;
    std::cout << "OpenGL: " << OPENGL_MAJOR_VERSION << "."
              << OPENGL_MINOR_VERSION << " core profile requested ("
              << OPENGL_MIN_MAJOR_VERSION << "." << OPENGL_MIN_MINOR_VERSION
              << " or newer accepted)" << std::endl;
}

// Renders one full frame (scene + GUI) in the fixed order: input, state, 3D
// scene, GUI, present, frame limit. All the ordering logic lives in
// Engine::render_one_frame(); this wrapper exists so the self test and the
// main loop share exactly one frame path.
static void render_one_frame(Engine *demo) { demo->render_one_frame(); }

// A headless-ish self test that exercises the code paths most likely to
// crash (engine construction, GL context, shader compile, ImGui init, and a
// few real render frames across every polygon/shader/camera combination),
// plus a pixel-level framebuffer check (viewport size + the sky's horizon
// colour) that the state-only checks cannot catch.
// Returns 0 on success, non-zero on the first failure. CI cannot run it (the
// headless runners have no GL context — see the file header), so it runs on
// real hardware: before submitting a change, and first thing if the demo
// crashes.
static int run_selftest() {
    std::cout << "[selftest] starting...\n";

    // 1. Constructing the Engine is the main crash vector: it initializes
    //    SDL, creates the window + GL context, loads GLAD, compiles the
    //    shaders, and initializes ImGui. If this throws or crashes, the demo
    //    never ran.
    auto demo = std::make_unique<Engine>();
    std::cout << "[selftest] engine constructed. GL: "
              << demo->platform.opengl_version << " on "
              << demo->platform.opengl_renderer << "\n";

    // 1b. The game level (the default scene) must be well-formed: the
    //     player, the floor, and the collectibles, each with a mesh
    //     pointer. (A regression here — an empty or malformed level — would
    //     make every render check below vacuous.)
    if (demo->scene.size() !=
        Game::first_collectible_index + Game::collectible_count) {
        std::cerr << "[selftest] expected "
                  << (Game::first_collectible_index + Game::collectible_count)
                  << " entities in the game level, got " << demo->scene.size()
                  << "\n";
        return 1;
    }
    for (size_t i = 0; i < demo->scene.size(); ++i) {
        if (demo->scene.get(i).mesh == nullptr) {
            std::cerr << "[selftest] entity " << i << " has no mesh\n";
            return 1;
        }
    }
    std::cout << "[selftest] game level check passed (" << demo->scene.size()
              << " entities, all with meshes)\n";

    // 1c. The game simulation, driven directly (no keyboard needed): one
    //     scripted update moves the player, walking onto a collectible
    //     collects it, and the win state arrives when the last one is
    //     gone. This is pure logic — it exercises the fixed update's real
    //     path (Scene::snapshot_previous, movement, pickup, removal)
    //     without depending on input or rendering.
    {
        demo->game.start(demo->scene);
        if (demo->scene.size() !=
            Game::first_collectible_index + Game::collectible_count) {
            std::cerr << "[selftest] game restart did not rebuild the level\n";
            return 1;
        }
        // Park the player right on top of the first collectible (the first
        // index past the player and the floor, at radius 3 on the +X axis)
        // and run one update: the pickup must fire and the entity count
        // must drop by one. The Audio is passed through as-is: play() on a
        // degraded (no-device) audio is a silent no-op, so this check runs
        // on any machine.
        demo->scene.get(0).translation =
            demo->scene.get(Game::first_collectible_index).translation;
        Input parked_input{}; // nothing held: movement is zero, pickup still applies
        demo->game.update(demo->scene, parked_input, demo->audio,
                          fixed_timestep_s, 0.0f);
        if (demo->game.collected() != 1 ||
            demo->scene.size() !=
                Game::first_collectible_index + Game::collectible_count - 1) {
            std::cerr << "[selftest] scripted pickup failed (collected "
                      << demo->game.collected() << ", scene has "
                      << demo->scene.size() << " entities)\n";
            return 1;
        }
        // Collect the rest by teleporting onto each in turn.
        while (!demo->game.won() &&
               demo->scene.size() > Game::first_collectible_index) {
            demo->scene.get(0).translation =
                demo->scene.get(Game::first_collectible_index).translation;
            demo->game.update(demo->scene, parked_input, demo->audio,
                              fixed_timestep_s, 0.0f);
        }
        if (!demo->game.won() ||
            demo->scene.size() != Game::first_collectible_index) {
            std::cerr << "[selftest] win state not reached (collected "
                      << demo->game.collected() << ", scene has "
                      << demo->scene.size() << " entities)\n";
            return 1;
        }
        std::cout << "[selftest] game simulation check passed (scripted "
                     "movement, pickup, win state)\n";
    }

    // 1c-bis. The toy physics layer, driven directly (pure logic, no
    //     input or rendering): one scripted fall verifies gravity pulls
    //     the player down and the ground clamp stops it at the ground
    //     height, and one scripted jump verifies the upward velocity
    //     lifts the player off the ground and gravity brings it back.
    {
        demo->game.start(demo->scene);
        Entity &player = demo->scene.get(0);
        const PhysicsWorld world{}; // the step's defaults: gravity -20, ground 0, bound 4

        // Start the player in the air with no velocity: one step must
        // move it down (gravity), and enough steps must land it exactly
        // on the ground with the velocity zeroed.
        player.translation.y = 2.0f;
        player.body.velocity = glm::vec3(0.0f);
        physics_step(player, world, glm::vec3(0.0f), false, 0.0f,
                     fixed_timestep_s);
        if (player.translation.y >= 2.0f) {
            std::cerr << "[selftest] physics: gravity did not pull the "
                         "player down (y = "
                      << player.translation.y << ")\n";
            return 1;
        }
        for (int i = 0; i < 120 && player.translation.y > world.ground_y;
             ++i) {
            physics_step(player, world, glm::vec3(0.0f), false, 0.0f,
                         fixed_timestep_s);
        }
        if (player.translation.y != world.ground_y ||
            player.body.velocity.y != 0.0f || !player.body.grounded) {
            std::cerr << "[selftest] physics: the ground clamp failed (y = "
                      << player.translation.y << ", vy = "
                      << player.body.velocity.y << ", grounded = "
                      << player.body.grounded << ")\n";
            return 1;
        }

        // A jump from the ground must lift the player; gravity must then
        // bring it back down to the ground within the same step budget.
        physics_step(player, world, glm::vec3(0.0f), true, Game::jump_speed,
                     fixed_timestep_s);
        if (player.translation.y <= world.ground_y) {
            std::cerr << "[selftest] physics: the jump did not lift the "
                         "player (y = "
                      << player.translation.y << ")\n";
            return 1;
        }
        for (int i = 0; i < 120 && player.translation.y > world.ground_y;
             ++i) {
            physics_step(player, world, glm::vec3(0.0f), false, 0.0f,
                         fixed_timestep_s);
        }
        if (player.translation.y != world.ground_y || !player.body.grounded) {
            std::cerr << "[selftest] physics: the player did not land back "
                         "on the ground (y = "
                      << player.translation.y << ")\n";
            return 1;
        }
        std::cout << "[selftest] physics check passed (gravity, ground "
                     "clamp, jump)\n";
    }

    // 1c-ter. Asset hot-reload: the reload paths must be failure-tolerant
    //     (a broken edit keeps the running assets) and must actually
    //     re-read the files. Three checks: a clean shader reload swaps in
    //     new programs with no error; a shader file corrupted on disk is
    //     rejected with the old program still loaded; a corrupt WAV keeps
    //     the sound's previous buffer.
    {
        // Clean reload: every program recompiles from the untouched files.
        demo->renderer.reload_shaders();
        if (!demo->renderer.last_reload_error().empty() ||
            !demo->renderer.lit_shader.loaded()) {
            std::cerr << "[selftest] hot-reload: clean shader reload failed: "
                      << demo->renderer.last_reload_error() << "\n";
            return 1;
        }

        // Corrupt one shader file on disk: the reload must fail (the
        // broken source never compiles) and the running program must
        // survive. The file corrupted is the one the binary actually
        // resolves first — <exe-dir>/shaders/ (the build-tree copy CMake
        // POST_BUILDs next to the binary), not the source tree — and it
        // is restored afterwards so the render sweep below runs on the
        // real shaders.
        const std::filesystem::path broken =
            std::filesystem::path(SDL_GetBasePath()) / "shaders" / "lit.frag";
        std::string original;
        {
            std::ifstream in(broken, std::ios::binary);
            original.assign(std::istreambuf_iterator<char>(in),
                            std::istreambuf_iterator<char>());
        }
        {
            // A write that silently fails would leave the real shader in
            // place and turn this check into a false failure, so a file that
            // cannot be opened is reported as the cause.
            std::ofstream out(broken, std::ios::binary | std::ios::trunc);
            if (!out) {
                std::cerr << "[selftest] hot-reload: cannot write "
                          << broken.string() << "\n";
                return 1;
            }
            out << "this is not a shader\n";
        }
        demo->renderer.reload_shaders();
        bool rejected = !demo->renderer.last_reload_error().empty() &&
                        demo->renderer.lit_shader.loaded();
        {
            std::ofstream out(broken, std::ios::binary | std::ios::trunc);
            out << original;
        }
        demo->renderer.reload_shaders(); // restore the good programs
        if (!rejected || !demo->renderer.last_reload_error().empty()) {
            std::cerr << "[selftest] hot-reload: a broken shader was not "
                         "rejected (error: '"
                      << demo->renderer.last_reload_error() << "')\n";
            return 1;
        }

        // A corrupt WAV must keep the sound's previous buffer (the reload
        // reports the failure; play() still works on the old data). Same
        // resolution rule as the shader: the exe-dir copy first.
        const std::filesystem::path corrupt =
            std::filesystem::path(SDL_GetBasePath()) / "assets" / "sounds" /
            "pickup.wav";
        std::string wav_original;
        {
            std::ifstream in(corrupt, std::ios::binary);
            wav_original.assign(std::istreambuf_iterator<char>(in),
                                std::istreambuf_iterator<char>());
        }
        {
            // Same guard as the shader corruption above.
            std::ofstream out(corrupt, std::ios::binary | std::ios::trunc);
            if (!out) {
                std::cerr << "[selftest] hot-reload: cannot write "
                          << corrupt.string() << "\n";
                return 1;
            }
            out << "not a wav";
        }
        demo->audio.reload_sounds();
        bool sound_kept = !demo->audio.last_reload_error().empty();
        {
            std::ofstream out(corrupt, std::ios::binary | std::ios::trunc);
            out << wav_original;
        }
        demo->audio.reload_sounds(); // restore the good bank
        if (!sound_kept || !demo->audio.last_reload_error().empty()) {
            std::cerr << "[selftest] hot-reload: a corrupt WAV was not "
                         "handled (error: '"
                      << demo->audio.last_reload_error() << "')\n";
            return 1;
        }
        std::cout << "[selftest] hot-reload check passed (clean reload, "
                     "broken shader rejected, corrupt WAV kept)\n";
    }

    // 1d. The demo level is the selftest's render fixture: rebuild it so
    //     the polygon/shader sweep below exercises the still-life scene
    //     it was written for (and build_demo_level() stays covered).
    demo->scene.build_demo_level();
    if (demo->scene.size() != 3) {
        std::cerr << "[selftest] expected 3 entities in the demo level, got "
                  << demo->scene.size() << "\n";
        return 1;
    }

    // 2. Pixel-level check: set a deliberately wrong viewport, run
    //    update_window_size() (which must correct it), clear the framebuffer
    //    to a known colour, read the corner pixel back, and verify both.
    //    This catches viewport/resolution regressions (e.g. a dropped
    //    glViewport) that the rest of the selftest cannot see — it checks GL
    //    state, not framebuffer output. Seeding a wrong viewport first means
    //    the check does not depend on the driver's default viewport
    //    coincidentally matching the drawable.
    //
    //    The sky pass (begin_frame) draws over the clear colour, so the
    //    check reads the *bottom* of the frame, where the sky's horizon end
    //    is the background colour — the pixel still verifies the clear
    //    path's colour plumbing (the sky shader reads the same uniform the
    //    clear sets). A wrong viewport would put the sky triangle off the
    //    sampled pixel, so the viewport half of the check stays covered too.
    {
        glViewport(1, 1, 1, 1); // wrong on purpose
        demo->platform.update_window_size();
        int32_t viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        int32_t w = demo->platform.width();
        int32_t h = demo->platform.height();
        if (viewport[2] != w || viewport[3] != h) {
            std::cerr << "[selftest] viewport mismatch: " << viewport[2] << "x"
                      << viewport[3] << ", expected " << w << "x" << h << "\n";
            return 1;
        }

        const glm::vec4 test_colour(0.25f, 0.5f, 0.75f, 1.0f);
        demo->renderer.begin_frame(test_colour);
        uint8_t pixel[4] = {};
        // Bottom-left corner (GL's origin is bottom-left): the sky's
        // horizon end, which is the background colour (see the sky shader).
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        // GL rounds the float colour to the nearest byte when writing
        // GL_UNSIGNED_BYTE, so compute the expectation the same way.
        auto to_byte = [](float v) {
            return static_cast<uint8_t>(std::lround(v * 255.0f));
        };
        uint8_t expected[3] = {to_byte(test_colour.x), to_byte(test_colour.y),
                               to_byte(test_colour.z)};
        // The sky's smoothstep starts blending toward the zenith just above
        // the horizon, so the very-bottom pixel can be a byte or two off the
        // exact horizon colour; a small tolerance covers the blend without
        // weakening the check (a wrong viewport or a broken sky would be
        // off by far more).
        const int tolerance = 3;
        bool matches = true;
        for (int c = 0; c < 3; ++c) {
            if (std::abs((int)pixel[c] - (int)expected[c]) > tolerance) {
                matches = false;
            }
        }
        if (!matches) {
            std::cerr << "[selftest] horizon colour not in framebuffer: "
                      << "expected ~(" << (int)expected[0] << ","
                      << (int)expected[1] << "," << (int)expected[2]
                      << ") got (" << (int)pixel[0] << "," << (int)pixel[1]
                      << "," << (int)pixel[2] << ")\n";
            return 1;
        }
        std::cout << "[selftest] framebuffer check passed (" << w << "x" << h
                  << ", viewport + horizon colour verified)\n";
    }

    const PolygonType polygons[] = {PolygonType::Triangle, PolygonType::Square,
                                    PolygonType::Cube};

    // 3. Render a few frames for every polygon/shader combination so each
    //    VBO layout and each shader program gets exercised. The scene holds
    //    one entity per polygon type (the hardcoded level), so swapping the
    //    selected entity's mesh exercises every mesh without rebuilding the
    //    level. The camera's parameters (yaw/pitch/distance/target) are
    //    varied across the frames so every rotation path runs.
    for (int frame = 0; frame < 5; ++frame) {
        for (const ShaderProgram *shader :
             {&demo->renderer.vertex_colour_shader,
              &demo->renderer.solid_colour_shader,
              &demo->renderer.lit_shader, &demo->renderer.textured_shader}) {
            demo->renderer.current_shader = shader;
            for (auto polygon : polygons) {
                // Point the selected entity at this polygon's mesh.
                demo->scene.get(0).mesh = &mesh_data_for(polygon);
                // Vary the camera: yaw turns about the vertical axis, the
                // pitch looks up/down, the distance pulls back, and the
                // target shifts the orbit centre. Every parameter is inside
                // its clamp limits, so clamp_parameters() is a no-op here
                // (the clamps are exercised by the input paths, not the
                // selftest).
                demo->camera.yaw += 0.3f;
                demo->camera.pitch =
                    (frame % 2 == 0) ? 0.3f : -0.3f;
                demo->camera.distance = 2.0f + frame * 0.5f;
                demo->camera.target = glm::vec3(0.2f * frame, 0.0f,
                                                -0.1f * frame);
                // Mutate the selected entity's solid colour before
                // each frame so the solid-colour shader's uniform
                // upload is exercised with a changing value, not just
                // the initial one (the vertex-colour shader ignores
                // the uniform).
                Entity &selected = demo->scene.get(0);
                selected.solid_colour.x = Scene::random_float();
                selected.solid_colour.y = Scene::random_float();
                selected.solid_colour.z = Scene::random_float();
                render_one_frame(demo.get());

                if (glGetError() != GL_NO_ERROR) {
                    std::cerr << "[selftest] GL error detected\n";
                    return 1;
                }
            }
        }
    }

    // 4. Toggle auto-rotate and the frame limiter so those paths run too,
    //    and verify the driver actually applies the requested swap interval
    //    (this is a hard failure if a future change regresses vsync).
    demo->imgui_handler.toggle_auto_rotate = false;

    // Vsync on -> the driver should report a swap interval of 1.
    demo->imgui_handler.use_vsync = true;
    render_one_frame(demo.get());
    int32_t vsync_interval = demo->platform.query_swap_interval();
    std::cout << "[selftest] vsync on  -> driver swap interval = "
              << vsync_interval << "\n";

    // Vsync off, capped -> the driver should report a swap interval of 0.
    demo->imgui_handler.use_vsync = false;
    demo->imgui_handler.max_fps = 60;
    render_one_frame(demo.get());
    int32_t off_interval = demo->platform.query_swap_interval();
    std::cout << "[selftest] vsync off -> driver swap interval = "
              << off_interval << "\n";
    demo->imgui_handler.use_vsync = true;
    demo->imgui_handler.toggle_auto_rotate = true;

    // Only enforce the exact values when the driver reports a definite
    // state; some drivers return an error/unknown for GetSwapInterval.
    if (vsync_interval >= 0 && vsync_interval != 1) {
        std::cerr << "[selftest] vsync was requested but the driver swap "
                     "interval is "
                  << vsync_interval << " (expected 1)\n";
        return 1;
    }
    if (off_interval >= 0 && off_interval != 0) {
        std::cerr << "[selftest] vsync was disabled but the driver swap "
                     "interval is "
                  << off_interval << " (expected 0)\n";
        return 1;
    }

    // 5. Exercise the quit-menu code path (open -> the frame renders with
    //    the simulation paused -> close) without actually quitting, then
    //    quit cleanly.
    demo->imgui_handler.show_close_game_popup = true;
    render_one_frame(demo.get()); // paused frame with the menu up
    demo->imgui_handler.show_close_game_popup = false;
    render_one_frame(demo.get()); // resumes
    demo->should_run = false;

    // Dropping `demo` here runs ~Engine(), which tears down ImGui, the GL
    // resources, the window, and SDL. A crash on the way out (e.g. releasing
    // the font texture after the context is gone) is also a self-test
    // failure.
    demo.reset();

    std::cout << "[selftest] PASSED\n";
    return 0;
}

// Prints the usage text for --help.
static void print_help() {
    std::cout << "Usage: demo [options]\n"
              << "\n"
              << "Options:\n"
              << "  (none)       run the interactive demo\n"
              << "  --selftest   run the smoke test (engine, shaders, GL\n"
              << "               state) instead of the demo\n"
              << "  --version    print version and build info, then exit\n"
              << "  -v           same as --version\n"
              << "  --help, -h   print this help and exit\n"
              << "\n"
              << "Flags are processed in order; the first one that exits\n"
              << "(--version, --help) wins, and an unknown argument is an\n"
              << "error.\n"
              << "\n"
              << "Exit codes: 0 on success, 1 on a bad argument or runtime\n"
              << "failure (the reason is printed to stderr).\n";
}

// Ask hybrid-graphics Windows laptops (NVIDIA Optimus, AMD PowerXpress) to
// run the demo on the discrete GPU. The drivers look for these exported
// symbols in the executable; without them an OpenGL program defaults to the
// integrated GPU, and the Windows "High performance" graphics setting does
// not override that for OpenGL. The block compiles only on Windows.
#ifdef _WIN32
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main(int argc, char **argv) {
    // One pass over the arguments. --version/-v and --help/-h exit before
    // touching SDL or GL (cheap, and they work even on a machine that cannot
    // run the demo — note this also means they print no banner, which is
    // deliberate: the banner is for a run, not for a query); --selftest is
    // remembered for after the banner. Flags are processed in order and the
    // first one that exits wins; unknown arguments are reported rather than
    // silently ignored.
    bool selftest = false;
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (std::strcmp(arg, "--version") == 0 || std::strcmp(arg, "-v") == 0) {
            print_version();
            return 0;
        }
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            print_help();
            return 0;
        }
        if (std::strcmp(arg, "--selftest") == 0) {
            selftest = true;
            continue;
        }
        std::cerr << "Unknown argument: " << arg << " (try --help)\n";
        return 1;
    }

    // Version line, then a blank line, then the disclaimer (which ends with
    // its own newline; the endl adds the blank line after it).
    std::cout << demo_version << "\n\n";
    std::cout << disclaimer << std::endl;

    try {
        if (selftest) {
            return run_selftest();
        }

        // Allocate the rendering engine.
        auto demo = std::make_unique<Engine>();

        // Send intro text to the terminal.
        std::cout << "Running on " << demo->platform.system_platform << "...\n";

        // Main loop.
        while (demo->should_run) {
            render_one_frame(demo.get());
        }
    } catch (const std::exception &e) {
        std::cerr << "Exception caught: " << e.what() << std::endl;
        // 1, not -1: the shell sees the low 8 bits, so -1 would surface as
        // 255 and collide with signal-death exit statuses. 1 means "ran but
        // failed" (matching the bad-argument path above); 0 means success.
        return 1;
    }
    return 0;
}
