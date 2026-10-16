//
// Created by Eric Xue on 10/15/26.
//

#ifndef SHARKPSX_DMAC_HPP
#define SHARKPSX_DMAC_HPP

#include "types.hpp"
#include "BitField.hpp"
#include "MMIODevice.hpp"

namespace pse {
class DMAC : public MMIODevice {
public:
    DMAC();
    u32 read(u32 offset) override;
    void write(u32 offset, u32 val) override;

private:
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

    union Ctl {
        u32 val;

        bf32<0, 2> prior0;
        b32<3> men0;
        bf32<4, 6> prior1;
        b32<5> men1;
        bf32<6, 8> prior2;
        b32<7> men2;
        bf32<8, 10> prior3;
        b32<9> men3;
        bf32<10, 12> prior4;
        b32<11> men4;
        bf32<12, 14> prior5;
        b32<13> men5;
        bf32<14, 16> prior6;
        b32<15> men6;
    };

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
