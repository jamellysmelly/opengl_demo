#version 430 core
// Solid colour: one uniform colour for the whole mesh, passed through to
// the fragment shader. The MVP matrix is uploaded per draw (see
// Renderer::draw()).
layout (location = 0) in vec3 pos;
uniform mat4 MVP;
uniform vec3 solid_colour;
out vec3 color;
void main() {
    color = solid_colour;
    gl_Position = MVP * vec4(pos, 1.00f);
}