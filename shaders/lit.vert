#version 430 core
// Lit: directional + ambient lighting. The normal is transformed into eye
// space by the upper-left 3x3 of the model-view matrix (the camera's model
// transform has no scale, so no inverse-transpose is needed); the MVP
// projects the position. Both matrices are uploaded per draw (see
// Renderer::draw()).
layout (location = 0) in vec3 pos;
layout (location = 1) in vec3 normal;
layout (location = 2) in vec3 color;
uniform mat4 MVP;
uniform mat4 model_view;
uniform vec3 light_direction;   // direction the light travels, eye space
uniform vec3 light_colour;
uniform vec3 ambient_colour;
out vec3 vertexColor;
out vec3 eye_normal;
void main() {
    eye_normal = normalize(mat3(model_view) * normal);
    vertexColor = color;
    gl_Position = MVP * vec4(pos, 1.00f);
}