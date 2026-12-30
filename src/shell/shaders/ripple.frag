#version 440
// Rings of water running outwards from a rectangle's edge. They bend what is
// under them; within the rectangle nothing moves.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;      // of the picture, in points
    vec4 shape;     // the rectangle: left, top, right, bottom
    float corner;   // its corners' radius
    float phase;    // how far the outermost ring has come
    float reach;    // how far from the edge rings are drawn at all
    float strength; // the most a point is moved
};
layout(binding = 1) uniform sampler2D source;

float outside(vec2 at)
{
    vec2 middle = (shape.xy + shape.zw) / 2.0;
    vec2 half_ = (shape.zw - shape.xy) / 2.0 - corner;
    vec2 away = abs(at - middle) - half_;
    return length(max(away, 0.0)) + min(max(away.x, away.y), 0.0) - corner;
}

void main()
{
    vec2 at = qt_TexCoord0 * size;
    float away = outside(at);
    vec2 bent = at;
    float light = 0.0;
    if (away > 0.0 && away < reach) {
        vec2 out_ = normalize(vec2(outside(at + vec2(1.0, 0.0)) - outside(at - vec2(1.0, 0.0)),
                                   outside(at + vec2(0.0, 1.0)) - outside(at - vec2(0.0, 1.0))) + 1e-5);
        float behind = phase - away;
        // The front rises over 30 points; the rings after it die down.
        float swell = smoothstep(0.0, 30.0, behind) * exp(-max(behind, 0.0) / 110.0);
        float fade = 1.0 - smoothstep(reach * 0.55, reach, away);
        float wave = sin(behind * 0.17) * swell * fade;
        // Less by the edge, so that the rectangle itself isn't drawn out.
        bent = at + out_ * wave * strength * smoothstep(0.0, 2.0 * strength, away);
        light = wave * 0.10 * dot(out_, normalize(vec2(-0.5, -1.0)));
    }
    vec4 colour = texture(source, clamp(bent / size, 0.0, 1.0));
    colour.rgb = clamp(colour.rgb + light * colour.a, 0.0, colour.a);
    fragColor = colour * qt_Opacity;
}
