#version 430 core
// Sky: a vertical gradient from the horizon colour at the bottom of the
// screen to the zenith colour at the top. The horizon colour is the GUI's
// background colour; the zenith is a fixed deep blue. The blend is
// smoothstepped so the horizon band is soft rather than a hard line.
in float screen_y;
uniform vec3 horizon_colour;
uniform vec3 zenith_colour;
out vec4 out_color;
void main() {
    float t = smoothstep(-1.0, 1.0, screen_y);
    vec3 sky = mix(horizon_colour, zenith_colour, t);
    out_color = vec4(sky, 1.00f);
}