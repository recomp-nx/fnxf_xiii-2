#version 460
// fnxf_xiii_2-dk ubo=0x20 ssbo=0x0 tex=1
#extension GL_ARB_bindless_texture : require
#define dkh(t, s) uvec2(uint(t) | (uint(s) << 20u), 0u)

// fnxf_xiii_2 (2026-11-26, fnxf_xiii_2_edram_stencil): one bit of a depth target's stencil from the colour target the
// game drew over the same EDRAM (render/draw.cpp EdramStencilFromColourLocked). On the 360 a D24S8 word keeps its
// stencil in the low byte, which a k_8_8_8_8 colour word holds its red in: the stencil reads the red as 0-255. Drawn
// once per bit (param0) with that bit's stencil write mask and REPLACE 0xFF: a pixel whose red lacks the bit is
// discarded (the stencil was cleared to 0 before the first pass).

layout(std140, binding = 5) uniform type_ConstantBuffer_UtilityPush
{
    vec2 scale;
    vec2 translate;
    uint textureIndex;
    uint samplerIndex;
    float param0;
    float param1;
} g_Push;

void main()
{
    uint _8 = g_Push.textureIndex;
    vec4 _9 = texelFetch(sampler2D(uvec2(uint(_8), 0u)), ivec2(gl_FragCoord.xy), 0);
    uint _10 = uint(clamp(_9.x, 0.0, 1.0) * 255.0 + 0.5);
    // fnxf_xiii_2_diag_edram_stencil_value 256 (param1): every bit written, whatever the colour (a test of the passes).
    if (g_Push.param1 != 0.0)
    {
        _10 = 255u;
    }
    if ((_10 & (1u << uint(g_Push.param0))) == 0u)
    {
        discard;
    }
}
