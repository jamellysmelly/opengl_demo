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

#include "engine.hh"

#include "shaders.hh"

Engine::Engine() {
    std::cout << "Initializing Engine...\n";

    // Initialize SDL (video only: the window and the GL context). ImGui's
    // SDL3 backend opens gamepads it tracks itself, so no gamepad subsystem
    // is initialised here.
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw std::runtime_error(std::string("SDL_Init failed: ") +
                                 SDL_GetError());
    }

    // Configure the OpenGL context we want *before* creating the window
    // (SDL reads these attributes when the context is created). The demo
    // requests 4.6 but accepts any core profile 4.3 or newer: the driver
    // silently downgrades the context to its maximum if it cannot give 4.6,
    // and the code only uses features from 4.3 (checked after creation).
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
                        SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, OPENGL_MAJOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, OPENGL_MINOR_VERSION);

    // Create the window with SDL3's property-based API (the modern way;
    // the old SDL2 approach was a long list of typed flag arguments). Each
    // property is a key/value pair consumed by SDL_CreateWindowWithProperties.
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING,
                          demo_version.data());
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER,
                          SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER,
                          SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER,
                          this->win_w);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER,
                          this->win_h);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN,
                           true);
    SDL_SetBooleanProperty(
        props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);

    this->window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);

    if (this->window == nullptr) {
        throw std::runtime_error(std::string("SDL_CreateWindowWithProperties "
                                             "failed: ") +
                                 SDL_GetError());
    }

    // Create the GL context with the attributes set above and make it
    // current on this thread (GL calls only work when the calling thread
    // has a context made current).
    this->gl_context_background = SDL_GL_CreateContext(this->window);
    if (this->gl_context_background == nullptr) {
        throw std::runtime_error(std::string("SDL_GL_CreateContext failed: ") +
                                 SDL_GetError());
    }
    if (!SDL_GL_MakeCurrent(this->window, this->gl_context_background)) {
        throw std::runtime_error(std::string("SDL_GL_MakeCurrent failed: ") +
                                 SDL_GetError());
    }

    // Load the GL function pointers via GLAD. GLAD is a *generated* loader:
    // instead of linking against libGL, it fills in one function pointer per
    // GL entry point by asking a callback for each name's address. We feed
    // it SDL's GL loader, which has already located the GL library for the
    // current context — the most portable option, and it avoids GLAD's own
    // dlopen machinery.
    if (gladLoadGL([](const char *name) -> GLADapiproc {
            return reinterpret_cast<GLADapiproc>(SDL_GL_GetProcAddress(name));
        }) == 0) {
        throw std::runtime_error("gladLoadGL failed: could not load "
                                 "OpenGL function pointers");
    }

    // Report the version the driver actually gave us (it may be lower than
    // the 4.6 requested above) and bail out if it is older than the
    // supported minimum.
    const char *gl_version_string = (const char *)glGetString(GL_VERSION);
    int gl_major = 0, gl_minor = 0;
    if (gl_version_string != nullptr) {
        // The version is the first field, e.g. "4.6.0 Core Profile ...".
        // An unreadable version string leaves both at 0, which the check
        // below rejects (the minimum is 4.3), so an unchecked return is
        // safe here by construction.
        sscanf(gl_version_string, "%d.%d", &gl_major, &gl_minor);
    }
    bool version_ok = (gl_major > OPENGL_MIN_MAJOR_VERSION) ||
                      (gl_major == OPENGL_MIN_MAJOR_VERSION &&
                       gl_minor >= OPENGL_MIN_MINOR_VERSION);
    if (!version_ok) {
        throw std::runtime_error(std::string("OpenGL core profile ") +
                                 std::to_string(OPENGL_MIN_MAJOR_VERSION) +
                                 "." +
                                 std::to_string(OPENGL_MIN_MINOR_VERSION) +
                                 " or newer is required, but the driver "
                                 "only provides " +
                                 (gl_version_string ? gl_version_string : "?") +
                                 ". Please update your graphics driver.");
    }

    this->opengl_version = gl_version_string ? gl_version_string : "unknown";
    // Query the renderer string once (the previous ternary called
    // glGetString twice for the same value).
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    this->opengl_renderer = renderer ? renderer : "unknown";
    this->system_platform = SDL_GetPlatform();

    std::cout << "OpenGL " << this->opengl_version << " on "
              << this->opengl_renderer << " (" << this->system_platform
              << ")\n";

    // Default GL state: depth testing on, so the nearer cube faces are
    // drawn over the farther ones.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // Generate the vertex array and buffer objects used for the polygon.
    // Both the returned ids and the driver's error state are checked, and
    // either failure throws: treating a broken driver as fatal keeps it
    // from silently drawing nothing, and throwing (rather than just
    // logging, as this used to) matches every other fatal condition in
    // this constructor — and clears the latched GL error here instead of
    // letting a later, unrelated log_gl_error() report it at the wrong
    // call site. The calls just above (glEnable/glDepthFunc) cannot
    // produce errors on a valid context, so any error here belongs to the
    // glGen calls.
    glGenVertexArrays(1, &this->vao);
    glGenBuffers(1, &this->vbo);
    uint32_t gen_error = glGetError();
    if (this->vao == 0 || this->vbo == 0 || gen_error != GL_NO_ERROR) {
        throw std::runtime_error(
            "glGenVertexArrays/glGenBuffers failed (driver returned id " +
            std::to_string(this->vao) + "/" + std::to_string(this->vbo) +
            ", GL error " + std::to_string(gen_error) + ")");
    }

    // Compile and link the shader programs, then default to the vertex-colour
    // one.
    this->vertex_colour_shader =
        ShaderProgram("vertex_colour", vertex_colour_vertex_shader_source,
                      vertex_colour_fragment_shader_source);
    this->solid_colour_shader =
        ShaderProgram("solid_colour", solid_colour_vertex_shader_source,
                      solid_colour_fragment_shader_source);
    this->current_shader = &this->vertex_colour_shader;

    // Initialize the GUI now that the window and GL context exist. This is
    // done *after* every other member is constructed, so the handler can
    // safely reference them.
    this->imgui_handler.init(this);

    // Apply the default frame limit (vsync on).
    this->apply_frame_limit();

    std::cout << "Engine initialized.\n";
}

Engine::~Engine() {
    std::cout << "Quitting...\n";

    // Tear down the GUI *before* destroying the GL context: ImGui releases
    // its font texture, which requires a live GL context.
    this->imgui_handler.shutdown();

    // (The ShaderProgram members are destroyed automatically after the body
    // of this function, in member-declaration order, each deleting its GL
    // program while the context is still alive.)

    if (this->vao != 0) {
        glDeleteVertexArrays(1, &this->vao);
        this->vao = 0;
    }
    if (this->vbo != 0) {
        glDeleteBuffers(1, &this->vbo);
        this->vbo = 0;
    }
    if (this->gl_context_background != nullptr) {
        SDL_GL_DestroyContext(this->gl_context_background);
        this->gl_context_background = nullptr;
    }
    if (this->window != nullptr) {
        SDL_DestroyWindow(this->window);
        this->window = nullptr;
    }
    SDL_Quit();
}

void Engine::apply_frame_limit() {
    bool want_vsync = this->imgui_handler.use_vsync;

    // Compare the wanted state against what the driver actually reports,
    // every call. There is deliberately no cached "what we last applied"
    // state: a cache can desync from the driver (a failed SetSwapInterval,
    // or a change made out of band by the compositor or another tool) and
    // then never retry, leaving the demo stuck in the wrong mode for the
    // rest of the run. The driver query is cheap, and querying it means a
    // transient failure recovers on the next frame instead of latching.
    //
    // A query that fails reports -1 (unknown). That is treated as "not
    // vsync": if vsync is wanted, a SetSwapInterval is attempted (and a
    // failure sets frame_limit_set_failed_, which the GUI reports); if
    // uncapped is wanted, the unknown state already matches and nothing is
    // done.
    //
    // Known limitation: some drivers report an *adaptive* swap interval
    // (also -1, meaning "follow the display's refresh") rather than failing
    // the query. On such a driver the comparison below reads "not vsync"
    // every frame, so with vsync wanted the demo re-issues SetSwapInterval(1)
    // every frame — harmless (the call succeeds and the state converges) but
    // noisy in the log if the driver rejects it. Distinguishing "query
    // failed" from "adaptive" is not possible through SDL's API, so this is
    // accepted rather than worked around.
    int current = this->current_swap_interval();
    if (want_vsync == (current == 1)) {
        // Already in the wanted state. Clear the failure flag too: it only
        // describes the *last* attempt, and the driver state now matches
        // the request, so any warning from an earlier failed attempt is
        // stale.
        this->frame_limit_set_failed_ = false;
        return;
    }
    if (!SDL_GL_SetSwapInterval(want_vsync ? 1 : 0)) {
        std::cerr << "Warning: could not set swap interval to "
                  << (want_vsync ? 1 : 0) << ": " << SDL_GetError() << "\n";
        this->frame_limit_set_failed_ = true;
        return;
    }
    this->frame_limit_set_failed_ = false;
}

int32_t Engine::current_swap_interval() const {
    int current = -1;
    if (SDL_GL_GetSwapInterval(&current)) {
        return current;
    }
    return -1;
}

// Toggles fullscreen on the engine's window (called on F11).
static void trigger_full_screen(Engine *engine) {
    SDL_WindowFlags flags = SDL_GetWindowFlags(engine->window);
    bool is_fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    SDL_SetWindowFullscreen(engine->window, !is_fullscreen);
}

void Engine::poll_events() {
    while (SDL_PollEvent(&this->event)) {
        // Let ImGui see the event first (keyboard/gamepad navigation).
        ImGui_ImplSDL3_ProcessEvent(&this->event);

        switch (this->event.type) {
        case SDL_EVENT_QUIT:
            // Window-manager close (X11 WM_DELETE_WINDOW, Wayland
            // xdg_toplevel.close) also ends up here: with the default
            // SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE hint, SDL posts an
            // SDL_EVENT_QUIT when the last visible window's close is
            // requested (SDL_windowevents.c). Verified against the SDL3
            // source; if that hint ever changed, the fallback would be an
            // SDL_EVENT_WINDOW_CLOSE_REQUESTED case here — but not both
            // at once, or the quit could race ~Engine() while SDL is
            // still tearing the window down.
            this->should_run = false;
            break;

        case SDL_EVENT_KEY_DOWN:
            switch (this->event.key.key) {
            case SDLK_ESCAPE:
                this->imgui_handler.show_close_game_popup = true;
                break;
            case SDLK_F11:
                trigger_full_screen(this);
                break;
            default:
                break;
            }
            break;

        default:
            break;
        }
    }
}

void Engine::begin_frame() {
    // Apply any frame-limit change made through the GUI this frame.
    this->apply_frame_limit();

    // Query the current drawable size (this is the pixel size, so high-DPI
    // is handled correctly) and set the viewport to match.
    SDL_GetWindowSizeInPixels(this->window, &this->win_w, &this->win_h);
    glViewport(0, 0, this->win_w, this->win_h);

    // Clear to the current background colour, and clear depth.
    glClearColor(this->imgui_handler.background_colour.x,
                 this->imgui_handler.background_colour.y,
                 this->imgui_handler.background_colour.z,
                 this->imgui_handler.background_colour.w);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Engine::end_frame() {
    // Swap the buffers to present the frame to the screen.
    SDL_GL_SwapWindow(this->window);

    // Software frame limiting: if vsync is off, sleep until the per-frame
    // budget is reached. With vsync on, the GPU paces us and we skip the
    // sleep entirely.
    //
    // Note the budget is measured *after* the swap, so the achieved frame
    // rate is 1 / (budget + frame render time) — the GUI's FPS reading will
    // sit slightly below max_fps. That is inherent to sleeping after the
    // present rather than before it; moving the sleep earlier would need a
    // timestamp of the previous frame's end.
    double budget = this->imgui_handler.frame_time_budget();
    if (budget > 0.0) {
        std::chrono::steady_clock::time_point start =
            std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point target =
            start +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(budget));

        // Sleep all but the last ~1 ms of the budget, then spin. Pure
        // spinning burns a full core at low FPS caps and turns every
        // schedule quantum into a syscall storm at high ones; pure sleeping
        // overshoots by a scheduler tick (several ms) and caps the rate far
        // below max_fps. The hybrid gets the accuracy of spinning with the
        // CPU cost of sleeping. The spin tail is deliberately short enough
        // that a scheduler tick cannot overshoot it by much.
        constexpr double spin_tail_s = 0.001;
        if (budget > spin_tail_s) {
            std::this_thread::sleep_for(
                std::chrono::duration<double>(budget - spin_tail_s));
        }
        while (std::chrono::steady_clock::now() < target) {
            std::this_thread::yield();
        }
    }
}
