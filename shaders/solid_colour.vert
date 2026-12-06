#version 430 core
// Solid colour: one uniform colour for the whole mesh, times the entity's
// texture (every mode is texture-aware — see the fragment shader), passed
// through to it. The MVP matrix is uploaded per draw (see
// Renderer::draw_scene()).
layout (location = 0) in vec3 pos;
uniform mat4 MVP;
uniform vec3 solid_colour;
out vec3 color;
out vec2 vertexUV;
layout (location = 3) in vec2 uv;
void main() {
    color = solid_colour;
    vertexUV = uv;
    gl_Position = MVP * vec4(pos, 1.00f);
}