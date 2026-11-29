/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Arch/Delay.h>
#include <Kernel/Devices/GPU/DisplayPort/LinkTraning.h>
#include <Kernel/Library/IOWaits.h>

namespace Kernel::DisplayPort {

ErrorOr<void> LinkTrainable::train_display_port_link()
{
    auto dcpd = DisplayPort::DCPDRegion(0, { *this });

    auto tps3_supported = dcpd.reg<DisplayPort::MaxLaneCount>().get<DisplayPort::MaxLaneCount::TPS3Supported>();
    dbgln("TPS3 Supported: {}", tps3_supported);

    // Sinks may be in D3 and ignore training until woken up.
    if (dcpd.reg<DisplayPort::DPCDRevision>().get<DisplayPort::DPCDRevision::Revision>() >= 0x11) {
        dcpd.write_reg<DisplayPort::SetPower>(DisplayPort::SetPower::PowerState::value(1));
        microseconds_delay(1000);
    }

    TRY(set_display_port_training_pattern(TrainingPatternSet::TrainingPattern::TPS1));

    microseconds_delay(1000);

    dcpd.write_reg<DisplayPort::TrainingPatternSet>(DisplayPort::TrainingPatternSet::Pattern::value(DisplayPort::TrainingPatternSet::TrainingPattern::TPS1), DisplayPort::TrainingPatternSet::ScramblerDisable::value(true));
    // TODO: Adjust VSWING and PREEMPH.
    dcpd.write_reg<DisplayPort::TrainingLane0Set>(DisplayPort::TrainingLaneSet::VoltageSwing::value(0));
    dcpd.write_reg<DisplayPort::TrainingLane1Set>(DisplayPort::TrainingLaneSet::VoltageSwing::value(0));

    TRY(wait_for_fields(dcpd.reg<DisplayPort::Lane01Status>(), 100000, DisplayPort::Lane01Status::Lane0CRDone::value(true), DisplayPort::Lane01Status::Lane1CRDone::value(true)));

    if (tps3_supported) {
        TRY(set_display_port_training_pattern(TrainingPatternSet::TrainingPattern::TPS3));
        dcpd.write_reg<DisplayPort::TrainingPatternSet>(DisplayPort::TrainingPatternSet::Pattern::value(DisplayPort::TrainingPatternSet::TrainingPattern::TPS3), DisplayPort::TrainingPatternSet::ScramblerDisable::value(true));
    } else {
        TRY(set_display_port_training_pattern(TrainingPatternSet::TrainingPattern::TPS2));
        dcpd.write_reg<DisplayPort::TrainingPatternSet>(DisplayPort::TrainingPatternSet::Pattern::value(DisplayPort::TrainingPatternSet::TrainingPattern::TPS2), DisplayPort::TrainingPatternSet::ScramblerDisable::value(true));
    }

    microseconds_delay(1000);

    TRY(wait_for_fields(dcpd.reg<DisplayPort::Lane01Status>(), 100000, DisplayPort::Lane01Status::Lane0CRDone::value(true), DisplayPort::Lane01Status::Lane0ChannelEQDone::value(true), DisplayPort::Lane01Status::Lane0SymbolLocked::value(true), DisplayPort::Lane01Status::Lane1CRDone::value(true), DisplayPort::Lane01Status::Lane1ChannelEQDone::value(true), DisplayPort::Lane01Status::Lane1SymbolLocked::value(true)));
    TRY(wait_for_fields(dcpd.reg<DisplayPort::LaneAlignStatusUpdated>(), 100000, DisplayPort::LaneAlignStatusUpdated::InterlaneAlignDone::value(true)));

    dcpd.write_reg<DisplayPort::TrainingPatternSet>(DisplayPort::TrainingPatternSet::Pattern::value(DisplayPort::TrainingPatternSet::TrainingPattern::Disabled), DisplayPort::TrainingPatternSet::ScramblerDisable::value(false));

    TRY(finish_display_port_training());
    return {};
}

}
