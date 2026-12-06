#version 430 core
// Lit: per-fragment Lambert. diffuse = max(dot(N, -L), 0), where L is the
// light's travel direction; the result is the entity's texture times the
// vertex colour times the sum of the diffuse and ambient light colours,
// clamped to 1. (Every mode is texture-aware; the mode picks the colour
// source the texture is multiplied by.)
in vec3 vertexColor;
in vec3 eye_normal;
in vec2 vertexUV;
uniform sampler2D texture_unit;
uniform vec3 light_direction;
uniform vec3 light_colour;
uniform vec3 ambient_colour;
out vec4 out_color;
void main() {
    float diffuse = max(dot(normalize(eye_normal), -light_direction), 0.0);
    vec3 tex = texture(texture_unit, vertexUV).rgb;
    vec3 lit = tex * vertexColor * (light_colour * diffuse + ambient_colour);
    out_color = vec4(clamp(lit, 0.0, 1.0), 1.00f);
}