// Added (K1): cheap bloom for the Tegra K1 ("dual filter" / dual Kawase).
//
// A short chain of R11G11B10F textures at 1/2, 1/4 ... 1/32 resolution:
//   mode 0  prefilter: scene + glow at full res -> 1/2 res, 4 bilinear taps
//           (a 4x4 box), keeping all of the glow and the part of the scene
//           above the threshold (soft knee)
//   mode 1  downsample: 5 bilinear taps (centre x4 + 4 diagonals) / 8
//   mode 2  upsample:   8 bilinear taps (tent) of the coarser level + this
//           level's downsample (tex2), into a separate texture (no blending)
// About 13 fetches per output pixel at half resolution and below, instead of
// the original's 48-tap blurs at full resolution.
uniform sampler2D tex;   // source level (mode 0: scene color)
uniform sampler2D tex2;  // mode 0: glow buffer; mode 2: this level's downsample
uniform vec2 iResolution;
uniform float param1;    // mode
uniform float param2;    // mode 0: threshold
uniform float param3;    // mode 0: soft knee width
in vec4 f_color;
in vec2 f_uv;
in vec3 f_coord;
out vec4 fragColor;

vec3 brightPart(vec3 c)
{
    float br = max(c.r, max(c.g, c.b));
    float knee = max(param3, 1e-4);
    float soft = clamp(br - param2 + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    float contrib = max(soft, br - param2) / max(br, 1e-4);
    return c * contrib;
}

void main(void)
{
    vec2 texel = 1.0 / vec2(textureSize(tex, 0));
    vec3 c;
    if (param1 < 0.5)
    {
        // Glow: 4 bilinear taps (4x4 box). Scene: one bilinear tap (2x2 box) is
        // enough for its bright part, and halves the full-resolution reads.
        vec3 g = vec3(0.0);
        g += texture(tex2, f_uv + texel * vec2(-1.0, -1.0)).rgb;
        g += texture(tex2, f_uv + texel * vec2( 1.0, -1.0)).rgb;
        g += texture(tex2, f_uv + texel * vec2(-1.0,  1.0)).rgb;
        g += texture(tex2, f_uv + texel * vec2( 1.0,  1.0)).rgb;
        c = g * 0.25 + brightPart(texture(tex, f_uv).rgb);
    }
    else if (param1 < 1.5)
    {
        c = texture(tex, f_uv).rgb * 4.0;
        c += texture(tex, f_uv + texel * vec2(-1.0, -1.0)).rgb;
        c += texture(tex, f_uv + texel * vec2( 1.0, -1.0)).rgb;
        c += texture(tex, f_uv + texel * vec2(-1.0,  1.0)).rgb;
        c += texture(tex, f_uv + texel * vec2( 1.0,  1.0)).rgb;
        c *= 0.125;
    }
    else
    {
        c  = texture(tex, f_uv + texel * vec2(-2.0,  0.0)).rgb;
        c += texture(tex, f_uv + texel * vec2( 2.0,  0.0)).rgb;
        c += texture(tex, f_uv + texel * vec2( 0.0, -2.0)).rgb;
        c += texture(tex, f_uv + texel * vec2( 0.0,  2.0)).rgb;
        c += texture(tex, f_uv + texel * vec2(-1.0, -1.0)).rgb * 2.0;
        c += texture(tex, f_uv + texel * vec2( 1.0, -1.0)).rgb * 2.0;
        c += texture(tex, f_uv + texel * vec2(-1.0,  1.0)).rgb * 2.0;
        c += texture(tex, f_uv + texel * vec2( 1.0,  1.0)).rgb * 2.0;
        c *= (1.0 / 12.0);
        c += texture(tex2, f_uv).rgb; // this level's downsample
    }
    fragColor = vec4(max(c, vec3(0.0)), 1.0);
}
