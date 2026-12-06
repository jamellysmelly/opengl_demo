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

// The platform layer's implementation: SDL init/teardown, window + GL
// context creation, GLAD loading, the GL version check, and the event/
// swap-interval/present primitives. See platform.hh for the contract.

#include "platform.hh"

void Platform::set_event_listener(
    std::function<void(const SDL_Event &)> listener) {
    this->event_listener_ = std::move(listener);
}

Platform::Event Platform::poll_events() {
    bool saw_quit = false;
    bool saw_escape = false;
    // Refresh the mouse state every cycle: zero the accumulators, then let
    // the events below add to them. A zeroed-per-cycle state means a frame
    // that polls nothing simply sees zero motion (no double counting).
    this->mouse_ = MouseState{};
    while (SDL_PollEvent(&this->event)) {
        // Hand every event to the listener first (the engine uses this to
        // feed ImGui's backend, which needs to see input before anything
        // else acts on it).
        if (this->event_listener_) {
            this->event_listener_(this->event);
        }

        switch (this->event.type) {
        case SDL_EVENT_QUIT:
            // Window-manager close (X11 WM_DELETE_WINDOW, Wayland
            // xdg_toplevel.close) also ends up here: with the default
            // SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE hint, SDL posts an
            // SDL_EVENT_QUIT when the last visible window's close is
            // requested (SDL_windowevents.c). Do not add an
            // SDL_EVENT_WINDOW_CLOSE_REQUESTED case as well — the quit could
            // race ~Platform() while SDL is still tearing the window down.
            saw_quit = true;
            break;

        case SDL_EVENT_KEY_DOWN:
            switch (this->event.key.key) {
            case SDLK_ESCAPE:
                saw_escape = true;
                break;
            case SDLK_F11:
                // Fullscreen is a pure platform concern; handle it here so
                // the engine never needs to know F11 exists.
                this->toggle_full_screen();
                break;
            default:
                break;
            }
            break;

        case SDL_EVENT_MOUSE_MOTION:
            // Accumulate the motion for the cycle (the camera's mouse-drag
            // orbit and mouse-look read the total). SDL3's motion event
            // carries the per-event delta in x/y — already raw movement in
            // relative mode, cursor-relative otherwise.
            this->mouse_.motion_x += this->event.motion.xrel;
            this->mouse_.motion_y += this->event.motion.yrel;
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            // Accumulate the wheel ticks for the cycle (the camera's zoom
            // reads the total). Positive y = away from the user.
            this->mouse_.wheel_y += this->event.wheel.y;
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            // Only the left button matters to the engine (the orbit drag);
            // the edges are the press/release within the cycle.
            if (this->event.button.button != SDL_BUTTON_LEFT) {
                break;
            }
            const bool pressed =
                this->event.button.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            this->mouse_.left_held = pressed;
            if (pressed) {
                this->mouse_.left_pressed = true;
            } else {
                this->mouse_.left_released = true;
            }
            break;
        }

        case SDL_EVENT_GAMEPAD_ADDED:
            // The Platform tracks the *first* gamepad (the Input layer's
            // device). SDL posts this event for pads already plugged in at
            // SDL_Init() time too, so a controller connected before launch
            // is picked up here as well. A second pad is ignored (the toy
            // engine has one player slot); the warning keeps the choice
            // visible instead of silent.
            if (this->gamepad_ == nullptr) {
                this->open_gamepad(this->event.gdevice.which);
            } else {
                std::cout << "Info: a second gamepad was ignored (the demo "
                             "plays with the first one)\n";
            }
            break;

        case SDL_EVENT_GAMEPAD_REMOVED:
            // Drop the pad if it is the one being tracked (a different
            // pad's removal is not our business).
            if (this->gamepad_ != nullptr &&
                SDL_GetGamepadID(this->gamepad_) ==
                    this->event.gdevice.which) {
                std::cout << "Info: gamepad disconnected ("
                          << this->gamepad_name_ << ")\n";
                SDL_CloseGamepad(this->gamepad_);
                this->gamepad_ = nullptr;
                this->gamepad_name_.clear();
            }
            break;

        default:
            break;
        }
    }
    // Quit wins over Escape if both arrived in the same cycle: the run is
    // ending either way, and showing the close popup on the way out would
    // be noise.
    if (saw_quit) {
        return Event::Quit;
    }
    return saw_escape ? Event::Escape : Event::None;
}

bool Platform::set_relative_mouse_mode(bool enabled) {
    if (this->window == nullptr) {
        return false;
    }
    if (enabled == this->relative_mouse_mode()) {
        return true; // Already in the requested state.
    }
    if (!SDL_SetWindowRelativeMouseMode(this->window, enabled)) {
        std::cerr << "Warning: could not "
                  << (enabled ? "enable" : "disable")
                  << " relative mouse mode: " << SDL_GetError() << "\n";
        return false;
    }
    return true;
}

bool Platform::relative_mouse_mode() const {
    return this->window != nullptr &&
           SDL_GetWindowRelativeMouseMode(this->window);
}

void Platform::open_gamepad(SDL_JoystickID instance_id) {
    // Open the device by its instance id (the event's payload). A failure
    // (SDL refused the open, e.g. the device vanished mid-event) is a
    // warning, not an error: the gamepad is optional, and the keyboard
    // keeps working.
    SDL_Gamepad *pad = SDL_OpenGamepad(instance_id);
    if (pad == nullptr) {
        std::cerr << "Warning: could not open gamepad: " << SDL_GetError()
                  << "\n";
        return;
    }
    this->gamepad_ = pad;
    // Copy the name now: SDL_GetGamepadName() is only valid while the
    // gamepad is open, and the GUI/console want it later.
    const char *name = SDL_GetGamepadName(pad);
    this->gamepad_name_ = name != nullptr ? name : "gamepad";
    std::cout << "Gamepad connected: " << this->gamepad_name_ << "\n";
}

void Platform::update_window_size() {
    // Query the current drawable size (this is the pixel size, so high-DPI
    // is handled correctly).
    SDL_GetWindowSizeInPixels(this->window, &this->win_w_, &this->win_h_);

    // Point the GL viewport at the drawable. This is the one GL call in the
    // platform layer: the viewport is a property of the window's drawable,
    // so it belongs next to the query that refreshes it (and the Renderer
    // stays free of window-size knowledge). Without it the viewport keeps
    // whatever the driver defaulted to — on high-DPI setups that is the
    // full-resolution framebuffer, not the drawable, and the scene renders
    // squashed.
    glViewport(0, 0, this->win_w_, this->win_h_);
}

bool Platform::set_swap_interval(int interval) {
    if (SDL_GL_SetSwapInterval(interval)) {
        // Clear any stale error from a previous failed attempt: the caller
        // pairs this false/true result with last_swap_interval_error().
        this->swap_interval_error_.clear();
        return true;
    }
    // SDL_GetError() is only guaranteed valid until the next SDL call, so
    // copy the text now (the caller reads it after this returns).
    this->swap_interval_error_ = SDL_GetError();
    return false;
}

int32_t Platform::query_swap_interval() const {
    int current = -1;
    if (SDL_GL_GetSwapInterval(&current)) {
        return current;
    }
    return -1;
}

void Platform::present() {
    // Swap the buffers to present the frame to the screen.
    SDL_GL_SwapWindow(this->window);
}

void Platform::toggle_full_screen() {
    SDL_WindowFlags flags = SDL_GetWindowFlags(this->window);
    bool is_fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    SDL_SetWindowFullscreen(this->window, !is_fullscreen);
}

void Platform::init() {
    std::cout << "Initializing Platform...\n";

    // Initialize SDL (video + audio + gamepad: the window, the GL context,
    // the audio subsystem the Audio layer opens its stream from, and the
    // gamepad subsystem the Platform's own gamepad tracking opens devices
    // through). ImGui's SDL3 backend opens the gamepads it needs for GUI
    // navigation separately (its own open handles; both can hold the same
    // device open at once).
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        throw std::runtime_error(std::string("SDL_Init failed: ") +
                                 SDL_GetError());
    }
    this->sdl_initialised_ = true;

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
                          this->win_w_);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER,
                          this->win_h_);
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
    this->context = SDL_GL_CreateContext(this->window);
    if (this->context == nullptr) {
        throw std::runtime_error(std::string("SDL_GL_CreateContext failed: ") +
                                 SDL_GetError());
    }
    if (!SDL_GL_MakeCurrent(this->window, this->context)) {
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
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    this->opengl_renderer = renderer ? renderer : "unknown";
    this->system_platform = SDL_GetPlatform();

    std::cout << "OpenGL " << this->opengl_version << " on "
              << this->opengl_renderer << " (" << this->system_platform
              << ")\n";
}

Platform::~Platform() {
    std::cout << "Quitting...\n";

    // Tear down in reverse construction order. Every resource is
    // null-checked, so a destructor run after a failed init() (only some
    // of these were created) is safe. The GL context is destroyed before
    // the window because the context belongs to the window.
    if (this->gamepad_ != nullptr) {
        SDL_CloseGamepad(this->gamepad_);
        this->gamepad_ = nullptr;
    }
    if (this->context != nullptr) {
        SDL_GL_DestroyContext(this->context);
        this->context = nullptr;
    }
    if (this->window != nullptr) {
        SDL_DestroyWindow(this->window);
        this->window = nullptr;
    }
    if (this->sdl_initialised_) {
        SDL_Quit();
        this->sdl_initialised_ = false;
    }
}