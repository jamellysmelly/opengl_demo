#version 430 core
// Per-vertex colour: passes the colour attribute through to the fragment
// shader. The MVP matrix is uploaded per draw (see Renderer::draw()).
layout (location = 0) in vec3 pos;
layout (location = 1) in vec3 color;
uniform mat4 MVP;
out vec3 vertexColor;
void main() {
    vertexColor = color;
    gl_Position = MVP * vec4(pos, 1.00f);
}