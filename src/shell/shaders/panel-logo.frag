#version 440
#extension GL_GOOGLE_include_directive : require
#include "panel-glass.glsl"
// The logo as part of the panel's glass: its ink is the desktop's own colour
// behind it, darkened. Ported operation-for-operation from the window
// server's two fragment programs, active and inactive
// (docs/re/RE_SPEC_MenuBar_Glass.md). The mask is two pictures side by side:
// gloss, shade and the light around it (red, green, blue), then the logo's
// coverage.
layout(location = 0) in vec2 at;
layout(location = 1) in vec3 desk;
layout(location = 0) out vec4 fragColor;
layout(binding = 2) uniform sampler2D mask;

void main()
{
    vec3 parts = texture(mask, vec2(at.x * 0.5, at.y)).rgb;
    float cover = texture(mask, vec2(at.x * 0.5 + 0.5, at.y)).r;
    // One desktop colour for the whole logo, as the original's single texel.
    vec3 b = desk;
    float l = dot(b, vec3(1.0 / 3.0));
    b *= mix(ink.x, ink.y, l);
    if (logoActive < 0.5) {
        // The inactive program clamps here, and has neither the shine nor
        // the shade multiply below.
        b = clamp(b, vec3(0.06), vec3(1.0));
    }
    // at.y plays the original's yp: 0 at the logo's top, 1 at its bottom.
    float ramp = mix(inkRamp.x, inkRamp.y, l) * (0.42 * at.y + 0.59);
    b *= 1.0 / (1.0 - ramp);
    if (logoActive >= 0.5) {
        b += parts.r * mix(shine.x, shine.y, l);
        b *= parts.g;
    }
    b *= cover;
    float rim = parts.b * bezel * (1.0 - cover);
    fragColor = vec4(b + rim, cover + rim) * qt_Opacity;
}
