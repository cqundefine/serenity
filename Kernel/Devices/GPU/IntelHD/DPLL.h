/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Badge.h>
#include <AK/Error.h>
#include <AK/Noncopyable.h>
#include <AK/NonnullOwnPtr.h>
#include <AK/Optional.h>
#include <AK/Types.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel::IntelHD {

class Adapter;

class DPLL {
    AK_MAKE_NONCOPYABLE(DPLL);
    AK_MAKE_NONMOVABLE(DPLL);

public:
    static ErrorOr<NonnullOwnPtr<DPLL>> create(Badge<Adapter>, DPLL_CTRL2::DPLLValue dpll, MMIORegister<DPLL_CFGCR1> cfgcr1, MMIORegister<DPLL_CFGCR2> cfgcr2, MMIOFieldRef<bool, u32> hdmi_mode, MMIOFieldRef<bool, u32> ssc, MMIOFieldRef<DPLL_CTRL1::LinkRate, u32> link_rate, MMIOFieldRef<bool, u32> override, MMIOFieldRef<bool, u32> enable, MMIOFieldRef<bool, u32> lock)
    {
        return adopt_nonnull_own_or_enomem(new (nothrow) DPLL(dpll, cfgcr1, cfgcr2, hdmi_mode, ssc, link_rate, override, enable, lock));
    }

    ErrorOr<void> set_clock(u32 pixel_clock_in_khz, ConnectorType type);

    bool used() const { return m_used; }
    void set_used(bool used) { m_used = used; }

    DPLL_CTRL2::DPLLValue dpll_value() const { return m_dpll; }

private:
    DPLL(DPLL_CTRL2::DPLLValue dpll, MMIORegister<DPLL_CFGCR1> cfgcr1, MMIORegister<DPLL_CFGCR2> cfgcr2, MMIOFieldRef<bool, u32> hdmi_mode, MMIOFieldRef<bool, u32> ssc, MMIOFieldRef<DPLL_CTRL1::LinkRate, u32> link_rate, MMIOFieldRef<bool, u32> override, MMIOFieldRef<bool, u32> enable, MMIOFieldRef<bool, u32> lock)
        : m_dpll(dpll)
        , m_cfgcr1(cfgcr1)
        , m_cfgcr2(cfgcr2)
        , m_hdmi_mode(hdmi_mode)
        , m_ssc(ssc)
        , m_link_rate(link_rate)
        , m_override(override)
        , m_enable(enable)
        , m_lock(lock)
    {
    }

    bool m_used { false };

    DPLL_CTRL2::DPLLValue m_dpll;

    MMIORegister<DPLL_CFGCR1> m_cfgcr1;
    MMIORegister<DPLL_CFGCR2> m_cfgcr2;

    MMIOFieldRef<bool, u32> m_hdmi_mode;
    MMIOFieldRef<bool, u32> m_ssc;
    MMIOFieldRef<DPLL_CTRL1::LinkRate, u32> m_link_rate;
    MMIOFieldRef<bool, u32> m_override;

    MMIOFieldRef<bool, u32> m_enable;
    MMIOFieldRef<bool, u32> m_lock;
};

}
