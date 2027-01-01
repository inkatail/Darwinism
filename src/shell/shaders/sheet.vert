#version 440
// A sheet on its way out from under a title bar: it rolls out of a slit
// towards the eye, hangs down and swings flat ("Sheets" in
// docs/re/APPKIT_FACTS.md; SheetMotion.cpp of the programs does the same).

layout(location = 0) in vec4 qt_Vertex;
layout(location = 1) in vec2 qt_MultiTexCoord0;
layout(location = 0) out vec2 qt_TexCoord0;
layout(location = 1) out float shade; // above 0 lighter, below 0 darker
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float slit;        // its width, in points
    float fallen;      // 0 to 1: how much of it is out
    float spread;      // 0 to 1: how far it has become as wide as it is
    float bulge;       // towards the eye at the start, in points
    float eyeDistance; // in points
    vec2 size;         // of the sheet, in points
};

const float HALF_PI = 1.5707963;

float wave(float share)
{
    return 0.5 - 0.5 * cos(share * 4.0 * HALF_PI);
}

void main()
{
    float along = qt_MultiTexCoord0.y * size.y * fallen;
    float depth = bulge * (1.0 - fallen * fallen);
    float roll = depth * HALF_PI;
    float y = along;
    float towards = 0.0;
    shade = 0.0;
    if (depth > 0.0 && along <= roll) {
        y = depth * (1.0 - cos(along / depth));
        towards = depth * sin(along / depth);
        shade = 0.75 * wave(along / roll) * (1.0 - fallen / 2.0);
    } else if (depth > 0.0) {
        y = depth + along - roll;
        towards = depth * cos((along - roll) / size.y * HALF_PI);
        shade = -0.35 * wave((along - roll) / size.y) * (1.0 - fallen);
    }
    float near = eyeDistance / (eyeDistance - towards);
    float missing = (size.x - slit) / 2.0 * (1.0 - spread) * (1.0 - sin(along / size.y * HALF_PI));
    float halfWidth = (size.x / 2.0 - missing) * near;
    qt_TexCoord0 = vec2(qt_MultiTexCoord0.x, 1.0 - fallen + along / size.y);
    gl_Position = qt_Matrix * vec4(size.x / 2.0 + (qt_MultiTexCoord0.x * 2.0 - 1.0) * halfWidth, y * near, 0.0, 1.0);
}
