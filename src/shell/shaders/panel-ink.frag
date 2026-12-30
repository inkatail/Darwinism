#version 440
// A one-colour picture engraved in the panel: its shape in `ink`, and light
// that falls half a point and a whole point below it.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 ink;       // premultiplied
    vec2 emboss;    // how strong the light is half a point down, and a point down
    float point;    // one point, as a share of the height
};
layout(binding = 1) uniform sampler2D source;

float shape(float down)
{
    vec2 from = vec2(qt_TexCoord0.x, qt_TexCoord0.y - down * point);
    return from.y < 0.0 ? 0.0 : texture(source, from).a;
}

void main()
{
    float light = 1.0 - (1.0 - emboss.x * shape(0.5)) * (1.0 - emboss.y * shape(1.0));
    vec4 front = ink * shape(0.0);
    fragColor = (front + vec4(light) * (1.0 - front.a)) * qt_Opacity;
}
