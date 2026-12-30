#version 440
#extension GL_GOOGLE_include_directive : require
#include "panel-glass.glsl"
// The panel's glass: the desktop under white, brightened towards the top.
// Ported from the window server's bar program (docs/re/RE_SPEC_MenuBar_Glass.md):
// a continuous gain, a 1.5-device-pixel top highlight, and the bottom rows
// showing the desktop through, darkened. It covers what is really below,
// since only the desktop's picture shows through.
layout(location = 0) in vec2 at;
layout(location = 1) in vec3 desk;
layout(location = 0) out vec4 fragColor;
layout(binding = 1) uniform sampler2D desktop;

void main()
{
    float y = at.y * rows;    // device pixels from the top
    float bright = dot(desk, vec3(1.0 / 3.0));
    float cover = mix(white.x, white.y, bright);
    float gain = 1.0 / (1.0 - mix(ramp.x, ramp.y, bright) * pow(1.0 - y / rows, rampPower));
    vec3 below = texture(desktop, at).rgb;
    vec3 color = mix(below, vec3(1.0), cover) * gain;
    color = mix(color, vec3(1.0), clamp(1.5 - y, 0.0, 1.0) * topLine);
    color = mix(color, below * bottomLine, clamp(y - (rows - 1.5), 0.0, 1.0));
    fragColor = vec4(mix(color, vec3(0.5), grey * bright), 1.0) * qt_Opacity;
}
