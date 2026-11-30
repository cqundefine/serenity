/*
 * Copyright (c) 2021, Idan Horowitz <idan.horowitz@serenityos.org>
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/EnumBits.h>
#include <AK/Types.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel {

enum class RTL8168Register : u16 {
    CFG9346 = 0x50,

    PHYAccess = 0x60,

    PHYStatus = 0x6C,

    IBCR0 = 0xF8,
    IBCR2 = 0xF9,
    IBISR0 = 0xFB,

    TXStart_8125 = 0x90,
};

using MACAddressRegister = RegisterArrayDescription<u8, 0x00, 6>;

using MulticastAddress0 = RegisterDescription<u32, 0x08>;
using MulticastAddress4 = RegisterDescription<u32, 0x0C>;

using TXAddressLow = RegisterDescription<u32, 0x20>;
using TXAddressHigh = RegisterDescription<u32, 0x24>;

struct Interrupts {
    using Storage = u32;

    using SystemError = Field<Interrupts, 15, 1, bool>;
    using RXFIFOOverflow = Field<Interrupts, 6, 1, bool>;
    using LinkChange = Field<Interrupts, 5, 1, bool>;
    using RXOverflow = Field<Interrupts, 4, 1, bool>;
    using TXError = Field<Interrupts, 3, 1, bool>;
    using TXOK = Field<Interrupts, 2, 1, bool>;
    using RXError = Field<Interrupts, 1, 1, bool>;
    using RXOK = Field<Interrupts, 0, 1, bool>;
};

using InterruptMask = RegisterDescription<u16, 0x3C>;
using InterruptStatus = RegisterDescription<u16, 0x3E>;

using InterruptMask8125 = RegisterDescription<u32, 0x38>;
using InterruptStatus8125 = RegisterDescription<u32, 0x3C>;

struct Command : RegisterDescription<Command, 0x37> {
    using Storage = u8;

    using Stop = Field<Command, 7, 1, bool>;
    using Reset = Field<Command, 4, 1, bool>;
    using RXEnable = Field<Command, 3, 1, bool>;
    using TXEnable = Field<Command, 2, 1, bool>;
};

struct TXStart : RegisterDescription<TXStart, 0x38> {
    using Storage = u8;
    using Start = Field<TXStart, 6, 1, bool>;
};

struct TXConfig : RegisterDescription<TXConfig, 0x40> {
    using Storage = u32;

    enum class InterFrameGapValue : u8 {
        Default = 0b11,
    };
    using InterFrameGap = Field<TXConfig, 24, 2, InterFrameGapValue>;

    using Empty = Field<TXConfig, 11, 1, bool>;

    enum class MaxDMABurstSizeValue : u8 {
        _16Bytes = 0b000,
        _32Bytes = 0b001,
        _64Bytes = 0b010,
        _128Bytes = 0b011,
        _256Bytes = 0b100,
        _512Bytes = 0b101,
        _1024Bytes = 0b110,
        Unlimited = 0b111,
    };
    using MaxDMABurstSize = Field<TXConfig, 8, 3, MaxDMABurstSizeValue>;
};

struct RXConfig : RegisterDescription<RXConfig, 0x44> {
    using Storage = u32;

    using FetchDefault8125 = Field<RXConfig, 30, 1, bool>;

    using _128IntEnable = Field<RXConfig, 15, 1, bool>;
    using MultiEnable = Field<RXConfig, 14, 1, bool>;

    enum class RXFIFOThresholdValue : u8 {
        _64Bytes = 0b010,
        _128Bytes = 0b011,
        _256Bytes = 0b100,
        _512Bytes = 0b101,
        _1024Bytes = 0b110,
        NoRXThreshold = 0b111,
    };
    using RXFIFOThreshold = Field<RXConfig, 13, 3, RXFIFOThresholdValue>;

    using EarlyOff = Field<RXConfig, 11, 1, bool>;
    using PauseSlot = Field<RXConfig, 11, 1, bool>;

    enum class MaxDMABurstSizeValue : u8 {
        _16Bytes = 0b000,
        _32Bytes = 0b001,
        _64Bytes = 0b010,
        _128Bytes = 0b011,
        _256Bytes = 0b100,
        _512Bytes = 0b101,
        _1024Bytes = 0b110,
        Unlimited = 0b111,
    };
    using MaxDMABurstSize = Field<RXConfig, 8, 3, MaxDMABurstSizeValue>;

    using AcceptError = Field<RXConfig, 5, 1, bool>;
    using AcceptRunt = Field<RXConfig, 4, 1, bool>;
    using AcceptBroadcast = Field<RXConfig, 3, 1, bool>;
    using AcceptMulticast = Field<RXConfig, 2, 1, bool>;
    using AcceptPhysicalMatch = Field<RXConfig, 1, 1, bool>;
    using AcceptAll = Field<RXConfig, 0, 1, bool>;
};

enum CFG9346 : u8 {
    EEM0 = 1 << 6,
    EEM1 = 1 << 7,
    Unlock = EEM0 | EEM1,
};
AK_ENUM_BITWISE_OPERATORS(CFG9346);

struct Config1 : RegisterDescription<Config1, 0x52> {
    using Storage = u8;
    using Unknown = Field<Config1, 5, 1, bool>;
    using SpeedDown = Field<Config1, 4, 1, bool>;
};

struct Config2 : RegisterDescription<Config2, 0x53> {
    using Storage = u8;
    using ClockRequestEnable = Field<Config2, 7, 1, bool>;
};

struct Config3 : RegisterDescription<Config3, 0x54> {
    using Storage = u8;
    using ReadyToL23 = Field<Config3, 1, 1, bool>;
    using BeaconEnable = Field<Config3, 0, 1, bool>;
};

struct Config4 : RegisterDescription<Config4, 0x55> {
    using Storage = u8;
    using Reserved = Field<Config4, 0, 8, u8>;
};

struct Config5 : RegisterDescription<Config5, 0x56> {
    using Storage = u8;
    using SPIEnable = Field<Config5, 3, 1, bool>;
    using ASPMEnable = Field<Config5, 0, 1, bool>;
};

struct MultipleInterrupt : RegisterDescription<MultipleInterrupt, 0x5C> {
    using Storage = u16;
    using Unknown = Field<MultipleInterrupt, 0, 12, u16>;
};

constexpr u32 PHY_FLAG = 1u << 31;

using CSIData = RegisterDescription<u32, 0x64>;
using CSIAddress = RegisterDescription<u32, 0x68>;

constexpr u32 CSI_FLAG = 1u << 31;
constexpr u32 CSI_BYTE_ENABLE = 0xF000;
constexpr u32 CSI_FUNC_NIC = 0x20000;
constexpr u32 CSI_FUNC_NIC2 = 0x10000;

constexpr u32 CSI_ACCESS_1 = 0x17000000;
constexpr u32 CSI_ACCESS_2 = 0x27000000;

enum PHYStatus : u32 {
    Speed10000MF = 1 << 14,
    Speed5000MF = 1 << 12,
    Speed2500MF = 1 << 10,
    Speed1000MF = 1 << 4,
    Speed100 = 1 << 3,
    Speed10 = 1 << 2,
    LinkStatus = 1 << 1,
    FullDuplex = 1 << 0,
};
AK_ENUM_BITWISE_OPERATORS(PHYStatus);

struct MACDebug : RegisterDescription<MACDebug, 0x6D> {
    using Storage = u8;
    using Unknown = Field<MACDebug, 7, 1, bool>;
};

struct GPIO : RegisterDescription<GPIO, 0x6E> {
    using Storage = u8;
    using Enable = Field<GPIO, 0, 1, bool>;
};

struct PMCH : RegisterDescription<PMCH, 0x6F> {
    using Storage = u8;
    using Unknown = Field<PMCH, 6, 2, u8>;
};

using ERIData = RegisterDescription<u32, 0x70>;
using ERIAddress = RegisterDescription<u32, 0x74>;

constexpr u32 ERI_FLAG = 0x80000000;
constexpr u32 ERI_MASK_0001 = 0x1000;
constexpr u32 ERI_MASK_0011 = 0x3000;
constexpr u32 ERI_MASK_0100 = 0x4000;
constexpr u32 ERI_MASK_0101 = 0x5000;
constexpr u32 ERI_MASK_1111 = 0xF000;
constexpr u32 ERI_EXGMAC = 0x0;

using EPHYAccess = RegisterDescription<u32, 0x80>;
constexpr u32 EPHY_FLAG = 1u << 31;

using OCPData = RegisterDescription<u32, 0xB0>;
using OCPAddress = RegisterDescription<u32, 0xB4>;
using GPHYOCP = RegisterDescription<u32, 0xB8>;

constexpr u32 OCP_FLAG = 0x80000000;
constexpr u32 OCP_STANDARD_PHY_BASE = 0xA400;

struct DLLPR : RegisterDescription<DLLPR, 0xD0> {
    using Storage = u8;
    using TX10MPSEnable = Field<DLLPR, 7, 1, bool>;
    using PFMEnable = Field<DLLPR, 6, 1, bool>;
};

struct Debug : RegisterDescription<Debug, 0xD1> {
    using Storage = u8;
    using FixNAK2 = Field<Debug, 4, 1, bool>;
    using FixNAK1 = Field<Debug, 3, 1, bool>;
    using Unknown = Field<Debug, 1, 2, u8>;
};

struct MCU : RegisterDescription<MCU, 0xD3> {
    using Storage = u8;

    using NowIsOOB = Field<MCU, 7, 1, bool>;
    using TXEmpty = Field<MCU, 5, 1, bool>;
    using RXEmpty = Field<MCU, 4, 1, bool>;
    using LinkListReady = Field<MCU, 1, 1, bool>;
};

using ReceiveMaximumSize = RegisterDescription<u16, 0xDA>;

struct CPlusCommand : RegisterDescription<CPlusCommand, 0xE0> {
    using Storage = u16;
    using EnableBist = Field<CPlusCommand, 15, 1, bool>;
    using MacDBGOOE = Field<CPlusCommand, 14, 1, bool>;
    using ForceHalfDuplex = Field<CPlusCommand, 12, 1, bool>;
    using ForceRXFlowEnable = Field<CPlusCommand, 11, 1, bool>;
    using ForceTXFlowEnable = Field<CPlusCommand, 10, 1, bool>;
    using CXPL_DBG_SEL = Field<CPlusCommand, 9, 1, bool>;
    using ASF = Field<CPlusCommand, 8, 1, bool>;
    using PacketControlDisable = Field<CPlusCommand, 7, 1, bool>;
    using VLANStrip = Field<CPlusCommand, 6, 1, bool>;
    using VerifyChecksum = Field<CPlusCommand, 5, 1, bool>;
    using Unknown = Field<CPlusCommand, 0, 1, bool>;
};

using InterruptModeration = RegisterDescription<u16, 0xE2>;

using RXAddressLow = RegisterDescription<u32, 0xE4>;
using RXAddressHigh = RegisterDescription<u32, 0xE8>;

using MaxTXPacketSize = RegisterDescription<u8, 0xEC>;
constexpr u8 MTPS_JUMBO = 0x3F;

struct Misc : RegisterDescription<Misc, 0xF0> {
    using Storage = u32;

    using PWMEnable = Field<Misc, 22, 1, bool>;
    using RXDVGateEnable = Field<Misc, 19, 1, bool>;
};

struct Misc1 : RegisterDescription<Misc1, 0xF2> {
    using Storage = u8;
    using PFMD3ColdEnable = Field<Misc1, 6, 1, bool>;
};

using INT_CFG0_8125 = RegisterDescription<u8, 0x34>;
using INT_CFG1_8125 = RegisterDescription<u16, 0x7A>;
using RSS_CTRL_8125 = RegisterDescription<u32, 0x4500>;
using Q_NUM_CTRL_8125 = RegisterDescription<u16, 0x4800>;

constexpr u8 PHY_REG_BMCR = 0x00;
constexpr u8 PHY_REG_ANAR = 0x4;
constexpr u8 PHY_REG_GBCR = 0x9;

constexpr u16 BMCR_RESET = 0x8000;
constexpr u16 BMCR_SPEED_0 = 0x2000;
constexpr u16 BMCR_AUTO_NEGOTIATE = 0x1000;
constexpr u16 BMCR_RESTART_AUTO_NEGOTIATE = 0x200;
constexpr u16 BMCR_DUPLEX = 0x100;
constexpr u16 BMCR_SPEED_1 = 0x40;

constexpr u16 ADVERTISE_10_HALF = 0x20;
constexpr u16 ADVERTISE_10_FULL = 0x40;
constexpr u16 ADVERTISE_100_HALF = 0x80;
constexpr u16 ADVERTISE_100_FULL = 0x100;
constexpr u16 ADVERTISE_PAUSE_CAP = 0x400;
constexpr u16 ADVERTISE_PAUSE_ASYM = 0x800;

constexpr u16 ADVERTISE_1000_HALF = 0x100;
constexpr u16 ADVERTISE_1000_FULL = 0x200;

}
