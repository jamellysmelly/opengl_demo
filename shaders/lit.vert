#version 430 core
// Lit: directional + ambient lighting. The normal is transformed into eye
// space by the normal matrix (the inverse-transpose of the model-view's
// upper-left 3x3 — correct for any transform, scale included; see
// Renderer::draw_scene()); the MVP projects the position. Both matrices are
// uploaded per draw. The UV passes through (every mode is texture-aware —
// the fragment shader multiplies by the entity's texture).
layout (location = 0) in vec3 pos;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec3 color;
layout (location = 3) in vec2 uv;
uniform mat4 MVP;
uniform mat3 normal_matrix;
uniform vec3 light_direction;   // direction the light travels, eye space
uniform vec3 light_colour;
uniform vec3 ambient_colour;
out vec3 vertexColor;
out vec3 eye_normal;
out vec2 vertexUV;
void main() {
    eye_normal = normal_matrix * normal;
    vertexColor = color;
    vertexUV = uv;
    gl_Position = MVP * vec4(pos, 1.00f);
}