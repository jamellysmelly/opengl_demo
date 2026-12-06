#version 430 core
// Textured: samples the bound texture (unit 0) and multiplies it by the
// base colour uniform.
in vec2 vertexUV;
uniform sampler2D texture_unit;
uniform vec3 base_colour;
out vec4 out_color;
void main() {
    out_color = vec4(texture(texture_unit, vertexUV).rgb * base_colour, 1.00f);
}