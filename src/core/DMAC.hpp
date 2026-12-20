//
// Created by Eric Xue on 10/15/26.
//

#ifndef SHARKPSX_DMAC_HPP
#define SHARKPSX_DMAC_HPP

#include "types.hpp"
#include "BitField.hpp"
#include "DMADevice.hpp"
#include "MMIODevice.hpp"

namespace pse {
class Bus;


class DMAC : public MMIODevice {
public:
    DMAC(Bus* m_bus, DMADevice* gpu);
    u32 read(u32 offset) override;
    void write(u32 offset, u32 val) override;

    void tick();

private:
    Bus* m_bus;

    union ChannelCtl {
        u32 val;

        b32<0> dir;
        b32<1> incr;
        b32<8> conf1;
        bf32<9, 10> sync_mode;
        bf32<16, 18> chop_dma_sz;
        bf32<20, 22> chop_cpu_sz;
        b32<24> start;
        b32<28> force_start;
        b32<29> pause;
        b32<30> snoop;
    };

    struct Channel {
        u32 addr;
        Pack16_32 block;
        ChannelCtl ctl;
    };

    std::array<Channel, 7> m_channels{};
    std::array<DMADevice*, 7> m_devs{};

    bool channel_ready(usize id);

    s32 first_channel();

    void transf_unit(s32 ch);

    bool transf_list_node(s32 ch);

    bool transf_block(s32 ch);

    union Ctl {
        u32 val;
    };

    u32 ctl_get_prior(u32 id);
    bool ctl_get_en(u32 id);

    Ctl m_ctl{0x07654321};

    union Interrupt {
        u32 val;

        bf32<0, 6> trigger_on;
        b32<15> bus_err;
        bf32<16, 22> int_mask;
        b32<23> master_en;
        bf32<24, 30> interr;
        b32<31> master_interr;
    };

    Interrupt m_interrupt{0};

    u32& offset_to_channel(u32 offset);
};
} // pse

#endif //SHARKPSX_DMAC_HPP
