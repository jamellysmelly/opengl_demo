#version 430 core
// Per-vertex colour: passes the colour attribute through to the fragment
// shader, along with the UV (every mode is texture-aware — the fragment
// shader multiplies by the entity's texture). The MVP matrix is uploaded
// per draw (see Renderer::draw_scene()). Attribute locations match the
// vertex layout in polygon.hh: 0 = position, 1 = normal (unused here),
// 2 = colour, 3 = UV.
layout (location = 0) in vec3 pos;
layout (location = 2) in vec3 color;
layout (location = 3) in vec2 uv;
uniform mat4 MVP;
out vec3 vertexColor;
out vec2 vertexUV;
void main() {
    vertexColor = color;
    vertexUV = uv;
    gl_Position = MVP * vec4(pos, 1.00f);
}