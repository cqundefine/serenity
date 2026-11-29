/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ScopeGuard.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>
#include <Kernel/Devices/GPU/IntelHD/DDI.h>
#include <Kernel/Devices/GPU/IntelHD/GMBUS.h>
#include <Kernel/Library/IOWaits.h>

namespace Kernel::IntelHD {

void DDI::choose_clock(DPLL& dpll)
{
    m_used_dpll = dpll;

    m_clock_select.set(dpll.dpll_value());
    m_select_override.set(true);
}

void DDI::set_enabled(bool enabled, Optional<DisplayPort::LinkInformation> link_info) const
{
    auto buf_ctl = DDI_BUF_CTL::Enable::value(enabled);
    if (m_connector_info.type != ConnectorType::HDMI && enabled) {
        VERIFY(link_info.has_value());
        // FIXME: Actually figure out the the VSwing and PreEmphasis values
        buf_ctl |= DDI_BUF_CTL::DPPortWidthSelection::value(to_underlying(link_info->lane_count) - 1) | DDI_BUF_CTL::DPVSwingEmphasisSelection::value(0b0000);
    }
    m_registers.modify_reg<DDI_CTL::BUF_CTL>(buf_ctl);

    if (m_connector_info.type != ConnectorType::HDMI)
        m_registers.modify_reg<DDI_CTL::DP_TP_CTL>(DP_TP_CTL::TransportEnable::value(enabled), DP_TP_CTL::TransportMode::value(DP_TP_CTL::TransportModeValue::SST), DP_TP_CTL::EnhancedFramingEnable::value(false));

    m_clock_disable.set(!enabled);
}

static ErrorOr<u8> gmbus_pin_from_vbt_ddc_pin(u8 vbt_ddc_pin)
{
    // FIXME: This is only correct for a Gen 9 GPUs with with a Tiger Lake PCH
    //        What should we actually do here?
    switch (vbt_ddc_pin) {
    case 1:
        return 2;
    case 2:
        return 9;
    case 3:
        return 10;
    default:
        dbgln("IntelHD: VBT DDC pin {} has no GMBUS pin on this platform", vbt_ddc_pin);
        return ENOTSUP;
    }
}

ErrorOr<NonnullOwnPtr<I2C::Controller>> DDI::create_i2c_controller(MMIORegion mmio)
{
    if (m_connector_info.type == ConnectorType::HDMI) {
        u8 pin = TRY(gmbus_pin_from_vbt_ddc_pin(m_connector_info.vbt_ddc_pin));
        return adopt_nonnull_own_or_enomem(new (nothrow) I2COverGMBUS(pin, mmio));
    }

    return adopt_nonnull_own_or_enomem(new (nothrow) DisplayPort::I2COverAUXController(*this));
}

ErrorOr<void> DDI::set_display_port_training_pattern(DisplayPort::TrainingPatternSet::TrainingPattern pattern) const
{
    if (m_connector_info.type == ConnectorType::HDMI)
        return ENOTSUP;

    auto training_pattern = [](DisplayPort::TrainingPatternSet::TrainingPattern pattern) -> ErrorOr<DP_TP_CTL::DPLinkTrainingEnableValue> {
        switch (pattern) {
        case DisplayPort::TrainingPatternSet::TrainingPattern::TPS1:
            return DP_TP_CTL::DPLinkTrainingEnableValue::TrainingPattern1;
        case DisplayPort::TrainingPatternSet::TrainingPattern::TPS2:
            return DP_TP_CTL::DPLinkTrainingEnableValue::TrainingPattern2;
        case DisplayPort::TrainingPatternSet::TrainingPattern::TPS3:
            return DP_TP_CTL::DPLinkTrainingEnableValue::TrainingPattern3;
        case DisplayPort::TrainingPatternSet::TrainingPattern::TPS4:
            return ENOTSUP;
        default:
            VERIFY_NOT_REACHED();
        }
    };

    m_registers.modify_reg<DDI_CTL::DP_TP_CTL>(DP_TP_CTL::DPLinkTrainingEnable::value(TRY(training_pattern(pattern))));
    return {};
}

ErrorOr<void> DDI::finish_display_port_training() const
{
    if (m_connector_info.type == ConnectorType::HDMI)
        return ENOTSUP;

    m_registers.modify_reg<DDI_CTL::DP_TP_CTL>(DP_TP_CTL::DPLinkTrainingEnable::value(DP_TP_CTL::DPLinkTrainingEnableValue::Idle));
    TRY(wait_for_fields(m_registers.reg<DDI_CTL::DP_TP_STATUS>(), 2000, DP_TP_STATUS::MinIdlesSent::value(true)));
    m_registers.modify_reg<DDI_CTL::DP_TP_CTL>(DP_TP_CTL::DPLinkTrainingEnable::value(DP_TP_CTL::DPLinkTrainingEnableValue::Normal));
    return {};
}

ErrorOr<ByteBuffer> DDI::aux_transfer(ReadonlyBytes data) const
{
    if (m_connector_info.type == ConnectorType::HDMI)
        return ENOTSUP;

    VERIFY(data.size() > 0 && data.size() <= 20);

    m_registers.write_reg<DDI_CTL::MUTEX>(DDI_AUX_MUTEX::MutexEnable::value(true));

    bool mutex_acquired = false;
    ScopeGuard release_mutex = [&] {
        m_registers.write_reg<DDI_CTL::MUTEX>(DDI_AUX_MUTEX::MutexStatus::value(mutex_acquired));
    };

    if (m_registers.reg<DDI_CTL::MUTEX>().get<DDI_AUX_MUTEX::MutexStatus>()) {
        microseconds_delay(500);
        TRY(wait_for_fields(m_registers.reg<DDI_CTL::MUTEX>(), 1000, DDI_AUX_MUTEX::MutexStatus::value(false)));
    }
    mutex_acquired = true;

    TRY(wait_for_fields(m_registers.reg<DDI_CTL::CTL>(), 10000, DDI_AUX_CTL::SendBusy::value(false)));

    Array<u32, 5> data_reg {};
    for (size_t i = 0; i < data.size(); i++)
        data_reg[i / sizeof(u32)] |= static_cast<u32>(data[i]) << (3 - (i % sizeof(u32))) * 8;

    for (size_t i = 0; i < data_reg.size(); i++)
        m_registers.array<DDI_CTL::DATA>()[i].write_raw(data_reg[i]);

    m_registers.write_reg<DDI_CTL::CTL>(
        DDI_AUX_CTL::SendBusy::value(true),
        DDI_AUX_CTL::Done::value(true),
        DDI_AUX_CTL::TimeOutError::value(true),
        DDI_AUX_CTL::ReceiveError::value(true),
        DDI_AUX_CTL::TimeOutTimer::value(DDI_AUX_CTL::TimeOutTimerValue::_1600us),
        DDI_AUX_CTL::MessageSize::value(data.size()),
        DDI_AUX_CTL::FastWakeSyncPulseCount::value(17),
        DDI_AUX_CTL::SyncPulseCount::value(31));

    TRY(wait_for_fields(m_registers.reg<DDI_CTL::CTL>(), 10000, DDI_AUX_CTL::SendBusy::value(false)));

    auto status = m_registers.reg<DDI_CTL::CTL>().value();
    m_registers.write_reg<DDI_CTL::CTL>(
        DDI_AUX_CTL::Done::value(true),
        DDI_AUX_CTL::TimeOutError::value(true),
        DDI_AUX_CTL::ReceiveError::value(true));

    if (status.get<DDI_AUX_CTL::TimeOutError>()) {
        dbgln("IntelHD: AUX transfer timed out, control={:#x}", status.raw());
        return ETIMEDOUT;
    }

    if (status.get<DDI_AUX_CTL::ReceiveError>() || !status.get<DDI_AUX_CTL::Done>()) {
        dbgln("IntelHD: AUX transfer failed, control={:#x}", status.raw());
        return EIO;
    }

    auto received_bytes = status.get<DDI_AUX_CTL::MessageSize>();
    if (received_bytes == 0 || received_bytes > 20)
        return EIO;

    ByteBuffer received_data = TRY(ByteBuffer::create_uninitialized(received_bytes));
    for (size_t i = 0; i < received_bytes; i += 4) {
        u32 value = m_registers.array<DDI_CTL::DATA>()[i / sizeof(u32)].raw();
        for (size_t b = 0; b < min(static_cast<size_t>(4), received_bytes - i); b++)
            received_data[i + b] = static_cast<u8>(value >> ((3 - b) * 8));
    }

    return received_data;
}

}
