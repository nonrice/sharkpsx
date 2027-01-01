#pragma once

#include "BitField.hpp"
#include "types.hpp"

namespace pse {

class Renderer {
public:
    static constexpr usize VRAM_SIZE = 1024 * 512; // 1mb
    static constexpr usize VRAM_WIDTH = 1024;
    static constexpr usize VRAM_HEIGHT = 512;

    virtual ~Renderer() = default;

    u16 read_vram(u16 x, u16 y);
    void write_vram(u16 x, u16 y);

    struct DrawState {
        s32 ox;
        s32 oy;
        u32 x1;
        u32 y1;
        u32 x2;
        u32 y2;
        u32 xpg;
        u32 ypg;

        u32 tmx;
        u32 tmy;
        u32 tox;
        u32 toy;

        u8 tex_depth; // w4=0, w8=1, w16=2
        u8 semitrans;

        bool mask_set;
        bool mask_prot;
    };

    union Vec2 {
        u32 val;

        bf32<0, 15> x;
        bf32<16, 31> y;
    };

    union Color24 {
        u32 val;

        bf32<0, 7> r;
        bf32<8, 15> g;
        bf32<16, 23> b;
        bf32<24, 31> c;
    };

    union Color16 {
        u16 val;

        bf16<0, 4> r;
        bf16<5, 9> g;
        bf16<10, 14> b;
        b16<15> m;
    };

    union UV {
        u32 val;

        bf32<16, 21> xcl;
        bf32<22, 30> ycl;
        bf32<0, 7> u;
        bf32<8, 15> v;
    };

    virtual void vblank() = 0;

    struct QuickRect {
        Color24 color;
        Vec2 topleft;
        Vec2 dims;
    };
    virtual void draw_quickrect(QuickRect a) = 0;

    struct Polygon {
        Color24 col[4];
        Vec2 vert[4];
        UV uv[4];
        bool noblend; // or modulate
        bool trans; // or opaque
        bool tex; // or not
        bool quad; // or tri
        bool gouraud; // or flat
    };
    virtual void draw_polygon(const DrawState& s, Polygon a) = 0;

    struct Blit {
        Vec2 src;
        Vec2 dims;
        Vec2 cur;
    };
    virtual bool blit_cv(const DrawState &s, Blit *a, usize sz, const u32 *d) = 0;
    virtual bool blit_vc(Blit* a, usize sz, u32* d) = 0;

    struct VVBlit {
        Blit s;
        Blit t;
    };
    virtual void blit_vv(const DrawState& s, VVBlit* a) = 0;

    struct Rect {
        enum Size : u8 {
            VAR = 0,
            PIX = 1,
            SPR8 = 2,
            SPR16 = 3
        };

        Color24 col;
        Vec2 src;
        UV uv;
        Vec2 dims;

        u8 sz;
        bool noblend;
        bool trans;
        bool tex;
    };
    virtual void draw_rect(const DrawState& s, Rect a) = 0;
};

}
