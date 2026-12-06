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
    std::cout << "Initializing Engine...\n" << std::endl;

    // Initialize SDL (video for the window/GL context, gamepad for GUI
    // navigation).
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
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
                          demo_version.c_str());
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER,
                          SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER,
                          SDL_WINDOWPOS_CENTERED);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER,
                          this->win_w);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER,
                          this->win_h);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN,
                           true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN,
                           true);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN,
                           true);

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
            return reinterpret_cast<GLADapiproc>(
                SDL_GL_GetProcAddress(name));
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
        // The version is the first field, e.g. "4.6.0 Core Profile ..."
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
    this->opengl_renderer =
        (const char *)glGetString(GL_RENDERER) ?
            (const char *)glGetString(GL_RENDERER)
            : "unknown";
    this->system_platform = SDL_GetPlatform();

    std::cout << "OpenGL " << this->opengl_version << " on "
              << this->opengl_renderer << " (" << this->system_platform
              << ")\n";

    // Default GL state: depth testing on, so the nearer cube faces are
    // drawn over the farther ones.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // Generate the vertex array and buffer objects used for the polygon.
    glGenVertexArrays(1, &this->vao);
    glGenBuffers(1, &this->vbo);
    ShaderProgram::log_gl_error("vao/vbo generation");

    // Compile and link the shader programs, then default to the vertex-colour
    // one.
    this->vertex_colour_shader = ShaderProgram(
        "vertex_colour", vertex_colour_vertex_shader_source,
        vertex_colour_fragment_shader_source);
    this->solid_colour_shader = ShaderProgram(
        "solid_colour", solid_colour_vertex_shader_source,
        solid_colour_fragment_shader_source);
    this->current_shader = &this->vertex_colour_shader;

    // Initialize the GUI now that the window and GL context exist. This is
    // done *after* every other member is constructed, so the handler can
    // safely reference them.
    this->imgui_handler.init(this);

    // Apply the default frame limit (vsync on).
    this->apply_frame_limit();

    std::cout << "Engine initialized.\n" << std::endl;
}

Engine::~Engine() {
    std::cout << "Quitting...\n" << std::endl;

    // Tear down the GUI *before* destroying the GL context: ImGui releases
    // its font texture, which requires a live GL context.
    this->imgui_handler.shutdown();

    // (The ShaderProgram members are destroyed automatically after the body
    // of this function, in member-declaration order, each deleting its GL
    // program while the context is still alive.)

    if (this->pad != nullptr) {
        SDL_CloseGamepad(this->pad);
        this->pad = nullptr;
    }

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

    // On the first call, learn the driver's real current swap interval
    // instead of assuming one. The driver can start out uncapped even
    // though we want vsync (that assumption is what left startup running
    // uncapped with the checkbox ticked).
    //
    // A query that fails leaves current == -1 (unknown), which is treated
    // as "not vsync" here: the worst case is one redundant
    // SDL_GL_SetSwapInterval call below, which either succeeds (good) or
    // sets frame_limit_set_failed_ (which the GUI reports).
    if (!this->frame_limit_applied) {
        int current = -1;
        SDL_GL_GetSwapInterval(&current);
        this->applied_vsync = (current == 1);
        this->frame_limit_applied = true;
    }

    if (want_vsync == this->applied_vsync) {
        return;
    }
    if (!SDL_GL_SetSwapInterval(want_vsync ? 1 : 0)) {
        std::cerr << "Warning: could not set swap interval to "
                  << (want_vsync ? 1 : 0) << ": " << SDL_GetError() << "\n";
        this->frame_limit_set_failed_ = true;
        return;
    }
    this->applied_vsync = want_vsync;
    this->frame_limit_set_failed_ = false;
}

int32_t Engine::current_swap_interval() const {
    int current = -1;
    if (SDL_GL_GetSwapInterval(&current)) {
        return current;
    }
    return -1;
}

void Engine::handle_gamepad_device(SDL_JoystickID instance_id,
                                   bool added) {
    if (added) {
        this->pad = SDL_OpenGamepad(instance_id);
        if (this->pad != nullptr) {
            std::cout << "Gamepad connected: "
                      << SDL_GetGamepadName(this->pad) << "\n";
        }
    } else {
        if (this->pad != nullptr) {
            SDL_CloseGamepad(this->pad);
            this->pad = nullptr;
            std::cout << "Gamepad disconnected.\n";
        }
    }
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

        case SDL_EVENT_GAMEPAD_ADDED:
            this->handle_gamepad_device(this->event.gdevice.which, true);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            this->handle_gamepad_device(this->event.gdevice.which, false);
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
    double budget = this->imgui_handler.frame_time_budget();
    if (budget > 0.0) {
        std::chrono::steady_clock::time_point target =
            std::chrono::steady_clock::now() +
            std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(budget));
        while (std::chrono::steady_clock::now() < target) {
            std::this_thread::yield();
        }
    }
}
