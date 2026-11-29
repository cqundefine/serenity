/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/StringView.h>
#include <Kernel/Devices/GPU/DisplayConnector.h>
#include <Kernel/Devices/GPU/IntelHD/GGTT.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>

namespace Kernel::IntelHD {

class Plane {
    AK_MAKE_NONCOPYABLE(Plane);
    AK_MAKE_DEFAULT_MOVABLE(Plane);

public:
    Plane(StringView name, MMIORegisterGroup<PLANE> registers)
        : m_name(name)
        , m_registers(registers)
    {
    }

    void enable(ModeSetting const& mode, size_t framebuffer) const;
    void disable() const;

    ErrorOr<void> reserve_used_regions(GGTT& ggtt) const;

private:
    StringView m_name;

    MMIORegisterGroup<PLANE> m_registers;
};

}
