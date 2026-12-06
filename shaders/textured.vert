#version 430 core
// Textured: samples a texture at the vertex UV and modulates it by a base
// colour uniform (unlit — the lit shader is the lighting path; mixing the
// two is a later decision). This is the mode the other three share their
// texture-awareness with: every fragment shader multiplies its colour
// source by the entity's texture. The MVP matrix is uploaded per draw (see
// Renderer::draw_scene()). Attribute locations match polygon.hh: 0 =
// position, 3 = UV.
layout (location = 0) in vec3 pos;
layout (location = 3) in vec2 uv;
uniform mat4 MVP;
out vec2 vertexUV;
void main() {
    vertexUV = uv;
    gl_Position = MVP * vec4(pos, 1.00f);
}