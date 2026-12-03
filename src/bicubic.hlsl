// "smooth": Catmull-Rom bicubic scaling in 9 bilinear taps.
// Compiled for ps_2_0 by build.bat (fxc), used by render.c.

sampler2D s : register(s0);     // the stage, bilinear, clamped
float4 size : register(c0);     // 1/w, 1/h, w, h of the stage

float4 main(float2 uv : TEXCOORD0) : COLOR0
{
    float2 p = uv * size.zw;
    float2 c = floor(p - 0.5) + 0.5;    // nearest texel centre to the left/top
    float2 f = p - c;

    // Catmull-Rom weights of the texels at c-1, c, c+1, c+2
    float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    float2 w3 = f * f * (-0.5 + 0.5 * f);

    // the middle two taps as one bilinear tap between them
    float2 w12 = w1 + w2;
    float2 t0 = (c - 1.0) * size.xy;
    float2 t3 = (c + 2.0) * size.xy;
    float2 t12 = (c + w2 / w12) * size.xy;

    float4 r = tex2D(s, float2(t0.x, t0.y)) * w0.x * w0.y;
    r += tex2D(s, float2(t12.x, t0.y)) * w12.x * w0.y;
    r += tex2D(s, float2(t3.x, t0.y)) * w3.x * w0.y;
    r += tex2D(s, float2(t0.x, t12.y)) * w0.x * w12.y;
    r += tex2D(s, float2(t12.x, t12.y)) * w12.x * w12.y;
    r += tex2D(s, float2(t3.x, t12.y)) * w3.x * w12.y;
    r += tex2D(s, float2(t0.x, t3.y)) * w0.x * w3.y;
    r += tex2D(s, float2(t12.x, t3.y)) * w12.x * w3.y;
    r += tex2D(s, float2(t3.x, t3.y)) * w3.x * w3.y;
    return r;
}
