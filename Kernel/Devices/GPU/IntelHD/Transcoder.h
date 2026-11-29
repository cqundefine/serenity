/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Array.h>
#include <Kernel/Devices/GPU/DisplayConnector.h>
#include <Kernel/Devices/GPU/DisplayPort/DCPD.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>
#include <Kernel/Devices/GPU/IntelHD/DDI.h>
#include <Kernel/Devices/GPU/IntelHD/GGTT.h>
#include <Kernel/Devices/GPU/IntelHD/Plane.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel::IntelHD {

class Adapter;

class Transcoder {
    AK_MAKE_NONCOPYABLE(Transcoder);
    AK_MAKE_NONMOVABLE(Transcoder);

public:
    Transcoder(Adapter& adapter, StringView name, Array<NonnullOwnPtr<Plane>, 3> planes, MMIORegisterGroup<TRANS> registers, MMIORegister<TRANS_CLK_SEL> clock_select, MMIORegisterGroup<CUR> cursor_registers, MMIORegister<PIPE_SRCSZ> pipe_srcsz)
        : m_adapter(adapter)
        , m_name(name)
        , m_planes(move(planes))
        , m_registers(registers)
        , m_clock_select(clock_select)
        , m_cursor_registers(cursor_registers)
        , m_pipe_srcsz(pipe_srcsz)
    {
    }

    ErrorOr<void> enable(DDI const& ddi, ModeSetting const& mode, ConnectorType type, Optional<DisplayPort::LinkInformation> link_information, size_t framebuffer) const;
    ErrorOr<void> disable() const;

    ErrorOr<void> reserve_used_regions(GGTT& ggtt) const;

    bool used() const { return m_used; }
    void set_used(bool used) { m_used = used; }

    Array<NonnullOwnPtr<Plane>, 3> const& planes() const { return m_planes; }

private:
    ErrorOr<void> set_enabled(bool enabled) const;

    Adapter& m_adapter;
    StringView m_name;

    bool m_used { false };

    Array<NonnullOwnPtr<Plane>, 3> m_planes;

    MMIORegisterGroup<TRANS> m_registers;
    MMIORegister<TRANS_CLK_SEL> m_clock_select;
    MMIORegisterGroup<CUR> m_cursor_registers;
    MMIORegister<PIPE_SRCSZ> m_pipe_srcsz;
};

}
