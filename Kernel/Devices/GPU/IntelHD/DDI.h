/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Badge.h>
#include <AK/ByteBuffer.h>
#include <AK/Noncopyable.h>
#include <AK/NonnullOwnPtr.h>
#include <AK/Span.h>
#include <AK/StringView.h>
#include <Kernel/Bus/I2C/Controller/Controller.h>
#include <Kernel/Devices/GPU/DisplayPort/AUX.h>
#include <Kernel/Devices/GPU/DisplayPort/DCPD.h>
#include <Kernel/Devices/GPU/DisplayPort/LinkTraning.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>
#include <Kernel/Devices/GPU/IntelHD/DPLL.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Devices/GPU/IntelHD/VBT.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel::IntelHD {

class Adapter;

class DDI : public DisplayPort::LinkTrainable {
    AK_MAKE_NONCOPYABLE(DDI);
    AK_MAKE_DEFAULT_MOVABLE(DDI);

public:
    static ErrorOr<NonnullOwnPtr<DDI>> create(Badge<Adapter>, StringView name, ConnectorInfo info, TRANS_CLK_SEL::DDIValue ddi_clk_sel, TRANS_DDI_FUNC_CTL::DDIValue ddi_func_select, MMIORegisterGroup<DDI_CTL> registers, MMIOFieldRef<bool, u32> clock_disable, MMIOFieldRef<DPLL_CTRL2::DPLLValue, u32> clock_select, MMIOFieldRef<bool, u32> select_override)
    {
        return adopt_nonnull_own_or_enomem(new (nothrow) DDI(name, info, ddi_clk_sel, ddi_func_select, registers, clock_disable, clock_select, select_override));
    }

    TRANS_CLK_SEL::DDIValue ddi_clk_sel() const { return m_ddi_clk_sel; }
    TRANS_DDI_FUNC_CTL::DDIValue ddi_func_select() const { return m_ddi_func_select; }

    void choose_clock(DPLL& dpll);
    void set_enabled(bool enabled, Optional<DisplayPort::LinkInformation> link_info = {}) const;

    ErrorOr<NonnullOwnPtr<I2C::Controller>> create_i2c_controller(MMIORegion mmio);

    virtual ErrorOr<void> set_display_port_training_pattern(DisplayPort::TrainingPatternSet::TrainingPattern pattern) const override;
    virtual ErrorOr<void> finish_display_port_training() const override;

    virtual ErrorOr<ByteBuffer> aux_transfer(ReadonlyBytes data) const override;

    StringView name() const { return m_name; }
    ConnectorType type() const { return m_connector_info.type; }
    Optional<DPLL&> used_dpll() const { return m_used_dpll; }

private:
    DDI(StringView name, ConnectorInfo info, TRANS_CLK_SEL::DDIValue ddi_clk_sel, TRANS_DDI_FUNC_CTL::DDIValue ddi_func_select, MMIORegisterGroup<DDI_CTL> registers, MMIOFieldRef<bool, u32> clock_disable, MMIOFieldRef<DPLL_CTRL2::DPLLValue, u32> clock_select, MMIOFieldRef<bool, u32> select_override)
        : m_name(name)
        , m_connector_info(info)
        , m_ddi_clk_sel(ddi_clk_sel)
        , m_ddi_func_select(ddi_func_select)
        , m_registers(registers)
        , m_clock_disable(clock_disable)
        , m_clock_select(clock_select)
        , m_select_override(select_override)
    {
    }

    StringView m_name;
    ConnectorInfo m_connector_info;

    TRANS_CLK_SEL::DDIValue m_ddi_clk_sel;
    TRANS_DDI_FUNC_CTL::DDIValue m_ddi_func_select;
    MMIORegisterGroup<DDI_CTL> m_registers;

    MMIOFieldRef<bool, u32> m_clock_disable;
    MMIOFieldRef<DPLL_CTRL2::DPLLValue, u32> m_clock_select;
    MMIOFieldRef<bool, u32> m_select_override;

    Optional<DPLL&> m_used_dpll;
};

}
