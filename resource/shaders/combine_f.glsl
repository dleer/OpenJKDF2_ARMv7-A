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
uniform float param2;    // > 0.5: glow buffer not written (K1 diagnostic)
uniform float param3;    // gamma
uniform vec4 clearColor; // window clear color
// Added (K1): HDR and bloom. x > 0.5: highlight tone curve; y: bloom strength
// (0 = no bloom); z: curve knee (identity below it).
uniform sampler2D tex3;  // bloom (half resolution, R11G11B10F)
uniform vec4 k1Hdr;
in vec4 f_color;
in vec2 f_uv;
in vec3 f_coord;
out vec4 fragColor;

// 4x4 ordered (Bayer) threshold computed arithmetically: a constant-array
// lookup per pixel cost ~2 ms on the Tegra K1, this is a few ALU ops.
float bayer2(vec2 a)
{
    a = floor(a);
    return fract(dot(a, vec2(0.5, a.y * 0.75)));
}

float orderedDither(vec2 fragCoord)
{
    float t = bayer2(0.5 * fragCoord) * 0.25 + bayer2(fragCoord); // 0 .. 15/16
    return t + (0.5 / 16.0) - 0.5;                                // -0.47 .. +0.47
}

// Highlight-only tone curve: identity up to the knee, then a smooth shoulder
// that approaches 1.0. Applied to the brightest channel and scaled, so hue and
// saturation are kept instead of bright colors washing out to white.
vec3 k1Shoulder(vec3 c, float knee)
{
    float m = max(c.r, max(c.g, c.b));
    if (m <= knee) return c;
    float w = 1.0 - knee;
    float m2 = knee + w * (1.0 - exp(-(m - knee) / w));
    return c * (m2 / m);
}

void main(void)
{
    vec4 sceneColor = texture(tex, f_uv);
    vec4 emissive = texture(tex2, f_uv);
    vec3 invGamma = vec3(1.0 / param3);

    if (k1Hdr.x > 0.5 || k1Hdr.y > 0.0)
    {
        // Added (K1): sum in linear light, add bloom, compress highlights, then gamma
        float a1 = clamp(sceneColor.a, 0.0, 1.0);
        vec3 lin = max(sceneColor.rgb, vec3(0.0)) * a1 + clearColor.rgb * (1.0 - a1);
        float a2 = clamp(emissive.a, 0.0, 1.0);
        vec3 glow = max(emissive.rgb, vec3(0.0));
        if (param2 > 0.5) { glow = vec3(0.0); a2 = 1.0; }
        lin = (lin + glow) * a2;
        if (k1Hdr.y > 0.0)
            lin += texture(tex3, f_uv).rgb * k1Hdr.y;
        if (k1Hdr.x > 0.5)
            lin = k1Shoulder(lin, k1Hdr.z);
        vec3 outc = clamp(pow(clamp(lin, 0.0, 1.0), invGamma), 0.0, 1.0);
        if (param1 > 0.5)
            outc = clamp(outc + orderedDither(gl_FragCoord.xy) / 255.0, 0.0, 1.0);
        fragColor = vec4(outc, 1.0);
        return;
    }

    // pass 1
    vec3 src1 = clamp(pow(max(sceneColor.rgb, vec3(0.0)), invGamma), 0.0, 1.0);
    float a1 = clamp(sceneColor.a, 0.0, 1.0);
    vec3 dst1 = clamp(src1 * a1 + clearColor.rgb * (1.0 - a1), 0.0, 1.0);
    float dst1a = clamp(a1 * a1 + clearColor.a * (1.0 - a1), 0.0, 1.0);

    // pass 2
    vec3 src2 = clamp(pow(max(emissive.rgb, vec3(0.0)), invGamma), 0.0, 1.0);
    float a2 = clamp(emissive.a, 0.0, 1.0);
    if (param2 > 0.5) { src2 = vec3(0.0); a2 = 1.0; } // glow pass skipped
    vec4 result;
    result.rgb = clamp(src2 * a2 + dst1 * a2, 0.0, 1.0);
    result.a = clamp(a2 * a2 + dst1a * a2, 0.0, 1.0);

    if (param1 > 0.5)
        result.rgb = clamp(result.rgb + orderedDither(gl_FragCoord.xy) / 255.0, 0.0, 1.0);

    fragColor = result;
}
