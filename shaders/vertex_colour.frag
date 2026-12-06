#version 430 core
// Per-vertex colour: the interpolated vertex colour times the entity's
// texture (every mode is texture-aware; the mode picks the colour source).
in vec3 vertexColor;
in vec2 vertexUV;
uniform sampler2D texture_unit;
out vec4 out_color;
void main() {
    vec3 tex = texture(texture_unit, vertexUV).rgb;
    out_color = vec4(tex * vertexColor, 1.00f);
}