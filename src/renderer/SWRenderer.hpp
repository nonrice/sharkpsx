#pragma once

#include <functional>
#include <memory>

#include "Renderer.hpp"

namespace pse {

class SWRenderer : public Renderer {
public:
    using OnVBlankType = std::function<void(u16[])>;
    SWRenderer(OnVBlankType f);

    virtual void vblank() override;
    virtual void draw_quickrect(QuickRect a) override;
    virtual void draw_polygon(const DrawState& s, Polygon a) override;
    virtual bool blit_cv(const DrawState &s, Blit *a, usize sz, const u32 *d) override;

    virtual void blit_vv(const DrawState &s, VVBlit *a) override;

    virtual bool blit_vc(Blit* a, usize sz, u32* d) override;

    void wr_mask(const DrawState &s, u32 i, u16 c);

    virtual void draw_rect(const DrawState& s, Rect a) override;

    u32 apply_blend(const DrawState &s, bool en, bool tex, u16 c, s32 x, s32 y);

    u16 sample_tex(const DrawState &s, s32 u, s32 v, s32 xpg, s32 ypg, s32 xcl, s32 ycl);

private:
    OnVBlankType m_on_vblank;
    std::unique_ptr<u16[]> m_vram;

    void pixel(const DrawState& s, u16 x, u16 y, u16 c);

    bool m_dirty{ false };
};

}
