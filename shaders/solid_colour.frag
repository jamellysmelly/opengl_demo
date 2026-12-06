#version 430 core
// Solid colour: outputs the uniform colour opaque.
in vec3 color;
out vec4 out_color;
void main() {
    out_color = vec4(color, 1.00f);
}