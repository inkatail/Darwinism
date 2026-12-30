// Shared by the panel's glass and its logo; every stage declares the same block.
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 looked;      // the part of the strip whose mean colour counts: left, top, right, bottom
    vec2 white;       // how much white covers a black desktop and a white one
    vec2 ramp;        // how much the top is brightened over a black desktop and a white one
    vec2 ink;         // the logo's colour as a share of the desktop's, over black and over white
    vec2 inkRamp;     // how much the logo is brightened, over black and over white
    vec2 shine;       // the logo's gloss, over black and over white
    float rampPower;
    float topLine;
    float bottomLine;
    float grey;       // an inactive bar: how grey it turns over a white desktop
    float bezel;      // the light around the logo
    float rows;       // device pixels from top to bottom
    float logoActive; // the logo program's active (1) or inactive (0) branch
};
