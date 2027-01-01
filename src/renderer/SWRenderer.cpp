#define PSE_LOGGING

#include "SWRenderer.hpp"

#include <iostream>
#include <ostream>

#include "rendererUtil.hpp"
#include "logging.hpp"
#include "Panic.hpp"


namespace pse {

SWRenderer::SWRenderer(OnVBlankType f) :
    m_on_vblank(f),
    m_vram(std::make_unique<u16[]>(VRAM_SIZE))
{}

void SWRenderer::vblank(){
    if (m_dirty){
        m_on_vblank(m_vram.get());
        m_dirty = false;
    }
}

void SWRenderer::draw_quickrect(QuickRect a){
    m_dirty = true;

    Color16 c = color16_from_24(a.color);
    c.m = 0;

    for (u16 y=0; y< (a.dims.y & 0x1FF); y++){
        for (u16 x=0; x< (((a.dims.x & 0x3FF) + 0xF) & (~0xF)); x++){
            // ignores drawstate so use raw method
            m_vram[to_flat((a.topleft.x & 0x3F0) + x, (a.topleft.y & 0x1FF) + y)] = c.val;
        }
    }
}

void SWRenderer::draw_rect(const DrawState& s, Rect a){
    m_dirty = true;

    u32 lx, ly;
    switch (a.sz) {
        case Rect::PIX:
            lx = ly = 1;
            break;
        case Rect::SPR8:
            lx = ly = 8;
            break;
        case Rect::SPR16:
            lx = ly = 16;
            break;
        case Rect::VAR:
            lx = a.dims.x;
            ly = a.dims.y;
            break;
        default:
            throw Panic("Invalid rect");
    }

    for (s32 x=0; x<lx; x++) {
        for (s32 y=0; y<ly; y++) {
            u16 col = color16_from_24(a.col).val;
            if (a.tex) {
                s32 u = (a.uv.u + x) % 256;
                s32 v = (a.uv.v + y) % 256;

                col = sample_tex(s, u, v, s.xpg, s.ypg, a.uv.xcl, a.uv.ycl);
                if (col == 0) {
                    continue;
                }
            }
            s32 xd = a.src.x + x;
            s32 yd = a.src.y + y;

            col = apply_blend(s, a.trans, a.tex, col, xd, yd);
            pixel(s, xd, yd, col);
        }
    }
}

u32 SWRenderer::apply_blend(const DrawState &s, bool en, bool tex, u16 c, s32 x, s32 y) {
    if (tex && c == 0) {
        return -1;
    }

    if (!en) {
        return c;
    }

    // en true, but if texture and no tex blend bit, ignore
    if (tex && !(c & 0x8000)) {
        return c;
    }

    // TODO don't like this way but fine for now...
    Color16 c0{ m_vram[to_flat(s.ox + x, s.oy + y)] };
    Color16 c1{ c };

    u16 r, g, b;

    switch (s.semitrans) {
        case 0:
            r = (c0.r + c1.r) / 2;
            g = (c0.g + c1.g) / 2;
            b = (c0.b + c1.b) / 2;
            break;
        case 1:
            r = (c0.r + c1.r);
            g = (c0.g + c1.g);
            b = (c0.b + c1.b);
            break;
        case 2:
            r = (c0.r - c1.r);
            g = (c0.g - c1.g);
            b = (c0.b - c1.b);
            break;
        case 3:
            r = (c0.r + c1.r/4);
            g = (c0.g + c1.g/4);
            b = (c0.b + c1.b/4);
            break;
    }

    u16 sr = std::clamp(static_cast<s16>(r), static_cast<s16>(0), static_cast<s16>(31));
    u16 sg = std::clamp(static_cast<s16>(g), static_cast<s16>(0), static_cast<s16>(31));
    u16 sb = std::clamp(static_cast<s16>(b), static_cast<s16>(0), static_cast<s16>(31));

    Color16 res{0};
    res.r = sr;
    res.g = sg;
    res.b = sb;
    res.m = c0.m | c1.m;

    return res.val;
}

u16 SWRenderer::sample_tex(const DrawState& s, s32 u, s32 v, s32 xpg, s32 ypg, s32 xcl, s32 ycl) {
    u = u & (~(8 * s.tmx)) | ((s.tox & s.tmx) * 8);
    v = v & (~(8 * s.tmy)) | ((s.toy & s.tmy) * 8);

    u32 yv = 256 * ypg + v;

    u32 xv;
    if (s.tex_depth == 2) { // 16
        xv = 64*xpg + u;
    } else if (s.tex_depth == 1) { // 8
        xv = 64*xpg + u/2;
    } else {
        xv = 64*xpg + u/4;
    }
    
        u16* tab = &m_vram[to_flat(xcl*16, ycl)];
    u16 col = m_vram[to_flat(xv, yv)];

    if (s.tex_depth == 2) {
        return col;
    } else if (s.tex_depth == 1) {
        s32 sf = 8 * (u % 2);
        return tab[(col & (0xFF << sf)) >> sf];
    } else {
        s32 sf = 4 * (u % 4);
        return tab[(col & (0xF << sf)) >> sf];
    }
}

void SWRenderer::draw_polygon(const DrawState& s, Polygon a){
    LOG_DBG("{} {}", a.vert[2].x, a.vert[2].y);
}

bool SWRenderer::blit_cv(const DrawState& s, Blit* a, usize sz, const u32* d){
    if (!blit_valid(a)){
        return false;
    }

    m_dirty = true;

    for (usize i=0; i<sz; i++){
        Pack16_32 val{ d[i] };
        for (u16 p : { val.lo.get(), val.hi.get() }){
            u32 j = blit_idx(a);
            wr_mask(s, j, p);

            blit_incr(a);
            if (!blit_valid(a)){
                return false;
            }
        }
    }

    return blit_valid(a);
}

void SWRenderer::blit_vv(const DrawState& s, VVBlit* a) {
    m_dirty = true;

    static constexpr usize B = 128;
    static std::array<u16, B> buf{};

    while (blit_valid(&a->s)) {
        u32 r=0;
        u32 cy = a->s.cur.y;

        for (; r<B && blit_valid(&a->s) && a->s.cur.y == cy; r++) {
            buf[r] = m_vram[blit_idx(&a->s)];
            blit_incr(&a->s);
        }

        for (u32 i=0; i<r; i++) {
            wr_mask(s, blit_idx(&a->t), buf[i]);
            blit_incr(&a->t);
        }
    }
}


bool SWRenderer::blit_vc(Blit* a, usize sz, u32* d){
    if (!blit_valid(a)){
        return false;
    }

    for (usize i=0; i<sz; i++){
        for (s8 s=0; s<=16; s+=16) {
            d[i] &= ~(static_cast<u32>(0xFFFF) << s);
            d[i] |= static_cast<u32>(m_vram[blit_idx(a)]) << s;

            // LOG_DBG(HEX32, d[i]);

            blit_incr(a);
            if (!blit_valid(a) && s == 0) {
                // special extra halfword behavior for vram read
                a->cur.x = a->src.x + a->dims.x;
                a->cur.y = a->dims.y + a->src.y - 1;
            }
        }
        if (!blit_valid(a)){
            return false;
        }
    }
    return blit_valid(a);
}

void SWRenderer::wr_mask(const DrawState& s, u32 i, u16 c) {
    if (s.mask_prot && (m_vram[i] & 0x8000)) {
        return;
    }

    if (s.mask_set) {
        c |= 0x8000;
    }

    m_vram[i] = c;
}

void SWRenderer::pixel(const DrawState& s, u16 x, u16 y, u16 c) {
    s32 px = x + s.ox;
    s32 py = y + s.oy;
    if (px < s.x1 || px > s.x2 || py < s.y1 || py > s.y2) {
        return;
    }
    u32 i = to_flat(px, py);

    wr_mask(s, i, c);
}


}
