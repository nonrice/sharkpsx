//
// Created by Eric Xue on 10/15/26.
//

#include "DMAC.hpp"
#include "Panic.hpp"

namespace pse {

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
}

} // pse