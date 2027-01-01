#version 440
// See sheet.vert.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 1) in float shade;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float slit;
    float fallen;
    float spread;
    float bulge;
    float eyeDistance;
    vec2 size;
};
layout(binding = 1) uniform sampler2D source;

void main()
{
    vec4 color = texture(source, qt_TexCoord0);
    color.rgb = mix(color.rgb, vec3(shade > 0.0 ? color.a : 0.0), abs(shade));
    fragColor = color * qt_Opacity;
}
