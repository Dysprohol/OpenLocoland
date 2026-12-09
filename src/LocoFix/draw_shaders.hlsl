// The shaders of LocoFixDraw, our own drawing layer (draw_d3d11.cpp), shader model 4.0 (Direct3D 11 at feature level 10.0).
// tools/build_locofix.py compiles every entry point listed below with fxc of the Windows SDK into a header of
// bytes (draw_shaders_<entry>.h in the build folder), so the game needs no shader compiler at run time.
//
// entry: vs_draw vs_4_0
// entry: ps_draw ps_4_0
// entry: vs_quad vs_4_0
// entry: ps_copy ps_4_0
// entry: ps_copy_key ps_4_0
// entry: ps_copy_cut ps_4_0
// entry: ps_depth ps_4_0
// entry: ps_write_back ps_4_0
// entry: ps_fill ps_4_0
// entry: ps_read16 ps_4_0
// entry: ps_fill_depth ps_4_0

// ---- Direct3D 7's pre-transformed vertices with its fixed-function stage 0 ----

cbuffer Draw : register(b0) {
    float2 g_scale;        // 2 / the target's width, -2 / its height
    float g_texture;       // 1: stage 0 has a texture
    float g_specular;      // 1: SPECULARENABLE, the specular colour added
    int4 g_colour_op[4];   // stages 0-3: COLOROP, COLORARG1, COLORARG2, -
    int4 g_alpha_op[4];    // stages 0-3: ALPHAOP, ALPHAARG1, ALPHAARG2, -
    float4 g_factor;       // TEXTUREFACTOR
    float4 g_fog_colour;   // FOGCOLOR, and in w: 1 for FOGENABLE
    int4 g_alpha_test;     // ALPHATESTENABLE, ALPHAFUNC, ALPHAREF (0..255), -
};

Texture2D g_tex0 : register(t0);
SamplerState g_sampler0 : register(s0);

struct DrawIn {
    float4 pos : POSITION;        // x, y in pixels, z, rhw
    float4 diffuse : COLOR0;      // D3DCOLOR read as bytes b, g, r, a
    float4 specular : COLOR1;
    float2 uv : TEXCOORD0;
};
struct DrawOut {
    float4 pos : SV_Position;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float2 uv : TEXCOORD0;
};

DrawOut vs_draw(DrawIn v) {
    DrawOut o;
    // Direct3D 7 has the centre of a pixel at whole coordinates, Direct3D 10 and later half a pixel further
    const float w = v.pos.w != 0 ? 1.0 / v.pos.w : 1.0;
    const float x = (v.pos.x + 0.5) * g_scale.x - 1.0;
    const float y = (v.pos.y + 0.5) * g_scale.y + 1.0;
    o.pos = float4(x * w, y * w, v.pos.z * w, w);
    o.diffuse = v.diffuse.zyxw;
    o.specular = v.specular.zyxw;
    o.uv = v.uv;
    return o;
}

float4 argument(int a, float4 diffuse, float4 current, float4 tex, float4 specular) {
    float4 r;
    const int which = a & 0xF;
    if (which == 0) r = diffuse;           // D3DTA_DIFFUSE
    else if (which == 1) r = current;      // D3DTA_CURRENT
    else if (which == 2) r = tex;          // D3DTA_TEXTURE
    else if (which == 3) r = g_factor;     // D3DTA_TFACTOR
    else r = specular;                     // D3DTA_SPECULAR
    if (a & 0x10) r = 1.0 - r;             // D3DTA_COMPLEMENT
    if (a & 0x20) r = r.wwww;              // D3DTA_ALPHAREPLICATE
    return r;
}

float4 operation(int op, float4 a1, float4 a2, float4 diffuse, float4 tex, float4 current) {
    if (op == 2) return a1;                                   // SELECTARG1
    if (op == 3) return a2;                                   // SELECTARG2
    if (op == 4) return a1 * a2;                              // MODULATE
    if (op == 5) return saturate(a1 * a2 * 2);                // MODULATE2X
    if (op == 6) return saturate(a1 * a2 * 4);                // MODULATE4X
    if (op == 7) return saturate(a1 + a2);                    // ADD
    if (op == 8) return saturate(a1 + a2 - 0.5);              // ADDSIGNED
    if (op == 10) return saturate(a1 - a2);                   // SUBTRACT
    if (op == 11) return saturate(a1 + a2 - a1 * a2);         // ADDSMOOTH
    if (op == 12) return lerp(a2, a1, diffuse.a);             // BLENDDIFFUSEALPHA
    if (op == 13) return lerp(a2, a1, tex.a);                 // BLENDTEXTUREALPHA
    if (op == 14) return lerp(a2, a1, g_factor.a);            // BLENDFACTORALPHA
    if (op == 16) return lerp(a2, a1, current.a);             // BLENDCURRENTALPHA
    return current;                                           // DISABLE and the rest
}

float4 ps_draw(DrawOut i) : SV_Target {
    // a stage without a texture samples white, so MODULATE leaves the diffuse colour; only stage 0 has one here
    const float4 tex = g_texture > 0.5 ? g_tex0.Sample(g_sampler0, i.uv) : float4(1, 1, 1, 1);
    const float4 white = float4(1, 1, 1, 1);
    float4 c = i.diffuse;   // CURRENT of stage 0 is the diffuse colour
    [unroll] for (int s = 0; s < 4; ++s) {
        if (g_colour_op[s].x == 1) break;   // DISABLE ends the stages
        const float4 t = s == 0 ? tex : white;
        const float4 r = operation(g_colour_op[s].x, argument(g_colour_op[s].y, i.diffuse, c, t, i.specular),
                                   argument(g_colour_op[s].z, i.diffuse, c, t, i.specular), i.diffuse, t, c);
        float a = c.a;
        if (g_alpha_op[s].x != 1)
            a = operation(g_alpha_op[s].x, argument(g_alpha_op[s].y, i.diffuse, c, t, i.specular),
                          argument(g_alpha_op[s].z, i.diffuse, c, t, i.specular), i.diffuse, t, c).a;
        c = float4(r.rgb, a);
    }
    if (g_specular > 0.5) c.rgb = saturate(c.rgb + i.specular.rgb);
    if (g_fog_colour.w > 0.5) c.rgb = lerp(g_fog_colour.rgb, c.rgb, i.specular.a);
    if (g_alpha_test.x != 0) {
        const int a = (int)round(c.a * 255.0), ref = g_alpha_test.z;
        const int f = g_alpha_test.y;
        const bool passes = f == 1 ? false : f == 2 ? a < ref : f == 3 ? a == ref : f == 4 ? a <= ref : f == 5 ? a > ref
                        : f == 6 ? a != ref : f == 7 ? a >= ref : true;
        if (!passes) discard;
    }
    return c;
}

// ---- copies between surfaces: a rectangle of a texture onto a rectangle of the target ----

cbuffer Quad : register(b1) {
    float4 g_dst;      // the target rectangle in clip space: left, top, right, bottom
    float4 g_src;      // the source rectangle in texture coordinates
    float4 g_key;      // a colour key's 16-bit value (in x, as a number), and in y 1 for R5G6B5 (else X1R5G5B5)
};

struct QuadOut {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

QuadOut vs_quad(uint id : SV_VertexID) {
    // a strip of four: (0,0) (1,0) (0,1) (1,1)
    const float2 t = float2(id & 1, id >> 1);
    QuadOut o;
    o.pos = float4(lerp(g_dst.x, g_dst.z, t.x), lerp(g_dst.y, g_dst.w, t.y), 0, 1);
    o.uv = float2(lerp(g_src.x, g_src.z, t.x), lerp(g_src.y, g_src.w, t.y));
    return o;
}

Texture2D g_source : register(t1);
SamplerState g_point : register(s1);

float4 ps_copy(QuadOut i) : SV_Target {
    return g_source.Sample(g_point, i.uv);
}

// A colour widened from 16 bits, cut to them again: the 16-bit value as a number.
uint cut16(float4 c, bool r565) {
    const uint3 b = (uint3)round(saturate(c.rgb) * 255.0);
    if (r565) return (b.r >> 3) << 11 | (b.g >> 2) << 5 | (b.b >> 3);
    return (b.r >> 3) << 10 | (b.g >> 3) << 5 | (b.b >> 3);
}

float4 widen16(uint v, bool r565) {
    uint r, g, b;
    if (r565) {
        r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31;
        return float4(float((r << 3) | (r >> 2)), float((g << 2) | (g >> 4)), float((b << 3) | (b >> 2)), 255.0) / 255.0;
    }
    r = (v >> 10) & 31; g = (v >> 5) & 31; b = v & 31;
    return float4(float((r << 3) | (r >> 2)), float((g << 3) | (g >> 2)), float((b << 3) | (b >> 2)), 255.0) / 255.0;
}

// DDBLT_KEYSRC: the source's pixels of the key's colour are left out.
float4 ps_copy_key(QuadOut i) : SV_Target {
    const float4 c = g_source.Sample(g_point, i.uv);
    if (cut16(c, g_key.y > 0.5) == (uint)g_key.x) discard;
    return c;
}

// A copy into a 16-bit surface: each colour cut to its 16 bits (and shown widened again).
float4 ps_copy_cut(QuadOut i) : SV_Target {
    const float4 c = g_source.Sample(g_point, i.uv);
    return widen16(cut16(c, g_key.y > 0.5), g_key.y > 0.5);
}

// The engine's 16-bit depth (an R16_UNORM texture) into the z-buffer: exactly v / 65535.
float ps_depth(QuadOut i) : SV_Depth {
    return g_source.Sample(g_point, i.uv).r;
}

// The write-back of a lock: the 16-bit picture the CPU has now (R16_UINT, the lock's rectangle and a pixel up and left of
// it) against the card's picture before (a copy of the same rectangle, cut to 16 bits - what the lock gave the CPU). A pixel takes the
// CPU's colour, widened again, when it or its right, lower or lower-right neighbour changed: the 2 x 2 block with each
// changed pixel at its bottom right. Every other pixel keeps what the card drew.
Texture2D<uint> g_pixels : register(t2);
Texture2D g_before : register(t3);

bool changed(int2 p, int2 size, bool r565) {
    if (p.x >= size.x || p.y >= size.y) return false;
    return g_pixels.Load(int3(p, 0)) != cut16(g_before.Load(int3(p, 0)), r565);
}

float4 ps_write_back(QuadOut i) : SV_Target {
    const int2 p = int2(i.uv);                       // in the uploaded rectangle
    const int2 size = int2(g_key.zw);
    const bool r565 = g_key.y > 0.5;
    if (!changed(p, size, r565) && !changed(p + int2(1, 0), size, r565) && !changed(p + int2(0, 1), size, r565) &&
        !changed(p + int2(1, 1), size, r565))
        discard;
    return widen16(g_pixels.Load(int3(p, 0)), r565);
}
// A fill: the colour in g_key; a depth fill: the depth in g_key.x.
float4 ps_fill(QuadOut i) : SV_Target {
    return g_key;
}

float ps_fill_depth(QuadOut i) : SV_Depth {
    return g_key.x;
}
// A lock's read-back, cut to 16 bits on the card: the source's pixel (by its coordinates, the quad's uv) as the 16-bit
// value, into an R16_UINT target that is then copied to memory - half the bytes, and no loop over the pixels on the CPU.
uint ps_read16(QuadOut i) : SV_Target {
    return cut16(g_source.Load(int3(int2(i.uv), 0)), g_key.y > 0.5);
}