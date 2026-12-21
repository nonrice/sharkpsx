#include "SWRenderer.hpp"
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

    for (u16 y=0; y<a.dims.y; y++){
        for (u16 x=0; x<a.dims.x; x++){
            // ignores drawstate so use raw method
            m_vram[to_flat(a.topleft.x + x, a.topleft.y + y)] = c.val;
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

            pixel(s, a.src.x + x, a.src.y + y, col);
        }
    }
}

u16 SWRenderer::sample_tex(const DrawState& s, s32 u, s32 v, s32 xpg, s32 ypg, s32 xcl, s32 ycl) {
    s32 yv = 256 * ypg + v;

    s32 xv;
    if (s.tex_depth == DrawState::B16) {
        xv = 64*xpg + u;
    } else if (s.tex_depth == DrawState::B8) {
        xv = 64*xpg + u/2;
    } else {
        xv = 64*xpg + u/4;
    }

    u16* tab = &m_vram[to_flat(xcl*16, ycl)];
    u16 col = m_vram[to_flat(xv, yv)];

    if (s.tex_depth == DrawState::B16) {
        return col;
    } else if (s.tex_depth == DrawState::B8) {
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

bool SWRenderer::blit_cv(Blit* a, usize sz, const u32* d){
    m_dirty = true;

    for (usize i=0; i<sz; i++){
        Pack16_32 val{ d[i] };
        for (u16 p : { val.lo.get(), val.hi.get() }){
            m_vram[to_flat(a->cur.x, a->cur.y)] = p;
            blit_incr(a);
            if (!blit_valid(a)){
                return false;
            }
        }
    }

    return blit_valid(a);
}


bool SWRenderer::blit_vc(Blit* a, usize sz, u32* d){
    for (usize i=0; i<sz; i++){
        for (s8 s=16; s>=0; s-=16){
            LOG_DBG("blitvc {} {}", a->cur.x, a->cur.y);
            d[i] |= m_vram[to_flat(a->cur.x, a->cur.y)] << s;
            blit_incr(a);
            if (!blit_valid(a)){
                return false;
            }
        }
    }
    return blit_valid(a);
}

void SWRenderer::pixel(const DrawState& s, u16 x, u16 y, u16 c) {
    s32 px = x + s.ox;
    s32 py = y + s.oy;
    if (px < s.x1 || px > s.x2 || py < s.y1 || py > s.y2) {
        return;
    }
    u32 i = to_flat(px, py);
    m_vram[i] = c;
}


}
