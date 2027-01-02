#include <cstdlib>

#include "GPU.hpp"
#include "Panic.hpp"
#include "logging.hpp"


namespace pse {

GPU::GPU(Renderer& r, EventSched* sched, IntCtl* intc) :
    m_renderer(r),
    m_sched(sched),
    m_intc(intc)
{
    m_cmd.state = CmdParse::START;
    m_gpuread_res = 0xFFFFFFFF;
    m_sched->add([this](){ setup_vblank(); }, 564480);
}

void GPU::setup_vblank() {
    m_renderer.vblank();
    m_intc->set_interrupt(IntCtl::VBLANK);

    m_sched->add([this](){ setup_vblank(); }, 564480);
}

u32 GPU::read(u32 offset){
    switch (offset){
        case 0:
            return rd_gpuread();
        case 4:
            return rd_gpustat();
        default:
            throw Panic("illegal GPU read");
    }
}

void GPU::write(u32 offset, u32 val){
    switch (offset){
        case 0:
            wr_gp0(val);
            return;
        case 4:
            wr_gp1(val);
            return;
        default:
            throw Panic("illegal GPU write");
    }
}

GPU::Stat GPU::get_stat() const {
    Stat s{};
    s.texpg_x = m_draw_state.xpg;
    s.texpg_y = m_draw_state.ypg;
    s.sem_trans = m_draw_state.semitrans;
    s.texpg_co = m_draw_state.tex_depth;

    s.dither = m_stat_dither;
    s.draw_disp = m_stat_draw_disp;

    s.set_mask = m_draw_state.mask_set;
    s.draw_mask = m_draw_state.mask_prot;

    s.interlace_field = m_stat_interlace_field;
    s.flip = m_stat_flip;
    s.texpg_y2 = m_stat_texpg_y2;
    s.hres1 = m_stat_hres1;
    s.hres2 = m_stat_hres2;
    s.vres = m_stat_vres;
    s.vidmode = m_stat_vidmode;
    s.vinterlace = m_stat_vinterlace;
    s.disp = m_stat_disp;
    s.irq1 = m_stat_irq1;
    
    s.dreq = calc_stat_dreq();

    s.rdy_cmd = m_cmd.state == CmdParse::START ? 1 : 0;
    s.rdy_vram = m_stat_rdy_vram;
    s.rdy_dma = m_stat_rdy_dma;

    s.dma_dir = m_stat_dma_dir;
    s.interlace_odd = m_stat_interlace_odd;


    return s;
}

u32 GPU::rd_gpustat(){
    return get_stat().val;
}

u32 GPU::rd_gpuread(){
    if (m_cmd.state == CmdParse::VCBLIT_INPROGRESS){
        if (!m_renderer.blit_vc(&m_cmd.vcblit, 1, &m_gpuread_res)){
            m_cmd.state = CmdParse::START;
            m_stat_rdy_vram = false;
        }
    }
    return m_gpuread_res;
}

void GPU::wr_gp0(u32 val){
    if (m_cmd.state == CmdParse::START && (val >> 24) == 0){
        return;
    }
    // LOG_DBG("wr gp0:" HEX32, val);

    process_cmd(val);
}

void GPU::process_cmd(u32 val){
    if (m_cmd.state == CmdParse::START){
        u8 opcode = val >> 24;
        switch ((opcode >> 5) & 0x7) {
            case 0:
                switch (opcode){
                    case 0x02:
                        m_cmd.state = CmdParse::QUICKRECT_COLOR;
                        break;
                    default:
                        LOG_DBG("unspported gpu mmio (gp0) " HEX32, val);
                        // throw Panic("unsupported gpu mmio (gp0)");
                }
                break;
            case 1:
                m_cmd.polygon.noblend = get_b32<24>(val);
                m_cmd.polygon.trans = get_b32<25>(val);
                m_cmd.polygon.tex = get_b32<26>(val);
                m_cmd.polygon.quad = get_b32<27>(val);
                m_cmd.polygon.gouraud = get_b32<28>(val);

                m_cmd.state = CmdParse::POLYGON_COLOR;
                m_cmd.state_ind = 0;
                break;
            case 3:
                m_cmd.rect.noblend = get_b32<24>(val);
                m_cmd.rect.trans = get_b32<25>(val);
                m_cmd.rect.tex = get_b32<26>(val);
                m_cmd.rect.sz = get_bf32<27, 28>(val);

                m_cmd.state = CmdParse::RECT_COLOR;
                break;
            case 4:
                m_cmd.state = CmdParse::VVBLIT_START;
                break;
            case 5:
                m_cmd.state = CmdParse::CVBLIT_START;
                break;
            case 6:
                m_cmd.state = CmdParse::VCBLIT_START;
                break;
            case 7:
                switch (opcode) {
                    case 0xe1:
                        gp0_e1(val);
                        break;
                    case 0xe2:
                        gp0_e2(val);
                        break;
                    case 0xe3:
                        gp0_e3(val);
                        break;
                    case 0xe4:
                        gp0_e4(val);
                        break;
                    case 0xe5:
                        gp0_e5(val);
                        break;
                    case 0xe6:
                        gp0_e6(val);
                        break;
                }
                break;
        }
    }

    if (m_cmd.state != CmdParse::START){
        switch (m_cmd.state){
            // quickrect
            case CmdParse::QUICKRECT_COLOR:
                m_cmd.quickrect.color.val = val;
                m_cmd.state = CmdParse::QUICKRECT_TOPLEFT;
                break;
            case CmdParse::QUICKRECT_TOPLEFT:
                m_cmd.quickrect.topleft.val = val;
                m_cmd.state = CmdParse::QUICKRECT_DIMS;
                break;
            case CmdParse::QUICKRECT_DIMS:
                m_cmd.quickrect.dims.val = val;
                m_cmd.state = CmdParse::START;
                m_renderer.draw_quickrect(m_cmd.quickrect);
                LOG_DBG("Quickrect done");
                break;

            // polygon
            case CmdParse::POLYGON_COLOR:
                m_cmd.polygon.col[m_cmd.state_ind].val = val;
                m_cmd.state = CmdParse::POLYGON_VERT;
                break;
            case CmdParse::POLYGON_VERT:
                m_cmd.polygon.vert[m_cmd.state_ind].val = val;
                if (m_cmd.polygon.tex){
                    m_cmd.state = CmdParse::POLYGON_UV;
                } else {
                    m_cmd.state = CmdParse::POLYGON_COLOR;
                    m_cmd.state_ind += 1;

                    if (m_cmd.state_ind == 3 + m_cmd.polygon.quad){
                        m_cmd.state = CmdParse::POLYGON_DONE;
                    }
                }
                break;
            case CmdParse::POLYGON_UV:
                m_cmd.polygon.uv[m_cmd.state_ind].val = val;
                if (m_cmd.polygon.gouraud){
                    m_cmd.state = CmdParse::POLYGON_COLOR;
                } else {
                    m_cmd.state = CmdParse::POLYGON_VERT;
                }
                m_cmd.state_ind += 1;

                if (m_cmd.state_ind == 3 + m_cmd.polygon.quad){
                    m_cmd.state = CmdParse::POLYGON_DONE;
                }
                break;

            case CmdParse::VVBLIT_START:
                m_cmd.state = CmdParse::VVBLIT_SRC;
                LOG_DBG("Start VVBLIT");
                break;
            case CmdParse::VVBLIT_SRC:
                m_cmd.vvblit.s.cur.val = m_cmd.vvblit.s.src.val = val;
                m_cmd.state = CmdParse::VVBLIT_DEST;
                break;
            case CmdParse::VVBLIT_DEST:
                m_cmd.vvblit.t.cur.val = m_cmd.vvblit.t.src.val = val;
                m_cmd.state = CmdParse::VVBLIT_DIMS;
                break;
            case CmdParse::VVBLIT_DIMS:
                m_cmd.vvblit.s.dims.val = val;
                m_cmd.vvblit.t.dims.val = val;
                m_cmd.state = CmdParse::VVBLIT_DONE;
                LOG_DBG("VVBLIT DONE");
                break;

            // cpu to vram blit
            case CmdParse::CVBLIT_START:
                m_cmd.state = CmdParse::CVBLIT_SRC;
                break;
            case CmdParse::CVBLIT_SRC:
                m_cmd.cvblit.cur.val = m_cmd.cvblit.src.val = val;
                m_cmd.state = CmdParse::CVBLIT_DIMS;
                break;
            case CmdParse::CVBLIT_DIMS:
                m_cmd.cvblit.dims.val = val;
                m_cmd.state = CmdParse::CVBLIT_INPROGRESS;
                break;
            case CmdParse::CVBLIT_INPROGRESS:
                //TODO revisit,add buffering bc this is super slow:(
                if (!m_renderer.blit_cv(m_draw_state, &m_cmd.cvblit, 1, &val)){
                    LOG_DBG("blit done");
                    m_cmd.state = CmdParse::START;
                }
                break;

            //vram to cpu blit
            case CmdParse::VCBLIT_START:
                m_cmd.state = CmdParse::VCBLIT_SRC;
                break;
            case CmdParse::VCBLIT_SRC:
                m_cmd.vcblit.cur.val = m_cmd.vcblit.src.val = val;
                m_cmd.state = CmdParse::VCBLIT_DIMS;
                break;
            case CmdParse::VCBLIT_DIMS:
                m_cmd.vcblit.dims.val = val;
                m_cmd.state = CmdParse::VCBLIT_INPROGRESS;
                m_stat_rdy_vram = true;
                break;
            case CmdParse::VCBLIT_INPROGRESS:
                //stenzek says: nothing happens
                LOG_DBG("what ther helly");
                break;

            //rect
            case CmdParse::RECT_COLOR:
                m_cmd.rect.col.val = val;
                m_cmd.state = CmdParse::RECT_SRC;
                break;
            case CmdParse::RECT_SRC:
                m_cmd.rect.src.val = val;
                if (m_cmd.rect.tex){
                    m_cmd.state = CmdParse::RECT_UV;
                } else if (m_cmd.rect.sz == Renderer::Rect::VAR){
                    m_cmd.state = CmdParse::RECT_DIMS;
                } else {
                    m_cmd.state = CmdParse::RECT_DONE;
                }
                break;
            case CmdParse::RECT_UV:
                m_cmd.rect.uv.val = val;
                if (m_cmd.rect.sz == Renderer::Rect::VAR){
                    m_cmd.state = CmdParse::RECT_DIMS;
                } else {
                    m_cmd.state = CmdParse::RECT_DONE;
                }
                break;
            case CmdParse::RECT_DIMS:
                m_cmd.rect.dims.val = val;
                m_cmd.state = CmdParse::RECT_DONE;
                break;
            default:
                break;
        }
    }

    switch (m_cmd.state){
        case CmdParse::POLYGON_DONE:
            m_cmd.state = CmdParse::START;
            m_renderer.draw_polygon(m_draw_state, m_cmd.polygon);
            break;
        case CmdParse::RECT_DONE:
            m_cmd.state = CmdParse::START;
            m_renderer.draw_rect(m_draw_state, m_cmd.rect);
            break;
        case CmdParse::VVBLIT_DONE:
            m_cmd.state = CmdParse::START;
            m_renderer.blit_vv(m_draw_state, &m_cmd.vvblit);
            break;
        default:
            break;
    }
}

void GPU::wr_gp1(u32 val){
    u8 opcode = val >> 24;
    switch (opcode){
        case 0x00:
            gp1_00(val);
            break;
        case 0x01:
            gp1_01(val);
            break;
        case 0x02:
            gp1_02(val);
            break;
        case 0x03:
            gp1_03(val);
            break;
        case 0x04:
            gp1_04(val);
            break;
        case 0x05: 
            gp1_05(val);
            break;
        case 0x06:
            gp1_06(val);
            break;
        case 0x07:
            gp1_07(val);
            break;
        case 0x08:
            gp1_08(val);
            break;
        default: {
            if (opcode >= 0x10 && opcode <= 0x1F){
                gp1_10(val);
                break;
            }

            LOG_DBG(HEX32, val);
            throw Panic("unsupported gpu mmio");
        } 
    }
}

void GPU::gp0_e1(u32 val){
    // break into own method once getting polygon page switch
    m_draw_state.xpg = get_bf32<0, 3>(val);
    m_draw_state.ypg = get_b32<4>(val);

    m_draw_state.semitrans = get_bf32<5, 6>(val);

    m_draw_state.tex_depth = get_bf32<7, 8>(val);

    m_stat_dither = get_b32<9>(val);
    m_stat_draw_disp = get_b32<10>(val);

    // 0 since only normal amount of vram
    //m_stat.texpg_y2 = get_b32<11>(val);
    m_texrect_xflip = get_b32<12>(val);
    m_texrect_yflip = get_b32<13>(val);

}
void GPU::gp0_e2(u32 val){
    m_draw_state.tmx = get_bf32<0, 4>(val);
    m_draw_state.tmy = get_bf32<5, 9>(val);
    m_draw_state.tox = get_bf32<10, 14>(val);
    m_draw_state.toy = get_bf32<15, 19>(val);

    m_gp1e2_val = val & ((1 << 20) - 1);
}

void GPU::gp0_e3(u32 val){
    m_draw_state.x1 = get_bf32<0, 9>(val);
    m_draw_state.y1 = get_bf32<10, 18>(val);
    m_gp1e3_val = val & ((1 << 20) - 1);

}
void GPU::gp0_e4(u32 val){
    m_draw_state.x2 = get_bf32<0, 9>(val);
    m_draw_state.y2 = get_bf32<10, 18>(val);
    m_gp1e4_val = val & ((1 << 20) - 1);

}
void GPU::gp0_e5(u32 val){
    m_draw_state.ox =
        static_cast<s32>(get_bf32<0, 10>(val)) << 22 >> 22;
    // basically, sign extend the 10th bit
    m_draw_state.oy =
        static_cast<s32>(get_bf32<11, 21>(val)) << 22 >> 22;

    m_gp1e5_val = val & ((1 << 22) - 1);

}
void GPU::gp0_e6(u32 val){
    m_draw_state.mask_set = get_b32<0>(val);
    m_draw_state.mask_prot = get_b32<1>(val);
}

void GPU::gp1_00(u32 val){
    gp1_01(0);
    gp1_02(0);
    gp1_03(1);
    gp1_04(0);
    gp1_05(0);
    gp1_06(0x200 + ((0x200 + 256*10) << 12));
    gp1_07(0x010 + ((0x010 + 240) << 12));
    gp1_08(0);
    gp0_e1(0);
    gp0_e2(0);
    gp0_e3(0);
    gp0_e4(0);
    gp0_e5(0);
    gp0_e6(0);

    m_cmd.state = CmdParse::START;
    
    LOG_DBG("gpustat is " HEX32, get_stat().val);

    assert(get_stat().val == 0x14802000);
}

void GPU::gp1_01(u32 val){
}

void GPU::gp1_02(u32 val){
    m_stat_irq1 = 0;
}

void GPU::gp1_03(u32 val){
    m_stat_disp = val & 1;

}
void GPU::gp1_04(u32 val){
    m_stat_dma_dir = val & 0x3;
}
void GPU::gp1_05(u32 val){
    m_disp_startx = get_bf32<0, 9>(val);
    m_disp_starty = get_bf32<10, 18>(val); // assume 1mb ram
}

void GPU::gp1_06(u32 val){
    m_disp_x1 = get_bf32<0, 11>(val);
    m_disp_x2 = get_bf32<12, 23>(val);

}
void GPU::gp1_07(u32 val){
    m_disp_y1 = get_bf32<0, 9>(val);
    m_disp_y2 = get_bf32<10, 19>(val);

}
void GPU::gp1_08(u32 val){
    m_stat_hres1 = get_bf32<0, 1>(val);
    m_stat_vres = get_b32<2>(val);
    m_stat_vidmode = get_b32<3>(val);
    m_stat_co_depth = get_b32<4>(val);
    m_stat_vinterlace = get_b32<5>(val);
    // must always update this if interlace is 0
    if (m_stat_vinterlace == 0){
        m_stat_interlace_field = 1;
    }
    m_stat_hres2 = get_b32<6>(val);
    m_stat_flip = get_b32<7>(val);

}

void GPU::gp1_10(u32 val){
    switch (val & 0xF){
        case 2:
            m_gpuread_res = m_gpuread_res & 0xFFF00000 | m_gp1e2_val;
            break;
        case 3:
            m_gpuread_res = m_gpuread_res & 0xFFF00000 | m_gp1e3_val;
            break;
        case 4:
            m_gpuread_res = m_gpuread_res & 0xFFF00000 | m_gp1e4_val;
            break;
        case 5:
            m_gpuread_res = m_gpuread_res & 0xFFC00000 | m_gp1e5_val;
            break;
        case 7:
            m_gpuread_res = 2; //v2 gpu
            break;
        case 8:
            m_gpuread_res = 0;
            break;
    }
}

u32 GPU::calc_stat_dreq() const {
    switch (m_stat_dma_dir){
        case 0:
            return 0;
            break;
        case 1:
            return 1;
            break;
        case 2:
            return m_stat_rdy_dma;
            break;
        case 3:
            return m_stat_rdy_vram;
            break;
    }
    return 0;
}

bool GPU::dma_read_rdy() const {
    return calc_stat_dreq();
}

bool GPU::dma_write_rdy() const {
    return calc_stat_dreq();
}

void GPU::dma_write(u32 val) {
    wr_gp0(val);
}

u32 GPU::dma_read() {
    return rd_gpuread();
}

}
