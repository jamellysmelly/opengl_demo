#version 430 core
// Per-vertex colour: outputs the interpolated vertex colour opaque.
in vec3 vertexColor;
out vec4 out_color;
void main() {
    out_color = vec4(vertexColor, 1.00f);
}