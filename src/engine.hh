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

#pragma once

#include "includes.hh"

#include "camera.hh"
#include "imgui_handler.hh"
#include "platform.hh"
#include "polygon.hh"
#include "renderer.hh"

// The orchestrator: owns the Platform (SDL window + GL context), the
// Renderer (GL resources + draw calls), and the scene/tools objects
// (Camera, Polygon, ImGuiHandler), and drives the frame loop by wiring
// them together. It does no GL or SDL work itself. Constructing an Engine
// is still the most crash-prone part of the program (SDL + GL + shader
// compile + ImGui init), which is why the self test constructs one first.
// See ROADMAP.md for the layering plan.
class Engine {
  public:
    // The main-loop flag; the loop (in main.cc) runs until this is set
    // false, which happens on window close, the close-confirmation OK, or
    // the self test finishing.
    bool should_run = true;

    // The demo objects. Declaration order matters for teardown: members
    // are destroyed in reverse order, so the Platform (which owns the GL
    // context) is declared *last* and destroyed last — every GL resource
    // above it is deleted while the context is still alive.
    Platform platform{};
    Renderer renderer{};
    Polygon polygon{};
    Camera camera{};
    ImGuiHandler imgui_handler{};

    // Initializes the Platform and Renderer, wires the event listener and
    // the GUI, and applies the default frame limit. Throws
    // std::runtime_error on any failure (the SDL or GL message is in the
    // error text).
    Engine();

    // Tears everything down: the GUI first (it releases its font texture,
    // which needs a live GL context), then — via member destruction in
    // reverse declaration order — the Renderer's GL objects, then the
    // Platform's context/window/SDL. See the implementation for the exact
    // ordering.
    ~Engine();

    // Engine holds OS and GL resources that must not be shared or copied.
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    // Renders one full frame in the fixed order the frame must happen:
    // input, state, 3D scene, GUI, present, frame limit. Called once per
    // iteration of the main loop. Throws std::runtime_error if the
    // Renderer has no usable shader program.
    void render_one_frame();

  private:
    // (Re)applies the swap interval to match the GUI's frame limit mode.
    // Compares the wanted state against the driver's current state on every
    // call (no cached state — see the implementation for why).
    void apply_frame_limit();

    // The software frame limiter: sleeps/spins until the per-frame budget
    // is reached (see the implementation for the budget-measurement
    // reasoning). No-op when vsync or uncapped.
    void end_frame();
};