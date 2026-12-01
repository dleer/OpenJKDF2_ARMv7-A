// Added: single-pass scene combine (Tegra K1 render work, build 1).
//
// Reproduces, in one pass and at full shader precision, the two blended
// texfbo passes std3D_DrawSceneFbo draws when bloom and SSAO are off:
//   pass 1: scene color, blend SRC_ALPHA / ONE_MINUS_SRC_ALPHA over the window
//           (which was just cleared to clearColor)
//   pass 2: emissive,    blend SRC_ALPHA / SRC_ALPHA
// texfbo output = clamp(pow(sample.rgb, 1/gamma)), alpha = sample.a.
// Optionally adds a 4x4 ordered (Bayer) dither of +-0.5 of an 8-bit step after
// gamma, to break up banding in dark gradients without random noise.
uniform sampler2D tex;   // scene color (RGBA8 or RGB10_A2)
uniform sampler2D tex2;  // emissive (RGBA16F)
uniform vec2 iResolution;
uniform float param1;    // > 0.5: dither
uniform float param2;    // unused
uniform float param3;    // gamma
uniform vec4 clearColor; // window clear color
in vec4 f_color;
in vec2 f_uv;
in vec3 f_coord;
out vec4 fragColor;

const float bayer4x4[16] = float[16](
     0.0,  8.0,  2.0, 10.0,
    12.0,  4.0, 14.0,  6.0,
     3.0, 11.0,  1.0,  9.0,
    15.0,  7.0, 13.0,  5.0);

float orderedDither(vec2 fragCoord)
{
    ivec2 p = ivec2(mod(floor(fragCoord), 4.0));
    return (bayer4x4[p.y * 4 + p.x] + 0.5) / 16.0 - 0.5; // -0.47 .. +0.47
}

void main(void)
{
    vec4 sceneColor = texture(tex, f_uv);
    vec4 emissive = texture(tex2, f_uv);
    vec3 invGamma = vec3(1.0 / param3);

    // pass 1
    vec3 src1 = clamp(pow(max(sceneColor.rgb, vec3(0.0)), invGamma), 0.0, 1.0);
    float a1 = clamp(sceneColor.a, 0.0, 1.0);
    vec3 dst1 = clamp(src1 * a1 + clearColor.rgb * (1.0 - a1), 0.0, 1.0);
    float dst1a = clamp(a1 * a1 + clearColor.a * (1.0 - a1), 0.0, 1.0);

    // pass 2
    vec3 src2 = clamp(pow(max(emissive.rgb, vec3(0.0)), invGamma), 0.0, 1.0);
    float a2 = clamp(emissive.a, 0.0, 1.0);
    vec4 result;
    result.rgb = clamp(src2 * a2 + dst1 * a2, 0.0, 1.0);
    result.a = clamp(a2 * a2 + dst1a * a2, 0.0, 1.0);

    if (param1 > 0.5)
        result.rgb = clamp(result.rgb + orderedDither(gl_FragCoord.xy) / 255.0, 0.0, 1.0);

    fragColor = result;
}
