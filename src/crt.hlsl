// "crt": looks like a CRT monitor. Per scanline a Gaussian beam, wider for
// bright lines; slightly sharper than bilinear along the line; an aperture
// grille of RGB stripes, one screen pixel each. Blended in linear light
// (gamma 2). Compiled for ps_2_0 by build.bat (fxc), used by d3d.c.

sampler2D s : register(s0);     // the stage, bilinear, clamped
float4 size : register(c0);     // 1/w, 1/h, w, h of the stage
float4 dest : register(c1);     // width, height of the picture on screen

float3 Lin(float2 t)
{
    float3 c = tex2D(s, t).rgb;
    return c * c;
}

// beam intensity at distance d (in lines) from its centre
float3 Beam(float d, float3 rgb)
{
    float3 x = d / (0.28 + 0.2 * rgb);
    return exp2(-0.7213 * x * x);   // 0.7213 = 1/(2 ln 2): exp2(-0.7213 x^2) = exp(-x^2/2)
}

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float2 p = uv * size.zw;
    float2 c = floor(p - 0.5) + 0.5;
    float2 f = p - c;

    // along the line: bilinear, with a steeper ramp between the texels
    float x = (c.x + saturate((f.x - 0.5) * 1.5 + 0.5)) * size.x;

    // the two nearest scanlines
    float3 a = Lin(float2(x, c.y * size.y));
    float3 b = Lin(float2(x, (c.y + 1.0) * size.y));
    float3 col = a * Beam(f.y, a) + b * Beam(1.0 - f.y, b);

    // aperture grille, brightened to make up for it
    float m = frac(uv.x * dest.x / 3.0);
    float r = 1.0 - step(0.3333, m), bl = step(0.6667, m);
    col *= (0.75 + 0.25 * float3(r, 1.0 - r - bl, bl)) * 1.45;
    return float4(sqrt(col), 1.0);
}
