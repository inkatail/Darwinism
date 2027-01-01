#version 440
// A picture sucked into a small rectangle: every point moves towards its place
// in it, all by the same distance, so what is near arrives first.

layout(location = 0) in vec4 qt_Vertex;
layout(location = 1) in vec2 qt_MultiTexCoord0;
layout(location = 0) out vec2 qt_TexCoord0;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float travel; // how far, in points
    vec2 size;    // of the picture, in points
    vec4 hole;    // the rectangle: left, top, right, bottom
};

void main()
{
    qt_TexCoord0 = qt_MultiTexCoord0;
    vec2 from = qt_MultiTexCoord0 * size;
    vec2 way = mix(hole.xy, hole.zw, qt_MultiTexCoord0) - from;
    float far = length(way);
    vec2 at = far > 0.0 ? from + way * min(1.0, travel / far) : from;
    gl_Position = qt_Matrix * vec4(at, 0.0, 1.0);
}
