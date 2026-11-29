/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/ByteBuffer.h>
#include <AK/Types.h>
#include <Kernel/Bus/I2C/Controller/Controller.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel::DisplayPort {

struct LinkInformation;

constexpr size_t AUX_HEADER_SIZE = 4;
constexpr size_t MAX_AUX_PAYLOAD_SIZE = 16;

class AUXController {
public:
    virtual ~AUXController() = default;

    virtual ErrorOr<ByteBuffer> aux_transfer(ReadonlyBytes data) const = 0;

    ErrorOr<void> read_dpcd(u32 address, Bytes data) const;
    ErrorOr<void> write_dpcd(u32 address, ReadonlyBytes data) const;

    LinkInformation get_max_display_port_link();
    void set_display_port_link(LinkInformation const& link_info);
};

class I2COverAUXController : public I2C::Controller {
public:
    I2COverAUXController(AUXController& aux_controller)
        : m_aux_controller(aux_controller)
    {
    }

    virtual ErrorOr<void> do_transfers(Span<I2C::Transfer>) override;

private:
    AUXController& m_aux_controller;
};

}
