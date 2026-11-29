/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Bus/I2C/Controller/Controller.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel::IntelHD {

class I2COverGMBUS : public I2C::Controller {
public:
    I2COverGMBUS(u8 ddc_pin, MMIORegion region);

    virtual ErrorOr<void> do_transfers(Span<I2C::Transfer>) override;

private:
    ErrorOr<void> read_chunk(u8 address, Bytes data, Optional<u8> index) const;
    ErrorOr<void> write_chunk(u8 address, ReadonlyBytes data) const;

    enum class GMBUSWait {
        NotActive,
        WaitPhase,
        HardwareReady,
    };
    ErrorOr<void> wait_for_gmbus(GMBUSWait wait) const;

    u8 m_ddc_pin;

    MMIORegister<GMBUS0> m_gmbus0;
    MMIORegister<GMBUS1> m_gmbus1;
    MMIORegister<GMBUS2> m_gmbus2;
    MMIORegister<u32> m_gmbus3;
};

}
