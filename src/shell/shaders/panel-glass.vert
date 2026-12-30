#version 440
#extension GL_GOOGLE_include_directive : require
#include "panel-glass.glsl"
layout(location = 0) in vec4 qt_Vertex;
layout(location = 1) in vec2 qt_MultiTexCoord0;
layout(location = 0) out vec2 at;
layout(location = 1) out vec3 desk;
layout(binding = 1) uniform sampler2D desktop;

// The mean colour of the desktop behind the panel, taken once per corner.
void main()
{
    const int across = 64;
    const int down = 4;
    vec3 sum = vec3(0.0);
    for (int x = 0; x < across; x++) {
        for (int y = 0; y < down; y++) {
            vec2 part = (vec2(x, y) + 0.5) / vec2(across, down);
            sum += textureLod(desktop, mix(looked.xy, looked.zw, part), 0.0).rgb;
        }
    }
    desk = sum / float(across * down);
    at = qt_MultiTexCoord0;
    gl_Position = qt_Matrix * qt_Vertex;
}
