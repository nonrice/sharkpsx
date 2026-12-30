//
// Created by Eric Xue on 10/15/26.
//

#include "DMAC.hpp"

#include "Bus.hpp"
#include "logging.hpp"
#include "Panic.hpp"


namespace pse {

DMAC::DMAC(Bus* bus, DMADevice* gpu) : m_bus(bus) {
    m_devs[2] = gpu;
}

u32& DMAC::offset_to_channel(u32 offset) {
    if (offset <= 0x6C) {
        usize channel_no = offset / 0x10;
        usize rem = (offset % 0x10) / 4;

        if (rem == 0) {
            return m_channels[channel_no].addr;
        } else if (rem == 1) {
            return m_channels[channel_no].block.val;
        } else if (rem == 2) {
            return m_channels[channel_no].ctl.val;
        }
    }

    if (offset == 0x70) {
        return m_ctl.val;
    }

    if (offset == 0x74) {
        return m_interrupt.val;
    }

    throw Panic("invalid DMAC register");
}

u32 DMAC::read(u32 offset) {
    return offset_to_channel(offset);
}

void DMAC::write(u32 offset, u32 val) {
    offset_to_channel(offset) = val;
    LOG_DBG("Write to DMAC at " HEX32 " " HEX32, offset, val);
}

u32 DMAC::ctl_get_prior(u32 id) {
    return (m_ctl.val >> (4 * id)) & 0b111;
}

bool DMAC::ctl_get_en(u32 id) {
    return (m_ctl.val >> (4 * id)) & 0b1000;
}

bool DMAC::channel_ready(usize id) {
    assert(0 <= id && id <= 6);

    if (!ctl_get_en(id)) {
        return false;
    }

    if (!m_channels[id].ctl.start) {
        return false;
    }

    const u32 sync_mode = m_channels[id].ctl.sync_mode;

    if (sync_mode == 0){
        return m_channels[id].ctl.force_start;
    } else if (sync_mode == 1) {
        // Currently dreq check for 1, 2 is technically wrong
        if (m_channels[id].block.hi == 0) {
            return false;
        }

        if (m_channels[id].ctl.dir == 1) {
            return m_devs[id]->dma_write_rdy();
        } else {
            return m_devs[id]->dma_read_rdy();
        }
    } else if (sync_mode == 2) {
        return m_devs[id]->dma_write_rdy();
    } else {
        throw Panic("Illegal sync mode");
    }
}

s32 DMAC::first_channel() {
    s32 sel{-1};
    for (s32 i=0; i<6; i++) {
        if (!channel_ready(i)) {
            continue;
        }
        LOG_DBG("Channel {} ready", i);
        LOG_DBG(HEX32, m_channels[i].ctl.val);

        if (sel == -1 || ctl_get_prior(i) <= ctl_get_prior(sel)) {
            sel = i;
        }
    }

    return sel;
}

void DMAC::tick() {
    s32 ch{ first_channel() };

    if (ch == -1) {
        return;
    }

    LOG_DBG("Starting transfer for channel {}", ch);
    transf_unit(ch);
}

void DMAC::transf_unit(s32 ch) {
    if (m_channels[ch].ctl.sync_mode == 2) {
        while (transf_list_node(ch)){}
        m_channels[ch].ctl.start = false;
    } else if (m_channels[ch].ctl.sync_mode == 1) {
        while (transf_block(ch)){}
        m_channels[ch].ctl.start = false;
    } else {
        throw Panic("unsupported transfer mode");
    }
}

bool DMAC::transf_list_node(s32 ch) {
    u32 header = m_bus->read32(m_channels[ch].addr);

    u32 nxt = get_bf32<0, 23>(header);
    u32 cnt = get_bf32<24, 31>(header);


    u32 cur = m_channels[ch].addr + 4;
    for (s32 i=0; i<cnt; i++) {
        m_devs[ch]->dma_write(m_bus->read32(cur));
        cur += 4;
    }

    m_channels[ch].addr = nxt;
    if (nxt == 0x00FFFFFF) {
        return false;
    }

    return true;
}

bool DMAC::transf_block(s32 ch) {
    u32 sz = m_channels[ch].block.lo;

    if (m_channels[ch].block.hi == 0) { // remaining
        return false;
    }

    for (int i=0; i<sz; i++) {
        if (m_channels[ch].ctl.dir == 1) {
            m_devs[ch]->dma_write(m_bus->read32(m_channels[ch].addr));
        } else {
            m_bus->write32(m_channels[ch].addr, m_devs[ch]->dma_read());
        }

        if (m_channels[ch].ctl.incr == 0) {
            m_channels[ch].addr += 4;
        } else {
            m_channels[ch].addr -= 4;
        }

    }

    m_channels[ch].block.hi = m_channels[ch].block.hi - 1;

    return true;
}

} // pse