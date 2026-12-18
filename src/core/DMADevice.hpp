//
// Created by Eric Xue on 12/17/26.
//

#ifndef SHARKPSX_DMADEVICE_HPP
#define SHARKPSX_DMADEVICE_HPP
#include "types.hpp"

namespace pse {
class DMADevice {
public:
    virtual bool dma_read_rdy() const = 0;
    virtual bool dma_write_rdy() const = 0;

    virtual u32 dma_read() = 0;
    virtual void dma_write(u32 val) = 0;

    virtual ~DMADevice() = default;
};
};
#endif //SHARKPSX_DMADEVICE_HPP
