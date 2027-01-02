#pragma once

#include "BitField.hpp"
#include "DMADevice.hpp"
#include "EventScheduler.hpp"
#include "Fifo.hpp"
#include "IntCtl.hpp"
#include "MMIODevice.hpp"
#include "Renderer.hpp"

namespace pse {

class GPU : public MMIODevice, public DMADevice {
  public:
    GPU(Renderer& r, EventSched* sched, IntCtl* intc);

    u32 read(u32 offset) override;
    void write(u32 offset, u32 val) override;

    bool dma_read_rdy() const override;
    bool dma_write_rdy() const override;
    u32 dma_read() override;
    void dma_write(u32 val) override;

  private:
    Renderer& m_renderer;
    IntCtl* m_intc;
    EventSched* m_sched;

    // Don't actually need this for now
    // Fifo<u32, 16> m_cmdbuf;

    u32 rd_gpustat();
    u32 rd_gpuread();
    void wr_gp0(u32 val);
    void process_cmd(u32 val);
    void wr_gp1(u32 val);

    union Stat {
        u32 val;
        bf32<0, 3> texpg_x;
        b32<4> texpg_y;
        bf32<5, 6> sem_trans;
        bf32<7, 8> texpg_co;
        b32<9> dither;
        b32<10> draw_disp;
        b32<11> set_mask;
        b32<12> draw_mask;
        b32<13> interlace_field;
        b32<14> flip;     // v1 only?
        b32<15> texpg_y2; // 2mb only
        b32<16> hres2;
        bf32<17, 18> hres1;
        b32<19> vres;
        b32<20> vidmode;
        b32<21> co_depth;
        b32<22> vinterlace;
        b32<23> disp;
        b32<24> irq1;
        b32<25> dreq;
        b32<26> rdy_cmd;
        b32<27> rdy_vram;
        b32<28> rdy_dma;
        bf32<29, 30> dma_dir;
        b32<31> interlace_odd;
    };
    // unhandled bits, not derived either
    u32 m_stat_dither{};
    u32 m_stat_draw_disp{};
    u32 m_stat_interlace_field{};
    u32 m_stat_flip{};
    u32 m_stat_texpg_y2{};
    u32 m_stat_hres2{};
    u32 m_stat_hres1{};
    u32 m_stat_vres{};
    u32 m_stat_vidmode{};
    u32 m_stat_co_depth{};
    u32 m_stat_vinterlace{};
    u32 m_stat_disp{};
    u32 m_stat_irq1{};
    u32 m_stat_rdy_vram{};
    u32 m_stat_rdy_dma{1};
    u32 m_stat_dma_dir{};
    u32 m_stat_interlace_odd{};
    
    u32 calc_stat_dreq() const;
    Stat get_stat() const;

    Renderer::DrawState m_draw_state{};

    u32 m_disp_startx;
    u32 m_disp_starty;
    // these r not pixel coords btw
    u32 m_disp_x1;
    u32 m_disp_x2;
    u32 m_disp_y1;
    u32 m_disp_y2;

    // u32 m_draw_x1;
    // u32 m_draw_y1;
    u32 m_gp1e3_val;

    // u32 m_draw_x2;
    //.u32 m_draw_y2;
    u32 m_gp1e4_val;

    // u32 m_draw_xo;
    // u32 m_draw_yo;
    u32 m_gp1e5_val;

    // u32 m_texwin_xm;
    // u32 m_texwin_ym;
    // u32 m_texwin_xo;
    // u32 m_texwin_yo;

    u32 m_gp1e2_val;

    bool m_texrect_xflip, m_texrect_yflip;

    u32 m_gpuread_res;

    void setup_vblank();

    void gp0_e1(u32 val);
    void gp0_e2(u32 val);
    void gp0_e3(u32 val);
    void gp0_e4(u32 val);
    void gp0_e5(u32 val);
    void gp0_e6(u32 val);

    void gp1_00(u32 val);
    void gp1_01(u32 val);
    void gp1_02(u32 val);
    void gp1_03(u32 val);
    void gp1_04(u32 val);
    void gp1_05(u32 val);
    void gp1_06(u32 val);
    void gp1_07(u32 val);
    void gp1_08(u32 val);
    void gp1_10(u32 val);

    struct CmdParse {
        enum State {
            START,
            QUICKRECT_COLOR,
            QUICKRECT_TOPLEFT,
            QUICKRECT_DIMS,
            POLYGON_COLOR,
            POLYGON_VERT,
            POLYGON_UV,
            POLYGON_DONE,
            CVBLIT_START,
            CVBLIT_SRC,
            CVBLIT_DIMS,
            CVBLIT_INPROGRESS,
            VCBLIT_START,
            VCBLIT_SRC,
            VCBLIT_DIMS,
            VCBLIT_INPROGRESS,
            VVBLIT_START,
            VVBLIT_SRC,
            VVBLIT_DEST,
            VVBLIT_DIMS,
            VVBLIT_DONE,
            RECT_COLOR,
            RECT_SRC,
            RECT_UV,
            RECT_DIMS,
            RECT_DONE
        };

        union {
            Renderer::QuickRect quickrect;
            Renderer::Polygon polygon;
            Renderer::Blit cvblit;
            Renderer::Blit vcblit;
            Renderer::VVBlit vvblit;
            Renderer::Rect rect;
        };

        State state;
        u32 state_ind;
    };

    CmdParse m_cmd;
};

} // namespace pse
