/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Types.h>
#include <Kernel/Devices/GPU/DisplayPort/AUX.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel::DisplayPort {

struct DCPDBackend {
    using IndexType = u32;
    struct Context {
        AUXController& aux_controller;
    };

    template<typename Storage>
    ALWAYS_INLINE static Storage read(Context const& context, IndexType ptr)
    {
        static_assert(SameAs<Storage, u8>);
        Storage value;
        context.aux_controller.read_dpcd(ptr, Bytes { &value, sizeof(value) }).release_value_but_fixme_should_propagate_errors();
        return value;
    }

    template<typename Storage>
    ALWAYS_INLINE static void write(Context const& context, IndexType ptr, Storage value)
    {
        static_assert(SameAs<Storage, u8>);
        context.aux_controller.write_dpcd(ptr, ReadonlyBytes { &value, sizeof(value) }).release_value_but_fixme_should_propagate_errors();
    }
};

template<typename Layout>
using DCPDRegister = Register<Layout, DCPDBackend>;

using DCPDRegion = IORegion<DCPDBackend>;

enum class LinkRate : u8 {
    RBR = 0x06,
    HBR = 0x0A,
    HBR2 = 0x14,
    HBR3 = 0x1E,
};

u32 link_rate_to_khz(LinkRate link_rate);

enum class LaneCount : u8 {
    One = 0x01,
    Two = 0x02,
    Four = 0x04,
};

struct LinkInformation {
    LinkRate link_rate;
    LaneCount lane_count;
};

struct DPCDRevision : RegisterDescription<DPCDRevision, 0x00000, u8> {
    using Revision = Field<DPCDRevision, 0, 8, u8>;
};

// 8b/10b_MAX_LINK_RATE
struct MaxLinkRate : RegisterDescription<MaxLinkRate, 0x00001, u8> {
    using MaxLinkRateValue = Field<MaxLinkRate, 0, 8, LinkRate>;
};

// MAX_LANE_COUNT
struct MaxLaneCount : RegisterDescription<MaxLaneCount, 0x00002, u8> {
    using LaneCount = Field<MaxLaneCount, 0, 5, LaneCount>;
    using PostLtAdjReqSupported = Field<MaxLaneCount, 5, 1, bool>;
    using TPS3Supported = Field<MaxLaneCount, 6, 1, bool>;
    using EnchancedFrameCapSupported = Field<MaxLaneCount, 7, 1, bool>;
};

// LINK_BW_SET
struct LinkBandwidthSet : RegisterDescription<LinkBandwidthSet, 0x00100, u8> {
    using LinkRateValue = Field<LinkBandwidthSet, 0, 8, LinkRate>;
};

// LANE_COUNT_SET
struct LaneCountSet : RegisterDescription<LaneCountSet, 0x00101, u8> {
    using LaneCount = Field<LaneCountSet, 0, 5, LaneCount>;
    using PostLtAdjReqGranted = Field<LaneCountSet, 5, 1, bool>;
    using EnchancedFramingEnable = Field<LaneCountSet, 7, 1, bool>;
};

// TRAINING_PATTERN_SET
struct TrainingPatternSet : RegisterDescription<TrainingPatternSet, 0x00102, u8> {
    enum class TrainingPattern : u8 {
        Disabled = 0b0000,
        TPS1 = 0b0001,
        TPS2 = 0b0010,
        TPS3 = 0b0011,
        TPS4 = 0b1000,
    };
    using Pattern = Field<TrainingPatternSet, 0, 4, TrainingPattern>;

    using RecoveredClockOutputEnable = Field<TrainingPatternSet, 4, 1, bool>;
    using ScramblerDisable = Field<TrainingPatternSet, 5, 1, bool>;

    enum class SymbolErrorCountSelect : u8 {
        DisparityAndIllegalSymbolErrors = 0b00,
        DisparityErrorsOnly = 0b01,
        IllegalSymbolErrorsOnly = 0b10,
    };
    using SymbolErrorCount = Field<TrainingPatternSet, 6, 2, SymbolErrorCountSelect>;
};

struct TrainingLaneSet {
    using Storage = u8;

    using VoltageSwing = Field<TrainingLaneSet, 0, 2, u8>;
    using MaxSwingReached = Field<TrainingLaneSet, 2, 1, bool>;
    using PreEmphasis = Field<TrainingLaneSet, 3, 2, u8>;
    using MaxPreEmphasisReached = Field<TrainingLaneSet, 5, 1, bool>;
};

// TRAINING_LANE0_SET
using TrainingLane0Set = RegisterDescription<TrainingLaneSet, 0x00103>;
// TRAINING_LANE1_SET
using TrainingLane1Set = RegisterDescription<TrainingLaneSet, 0x00104>;

// LANE0_1_STATUS
struct Lane01Status : RegisterDescription<Lane01Status, 0x00202, u8> {
    using Lane0CRDone = Field<Lane01Status, 0, 1, bool>;
    using Lane0ChannelEQDone = Field<Lane01Status, 1, 1, bool>;
    using Lane0SymbolLocked = Field<Lane01Status, 2, 1, bool>;

    using Lane1CRDone = Field<Lane01Status, 4, 1, bool>;
    using Lane1ChannelEQDone = Field<Lane01Status, 5, 1, bool>;
    using Lane1SymbolLocked = Field<Lane01Status, 6, 1, bool>;
};

// LANE2_3_STATUS
struct Lane23Status : RegisterDescription<Lane23Status, 0x00203, u8> {
    using Lane2CRDone = Field<Lane23Status, 0, 1, bool>;
    using Lane2ChannelEQDone = Field<Lane23Status, 1, 1, bool>;
    using Lane2SymbolLocked = Field<Lane23Status, 2, 1, bool>;

    using Lane3CRDone = Field<Lane23Status, 4, 1, bool>;
    using Lane3ChannelEQDone = Field<Lane23Status, 5, 1, bool>;
    using Lane3SymbolLocked = Field<Lane23Status, 6, 1, bool>;
};

// LANE_ALIGN_STATUS_UPDATED
struct LaneAlignStatusUpdated : RegisterDescription<LaneAlignStatusUpdated, 0x00204, u8> {
    using InterlaneAlignDone = Field<LaneAlignStatusUpdated, 0, 1, bool>;
    using PostLtAdjReqInProgress = Field<LaneAlignStatusUpdated, 1, 1, bool>;
    using DownstreamPortStatusChanged = Field<LaneAlignStatusUpdated, 6, 1, bool>;
    using LinkStatusUpdated = Field<LaneAlignStatusUpdated, 7, 1, bool>;
};

// SET_POWER_STATE
struct SetPower : RegisterDescription<SetPower, 0x00600, u8> {
    using PowerState = Field<SetPower, 0, 3, u8>;
    using SetDNDeviceDPPower5V = Field<SetPower, 5, 1, bool>;
    using SetDNDeviceDPPower12V = Field<SetPower, 6, 1, bool>;
    using SetDNDeviceDPPower18V = Field<SetPower, 7, 1, bool>;
};

}
