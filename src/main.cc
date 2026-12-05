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

#include <cstring>
#include <string>

// Renders one full frame (scene + GUI) for the current engine state, in the
// fixed order the frame must happen: input, state, 3D scene, GUI, present.
static void render_one_frame(Engine *demo) {
    demo->poll_events();
    demo->begin_frame();
    demo->camera.update_view(demo, demo->current_shader->id());
    demo->polygon.present_current_polygon(demo);
    demo->imgui_handler.present_imgui(demo);
    demo->end_frame();
}

// A short headless-ish self test that exercises the code paths most likely to
// crash (engine construction, GL context, shader compile, ImGui init, and a
// few real render frames across every polygon/shader/camera combination).
// Returns 0 on success, non-zero on the first failure. Intended for CI and
// for catching the original segmentation fault before a human has to.
static int run_selftest() {
    std::cout << "[selftest] starting...\n";

    // 1. Constructing the Engine is the main historical crash vector: it
    //    initializes SDL, creates the window + GL context, loads GLAD,
    //    compiles the shaders, and initializes ImGui. If this throws or
    //    crashes, the demo never ran.
    auto demo = std::make_unique<Engine>();
    std::cout << "[selftest] engine constructed. GL: " << demo->opengl_version
              << " on " << demo->opengl_renderer << "\n";

    const PolygonType polygons[] = {PolygonType::Triangle,
                                    PolygonType::Square,
                                    PolygonType::Cube};
    // Every combination the demo can present: three polygons, two shaders,
    // three rotation axes.
    const glm::vec3 axes[] = {CameraAxis::X, CameraAxis::Y, CameraAxis::Z};

    // 2. Render a few frames for every polygon/shader/camera-axis
    //    combination so each VBO layout, each shader program, and each
    //    rotation axis gets exercised.
    for (int frame = 0; frame < 5; ++frame) {
        for (const ShaderProgram *shader :
             {&demo->vertex_colour_shader, &demo->solid_colour_shader}) {
            demo->current_shader = shader;
            for (auto polygon : polygons) {
                demo->polygon.current_polygon = polygon;
                for (auto axis : axes) {
                    demo->camera.current_rotate_axis = axis;
                    demo->camera.current_rotate_angle += 0.3f;
                    render_one_frame(demo.get());

                    if (glGetError() != GL_NO_ERROR) {
                        std::cerr << "[selftest] GL error detected\n";
                        return 1;
                    }
                }
            }
        }
        // Exercise the random-colour path and a camera translation.
        demo->polygon.rand_colour();
        demo->camera.current_trans_vec =
            glm::vec3(0.2f, -0.1f, -2.0f + frame * 0.01f);
    }

    // 3. Toggle auto-rotate and the frame limiter so those paths run too,
    //    and verify the driver actually applies the requested swap interval
    //    (this is a hard failure if a future change regresses vsync).
    demo->imgui_handler.toggle_auto_rotate = false;

    // Vsync on -> the driver should report a swap interval of 1.
    demo->imgui_handler.use_vsync = true;
    render_one_frame(demo.get());
    int32_t vsync_interval = demo->current_swap_interval();
    std::cout << "[selftest] vsync on  -> driver swap interval = "
              << vsync_interval << "\n";

    // Vsync off, capped -> the driver should report a swap interval of 0.
    demo->imgui_handler.use_vsync = false;
    demo->imgui_handler.max_fps = 60;
    render_one_frame(demo.get());
    int32_t off_interval = demo->current_swap_interval();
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

    // 4. Exercise the close-confirmation popup code path without actually
    //    quitting, then quit cleanly.
    demo->imgui_handler.show_close_game_popup = true;
    render_one_frame(demo.get());
    demo->should_run = false;

    // Dropping `demo` here runs ~Engine(), which tears down ImGui, the GL
    // resources, the window, and SDL. A crash on the way out (e.g. releasing
    // the font texture after the context is gone) is also a self-test
    // failure.
    demo.reset();

    std::cout << "[selftest] PASSED\n";
    return 0;
}

int main(int argc, char **argv) {
    // --version / -v: print the version and exit before touching SDL or GL
    // (cheap, and it works even on a machine that cannot run the demo).
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0 ||
            std::strcmp(argv[i], "-v") == 0) {
            std::cout << demo_version << std::endl;
            return 0;
        }
    }

    std::cout << demo_version << "\n" << std::endl;
    std::cout << disclaimer << std::endl;

    // --selftest: run the smoke test instead of the interactive demo.
    bool selftest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--selftest") == 0) {
            selftest = true;
        }
    }

    try {
        if (selftest) {
            return run_selftest();
        }

        // Allocate the rendering engine.
        auto demo = std::make_unique<Engine>();

        // Send intro text to the terminal.
        std::cout << "Running on " << demo->system_platform << "...\n"
                  << std::endl;

        // Main loop.
        while (demo->should_run) {
            render_one_frame(demo.get());
        }
    } catch (const std::exception &e) {
        std::cerr << "Exception caught: " << e.what() << std::endl;
        return -1;
    }
    return 0;
}
