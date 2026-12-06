#version 430 core
// Solid colour: the uniform colour times the entity's texture. Every shader
// mode is texture-aware (the floor's grid reads in all of them); the mode
// decides the *colour source* the texture is multiplied by, and here that
// is the one uniform colour.
in vec3 color;
in vec2 vertexUV;
uniform sampler2D texture_unit;
out vec4 out_color;
void main() {
    vec3 tex = texture(texture_unit, vertexUV).rgb;
    out_color = vec4(tex * color, 1.00f);
}