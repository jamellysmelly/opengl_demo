#version 430 core
// Sky: a full-screen triangle covering the viewport, drawn before the scene.
// The vertices come from a buffer uploaded once (three clip-space positions
// spanning the whole screen, each with the screen-Y the fragment shader
// blends with); no matrices are involved — the sky is in screen space, so the
// camera never moves it. Drawn with depth testing *off* and at the far plane
// (z = -1.0 in clip space), so the scene always covers it.
layout(location = 0) in vec2 in_position;
layout(location = 1) in float in_screen_y;
out float screen_y;

void main() {
    screen_y = in_screen_y;
    gl_Position = vec4(in_position, -1.0, 1.0);
}