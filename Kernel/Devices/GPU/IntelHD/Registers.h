/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Library/IORegion.h>

namespace Kernel::IntelHD {

struct FUSE_STATUS : RegisterDescription<FUSE_STATUS, 0x42000> {
    using Storage = u32;

    using FuseDownloadStatus = Field<FUSE_STATUS, 31, 1, bool>;

    using PG0DistributionStatus = Field<FUSE_STATUS, 27, 1, bool>;
    using PG1DistributionStatus = Field<FUSE_STATUS, 26, 1, bool>;
    using PG2DistributionStatus = Field<FUSE_STATUS, 25, 1, bool>;
};

struct DBUF_CTL : RegisterDescription<DBUF_CTL, 0x45008> {
    using Storage = u32;

    using DBUFPowerRequest = Field<DBUF_CTL, 31, 1, bool>;
    using DBUFPowerState = Field<DBUF_CTL, 30, 1, bool>;
};

struct PWR_WELL_CTL {
    using Storage = u32;

    using PowerWell2Request = Field<PWR_WELL_CTL, 31, 1, bool>;
    using PowerWell2State = Field<PWR_WELL_CTL, 30, 1, bool>;
    using PowerWell1Request = Field<PWR_WELL_CTL, 29, 1, bool>;
    using PowerWell1State = Field<PWR_WELL_CTL, 28, 1, bool>;

    using DDI_D_IOPowerRequest = Field<PWR_WELL_CTL, 9, 1, bool>;
    using DDI_D_IOPowerState = Field<PWR_WELL_CTL, 8, 1, bool>;
    using DDI_C_IOPowerRequest = Field<PWR_WELL_CTL, 7, 1, bool>;
    using DDI_C_IOPowerState = Field<PWR_WELL_CTL, 6, 1, bool>;
    using DDI_B_IOPowerRequest = Field<PWR_WELL_CTL, 5, 1, bool>;
    using DDI_B_IOPowerState = Field<PWR_WELL_CTL, 4, 1, bool>;
    using DDI_A_E_IOPowerRequest = Field<PWR_WELL_CTL, 3, 1, bool>;
    using DDI_A_E_IOPowerState = Field<PWR_WELL_CTL, 2, 1, bool>;

    using MiscIOPowerRequest = Field<PWR_WELL_CTL, 1, 1, bool>;
    using MiscIOPowerState = Field<PWR_WELL_CTL, 0, 1, bool>;
};

using PWR_WELL_CTL1 = RegisterDescription<PWR_WELL_CTL, 0x45400>;
using PWR_WELL_CTL2 = RegisterDescription<PWR_WELL_CTL, 0x45404>;

struct CDCLK_CTL : RegisterDescription<CDCLK_CTL, 0x46000> {
    using Storage = u32;

    enum class CDFrequencySelectValue : u8 {
        _450Or432MHz = 0b00,
        _540Mhz = 0b01,
        _337_5Or308_57Mhz = 0b10,
        _675Or617_14Mhz = 0b11,
    };

    using CDFrequencySelect = Field<CDCLK_CTL, 26, 2, CDFrequencySelectValue>;

    using SSAPrechargeEnable = Field<CDCLK_CTL, 16, 1, bool>;

    enum class CDFrequencyDecimalValue : u16 {
        _308_57MHz = 0b01001100111,
        _337_5MHz = 0b01010100001,
        _432MHz = 0b01101011110,
        _450MHz = 0b01110000010,
        _540MHz = 0b10000110110,
        _617_14MHz = 0b10011010000,
        _675MHz = 0b10101000100,
    };

    using CDFrequencyDecimal = Field<CDCLK_CTL, 0, 11, CDFrequencyDecimalValue>;
};

struct NDE_RSTWRN_OPT : RegisterDescription<NDE_RSTWRN_OPT, 0x46408> {
    using Storage = u32;

    using RST_PCH_HandshakeEnable = Field<NDE_RSTWRN_OPT, 4, 1, bool>;
};

struct LCPLL1_CTL : RegisterDescription<LCPLL1_CTL, 0x46010> {
    using Storage = u32;

    using PLLEnable = Field<LCPLL1_CTL, 31, 1, bool>;
    using PLLLock = Field<LCPLL1_CTL, 30, 1, bool>;
};

struct LCPLL2_CTL : RegisterDescription<LCPLL2_CTL, 0x46014> {
    using Storage = u32;

    using PLLEnable = Field<LCPLL2_CTL, 31, 1, bool>;
};

struct WRPLL_CTL {
    using Storage = u32;

    using PLLEnable = Field<WRPLL_CTL, 31, 1, bool>;
};

using WRPLL1_CTL = RegisterDescription<WRPLL_CTL, 0x46040>;
using WRPLL2_CTL = RegisterDescription<WRPLL_CTL, 0x46060>;

struct TRANS_CLK_SEL {
    using Storage = u32;

    enum class DDIValue : u8 {
        Disabled = 0b000,
        DDI_B = 0b010,
        DDI_C = 0b011,
        DDI_D = 0b100,
        DDI_E = 0b101,
    };
    using TranscoderClockSelect = Field<TRANS_CLK_SEL, 29, 3, DDIValue>;
};

using TRANS_CLK_SEL_A = RegisterDescription<TRANS_CLK_SEL, 0x46140>;
using TRANS_CLK_SEL_B = RegisterDescription<TRANS_CLK_SEL, 0x46144>;
using TRANS_CLK_SEL_C = RegisterDescription<TRANS_CLK_SEL, 0x46148>;

struct DP_TP_CTL {
    using Storage = u32;

    using TransportEnable = Field<DP_TP_CTL, 31, 1, bool>;

    enum TransportModeValue : u8 {
        SST = 0b0,
        MST = 0b1,
    };
    using TransportMode = Field<DP_TP_CTL, 27, 1, TransportModeValue>;

    using ForceACT = Field<DP_TP_CTL, 25, 1, bool>;
    using EnhancedFramingEnable = Field<DP_TP_CTL, 18, 1, bool>;

    enum DPLinkTrainingEnableValue : u8 {
        TrainingPattern1 = 0b000,
        TrainingPattern2 = 0b001,
        Idle = 0b010,
        Normal = 0b011,
        TrainingPattern3 = 0b100,
    };
    using DPLinkTrainingEnable = Field<DP_TP_CTL, 8, 3, DPLinkTrainingEnableValue>;

    using AlternateSR = Field<DP_TP_CTL, 6, 1, bool>;
};

using DP_TP_CTL_E = RegisterDescription<DP_TP_CTL, 0x64440>;

struct DDI_BUF_CTL {
    using Storage = u32;

    using Enable = Field<DDI_BUF_CTL, 31, 1, bool>;
    using DPVSwingEmphasisSelection = Field<DDI_BUF_CTL, 24, 4, u8>;
    using PortReversal = Field<DDI_BUF_CTL, 16, 1, bool>;
    using IdleStatus = Field<DDI_BUF_CTL, 7, 1, bool>;
    using DDIALaneCapabilityControl = Field<DDI_BUF_CTL, 4, 1, bool>;
    using DPPortWidthSelection = Field<DDI_BUF_CTL, 1, 3, u8>;
    using InitDisplayDetected = Field<DDI_BUF_CTL, 0, 1, bool>;
};

struct DDI_AUX_CTL {
    using Storage = u32;

    using SendBusy = Field<DDI_AUX_CTL, 31, 1, bool>;
    using Done = Field<DDI_AUX_CTL, 30, 1, bool>;
    using InterruptOnDone = Field<DDI_AUX_CTL, 29, 1, bool>;
    using TimeOutError = Field<DDI_AUX_CTL, 28, 1, bool>;

    enum class TimeOutTimerValue : u8 {
        _600us = 0b01,
        _800us = 0b10,
        _1600us = 0b11,
    };
    using TimeOutTimer = Field<DDI_AUX_CTL, 26, 2, TimeOutTimerValue>;

    using ReceiveError = Field<DDI_AUX_CTL, 25, 1, bool>;
    using MessageSize = Field<DDI_AUX_CTL, 20, 5, u8>;
    using FastWakeSyncPulseCount = Field<DDI_AUX_CTL, 5, 5, u8>;
    using SyncPulseCount = Field<DDI_AUX_CTL, 0, 5, u8>;
};

struct DDI_AUX_MUTEX {
    using Storage = u32;

    using MutexEnable = Field<DDI_AUX_MUTEX, 31, 1, bool>;
    using MutexStatus = Field<DDI_AUX_MUTEX, 30, 1, bool>;
};

struct DP_TP_STATUS {
    using Storage = u32;

    using IdleLinkFrameStatus = Field<DP_TP_STATUS, 27, 1, bool>;
    using ActiveLinkFrameStatus = Field<DP_TP_STATUS, 26, 1, bool>;
    using MinIdlesSent = Field<DP_TP_STATUS, 25, 1, bool>;
    using ACTSentStatus = Field<DP_TP_STATUS, 24, 1, bool>;
    using ModeStatus = Field<DP_TP_STATUS, 23, 1, bool>;
    using StreamsEnabled = Field<DP_TP_STATUS, 16, 2, u8>;
    using PayloandMappingVC2 = Field<DP_TP_STATUS, 8, 2, u8>;
    using PayloandMappingVC1 = Field<DP_TP_STATUS, 4, 2, u8>;
    using PayloandMappingVC0 = Field<DP_TP_STATUS, 0, 2, u8>;
};

using DP_TP_STATUS_E = RegisterDescription<DP_TP_STATUS, 0x64444>;

struct DDI_CTL {
    using BUF_CTL = RegisterDescription<DDI_BUF_CTL, 0x00000>;
    using CTL = RegisterDescription<DDI_AUX_CTL, 0x00010>;
    using DATA = RegisterArrayDescription<u32, 0x00014, 20>;
    using MUTEX = RegisterDescription<DDI_AUX_MUTEX, 0x0002C>;
    using DP_TP_CTL = RegisterDescription<DP_TP_CTL, 0x00040>;
    using DP_TP_STATUS = RegisterDescription<DP_TP_STATUS, 0x00044>;
};

using DDI_CTL_A = RegisterGroupDescription<DDI_CTL, 0x64000>;
using DDI_CTL_B = RegisterGroupDescription<DDI_CTL, 0x64100>;
using DDI_CTL_C = RegisterGroupDescription<DDI_CTL, 0x64200>;
using DDI_CTL_D = RegisterGroupDescription<DDI_CTL, 0x64300>;

struct DPLL_CFGCR1 {
    using Storage = u32;

    using FrequencyEnable = Field<DPLL_CFGCR1, 31, 1, bool>;
    using DCOFraction = Field<DPLL_CFGCR1, 9, 15>;
    using DCOInteger = Field<DPLL_CFGCR1, 0, 9>;
};

using DPLL1_CFGCR1 = RegisterDescription<DPLL_CFGCR1, 0x6C040>;
using DPLL2_CFGCR1 = RegisterDescription<DPLL_CFGCR1, 0x6C048>;
using DPLL3_CFGCR1 = RegisterDescription<DPLL_CFGCR1, 0x6C050>;

struct DPLL_CFGCR2 {
    using Storage = u32;

    using QDivRatio = Field<DPLL_CFGCR2, 8, 8>;
    using QDivMode = Field<DPLL_CFGCR2, 7, 1, bool>;

    enum class KDivValue : u8 {
        _5 = 0b00,
        _2 = 0b01,
        _3 = 0b10,
        _1 = 0b11,
    };
    using KDiv = Field<DPLL_CFGCR2, 5, 2, KDivValue>;

    enum class PDivValue : u8 {
        _1 = 0b000,
        _2 = 0b001,
        _3 = 0b010,
        _7 = 0b100,
    };
    using PDiv = Field<DPLL_CFGCR2, 2, 3, PDivValue>;

    enum class CentralFrequencyValue : u8 {
        _9600MHz = 0b00,
        _9000MHz = 0b01,
        _8400MHz = 0b11,
    };
    using CentralFrequency = Field<DPLL_CFGCR2, 0, 2, CentralFrequencyValue>;
};

using DPLL1_CFGCR2 = RegisterDescription<DPLL_CFGCR2, 0x6C044>;
using DPLL2_CFGCR2 = RegisterDescription<DPLL_CFGCR2, 0x6C04C>;
using DPLL3_CFGCR2 = RegisterDescription<DPLL_CFGCR2, 0x6C054>;

struct DPLL_CTRL1 : RegisterDescription<DPLL_CTRL1, 0x6C058, u32> {
    enum class LinkRate : u8 {
        _2700MHz = 0b000,
        _1350MHz = 0b001,
        _810MHz = 0b010,
        _1620MHz = 0b011,
        _1080MHz = 0b100,
        _2160MHz = 0b101,
    };

    using DPLL3HDMIMode = Field<DPLL_CTRL1, 23, 1, bool>;
    using DPLL3SSC = Field<DPLL_CTRL1, 22, 1, bool>;
    using DPLL3LinkRate = Field<DPLL_CTRL1, 19, 3, LinkRate>;
    using DPLL3Override = Field<DPLL_CTRL1, 18, 1, bool>;

    using DPLL2HDMIMode = Field<DPLL_CTRL1, 17, 1, bool>;
    using DPLL2SSC = Field<DPLL_CTRL1, 16, 1, bool>;
    using DPLL2LinkRate = Field<DPLL_CTRL1, 13, 3, LinkRate>;
    using DPLL2Override = Field<DPLL_CTRL1, 12, 1, bool>;

    using DPLL1HDMIMode = Field<DPLL_CTRL1, 11, 1, bool>;
    using DPLL1SSC = Field<DPLL_CTRL1, 10, 1, bool>;
    using DPLL1LinkRate = Field<DPLL_CTRL1, 7, 3, LinkRate>;
    using DPLL1Override = Field<DPLL_CTRL1, 6, 1, bool>;

    using DPLL0LinkRate = Field<DPLL_CTRL1, 1, 3, LinkRate>;
    using DPLL0Override = Field<DPLL_CTRL1, 0, 1, bool>;
};

struct DPLL_CTRL2 : RegisterDescription<DPLL_CTRL2, 0x6C05C, u32> {
    using DDIEClockOff = Field<DPLL_CTRL2, 19, 1, bool>;
    using DDIDClockOff = Field<DPLL_CTRL2, 18, 1, bool>;
    using DDICClockOff = Field<DPLL_CTRL2, 17, 1, bool>;
    using DDIBClockOff = Field<DPLL_CTRL2, 16, 1, bool>;
    using DDIAClockOff = Field<DPLL_CTRL2, 15, 1, bool>;

    enum class DPLLValue : u8 {
        DPLL0 = 0b00,
        DPLL1 = 0b01,
        DPLL2 = 0b10,
        DPLL3 = 0b11,
    };

    using DDIEClockSelect = Field<DPLL_CTRL2, 13, 2, DPLLValue>;
    using DDIESelectOverride = Field<DPLL_CTRL2, 12, 1, bool>;
    using DDIDClockSelect = Field<DPLL_CTRL2, 10, 2, DPLLValue>;
    using DDIDSelectOverride = Field<DPLL_CTRL2, 9, 1, bool>;
    using DDICClockSelect = Field<DPLL_CTRL2, 7, 2, DPLLValue>;
    using DDICSelectOverride = Field<DPLL_CTRL2, 6, 1, bool>;
    using DDIBClockSelect = Field<DPLL_CTRL2, 4, 2, DPLLValue>;
    using DDIBSelectOverride = Field<DPLL_CTRL2, 3, 1, bool>;
    using DDIAClockSelect = Field<DPLL_CTRL2, 1, 2, DPLLValue>;
    using DDIASelectOverride = Field<DPLL_CTRL2, 0, 1, bool>;
};

struct DPLL_STATUS : RegisterDescription<DPLL_STATUS, 0x6C060, u32> {
    using DPLL3SEMDone = Field<DPLL_STATUS, 28, 1, bool>;
    using DPLL3Lock = Field<DPLL_STATUS, 24, 1, bool>;

    using DPLL2SEMDone = Field<DPLL_STATUS, 20, 1, bool>;
    using DPLL2Lock = Field<DPLL_STATUS, 16, 1, bool>;

    using DPLL1SEMDone = Field<DPLL_STATUS, 12, 1, bool>;
    using DPLL1Lock = Field<DPLL_STATUS, 8, 1, bool>;

    using DPLL0SEMDone = Field<DPLL_STATUS, 4, 1, bool>;
    using DPLL0Lock = Field<DPLL_STATUS, 0, 1, bool>;
};

struct TRANS_CONF {
    using Storage = u32;

    using TranscoderEnable = Field<TRANS_CONF, 31, 1, bool>;
    using TranscoderState = Field<TRANS_CONF, 30, 1, bool>;

    enum class InterlacedModeValue : u8 {
        PFPD = 0b00,
        PFID = 0b01,
        IFID = 0b11,
    };
    using InterlacedMode = Field<TRANS_CONF, 21, 2, InterlacedModeValue>;
};

using TRANS_CONF_WD0 = RegisterDescription<TRANS_CONF, 0x7E008>;
using TRANS_CONF_EDP = RegisterDescription<TRANS_CONF, 0x7F008>;

struct TRANS_TOTAL {
    using Storage = u32;

    using Total = Field<TRANS_TOTAL, 16, 13, u16>;
    using Active = Field<TRANS_TOTAL, 0, 13, u16>;
};

using TRANS_HTOTAL_WD0 = RegisterDescription<TRANS_TOTAL, 0x6E000>;
using TRANS_HTOTAL_EDP = RegisterDescription<TRANS_TOTAL, 0x6F000>;

using TRANS_VTOTAL_WD0 = RegisterDescription<TRANS_TOTAL, 0x6E00C>;
using TRANS_VTOTAL_EDP = RegisterDescription<TRANS_TOTAL, 0x6F00C>;

struct TRANS_BLANK {
    using Storage = u32;

    using BlankEnd = Field<TRANS_BLANK, 16, 13, u16>;
    using BlankStart = Field<TRANS_BLANK, 0, 13, u16>;
};

using TRANS_HBLANK_EDP = RegisterDescription<TRANS_BLANK, 0x6F004>;

using TRANS_VBLANK_EDP = RegisterDescription<TRANS_BLANK, 0x6F010>;

struct TRANS_SYNC {
    using Storage = u32;

    using SyncEnd = Field<TRANS_SYNC, 16, 13, u16>;
    using SyncStart = Field<TRANS_SYNC, 0, 13, u16>;
};

using TRANS_HSYNC_EDP = RegisterDescription<TRANS_SYNC, 0x6F008>;

using TRANS_VSYNC_EDP = RegisterDescription<TRANS_SYNC, 0x6F014>;

struct PIPE_SRCSZ {
    using Storage = u32;

    using Horizontal = Field<PIPE_SRCSZ, 16, 13, u16>;
    using Vertical = Field<PIPE_SRCSZ, 0, 12, u16>;
};

using PIPE_SRCSZ_A = RegisterDescription<PIPE_SRCSZ, 0x6001C>;
using PIPE_SRCSZ_B = RegisterDescription<PIPE_SRCSZ, 0x6101C>;
using PIPE_SRCSZ_C = RegisterDescription<PIPE_SRCSZ, 0x6201C>;

struct TRANS_DDI_FUNC_CTL {
    using Storage = u32;

    using Enable = Field<TRANS_DDI_FUNC_CTL, 31, 1, bool>;

    enum class DDIValue : u8 {
        Disabled = 0b000,
        DDI_B = 0b001,
        DDI_C = 0b010,
        DDI_D = 0b011,
        DDI_E = 0b100,
    };
    using DDISelect = Field<TRANS_DDI_FUNC_CTL, 28, 3, DDIValue>;

    enum class DDIModeSelectValue : u8 {
        HDMI = 0b000,
        DVI = 0b001,
        DP_SST = 0b010,
        DP_MST = 0b011,
    };
    using DDIModeSelect = Field<TRANS_DDI_FUNC_CTL, 24, 3, DDIModeSelectValue>;

    enum class BitsPerColorValue : u8 {
        _8Bits = 0b000,
        _10Bits = 0b001,
        _6Bits = 0b010,
        _12Bits = 0b011,
    };
    using BitsPerColor = Field<TRANS_DDI_FUNC_CTL, 20, 3, BitsPerColorValue>;

    using PortSyncModeMasterSelect = Field<TRANS_DDI_FUNC_CTL, 18, 2, u8>;
    using SyncPolarity = Field<TRANS_DDI_FUNC_CTL, 16, 2, u8>;
    using PortSyncModeEnable = Field<TRANS_DDI_FUNC_CTL, 15, 1, bool>;

    using EDPInputSelect = Field<TRANS_DDI_FUNC_CTL, 12, 3, u8>;
    using DPVCPayloadAllocate = Field<TRANS_DDI_FUNC_CTL, 8, 1, bool>;

    using DPPortWidthSelection = Field<TRANS_DDI_FUNC_CTL, 1, 3, u8>;
};

using TRANS_DDI_FUNC_CTL_EDP = RegisterDescription<TRANS_DDI_FUNC_CTL, 0x6F400>;

struct DATAM {
    using Storage = u32;

    using TUSize = Field<DATAM, 25, 6, u8>;
    using DataM = Field<DATAM, 0, 24, u32>;
};

using TRANS_DATAM1_EDP = RegisterDescription<DATAM, 0x6F030>;

struct DATAN {
    using Storage = u32;
    using DataN = Field<DATAN, 0, 24, u32>;
};

using TRANS_DATAN1_EDP = RegisterDescription<DATAN, 0x6F034>;

struct LINKM {
    using Storage = u32;
    using LinkM = Field<LINKM, 0, 24, u32>;
};

using TRANS_LINKM1_EDP = RegisterDescription<LINKM, 0x6F040>;

struct LINKN {
    using Storage = u32;
    using LinkN = Field<LINKN, 0, 24, u32>;
};

using TRANS_LINKN1_EDP = RegisterDescription<LINKN, 0x6F044>;

struct TRANS_MSA_MISC {
    using Storage = u32;

    using MSAMisc1 = Field<TRANS_MSA_MISC, 8, 8, u8>;
    using MSAMisc0 = Field<TRANS_MSA_MISC, 0, 8, u8>;
};

struct TRANS {
    using HTOTAL = RegisterDescription<TRANS_TOTAL, 0x00000>;
    using HBLANK = RegisterDescription<TRANS_BLANK, 0x00004>;
    using HSYNC = RegisterDescription<TRANS_SYNC, 0x00008>;
    using VTOTAL = RegisterDescription<TRANS_TOTAL, 0x0000C>;
    using VBLANK = RegisterDescription<TRANS_BLANK, 0x00010>;
    using VSYNC = RegisterDescription<TRANS_SYNC, 0x00014>;
    using DATAM = RegisterDescription<DATAM, 0x00030>;
    using DATAN = RegisterDescription<DATAN, 0x00034>;
    using LINKM = RegisterDescription<LINKM, 0x00040>;
    using LINKN = RegisterDescription<LINKN, 0x00044>;
    using DDI_FUNC_CTL = RegisterDescription<TRANS_DDI_FUNC_CTL, 0x00400>;
    using MSA_MISC = RegisterDescription<TRANS_MSA_MISC, 0x00410>;
    using CONF = RegisterDescription<TRANS_CONF, 0x10008>;
};

using TRANS_A = RegisterGroupDescription<TRANS, 0x60000>;
using TRANS_B = RegisterGroupDescription<TRANS, 0x61000>;
using TRANS_C = RegisterGroupDescription<TRANS, 0x62000>;

struct CUR_CTL {
    using Storage = u32;

    using GammaEnable = Field<CUR_CTL, 26, 1, bool>;
    using PipeCSCEnable = Field<CUR_CTL, 24, 1, bool>;
    using AllowDoubleBufferUpdateDisable = Field<CUR_CTL, 23, 1, bool>;

    using Rotation180 = Field<CUR_CTL, 15, 1, bool>;
    using TrickleFeedEnable = Field<CUR_CTL, 14, 1, bool>;

    using ForceAlphaPlaneSelect = Field<CUR_CTL, 10, 2, u8>;
    using ForceAlphaValue = Field<CUR_CTL, 8, 2, u8>;

    using CursorModeSelect = Field<CUR_CTL, 0, 6, u8>;
};

struct CUR_BASE {
    using Storage = u32;
    using BaseAddress = Field<CUR_BASE, 12, 20, u32>;
};

struct CUR_SURFLIVE {
    using Storage = u32;
    using LiveSurfaceAddress = Field<CUR_SURFLIVE, 12, 20, u32>;
};

struct CUR {
    using CTL = RegisterDescription<CUR_CTL, 0x00>;
    using BASE = RegisterDescription<CUR_BASE, 0x04>;
    using SURFLIVE = RegisterDescription<CUR_SURFLIVE, 0x2C>;
};

using CUR_A = RegisterGroupDescription<CUR, 0x70080>;
using CUR_B = RegisterGroupDescription<CUR, 0x71080>;
using CUR_C = RegisterGroupDescription<CUR, 0x72080>;

struct PLANE_CTL {
    using Storage = u32;

    using PlaneEnable = Field<PLANE_CTL, 31, 1, bool>;
    using PipeGammaEnable = Field<PLANE_CTL, 30, 1, bool>;
    using RemoveYUVOffset = Field<PLANE_CTL, 29, 1, bool>;
    using YUVRangeCorrectionDisable = Field<PLANE_CTL, 28, 1, bool>;

    enum class PixelFormat : u8 {
        YUV_16_422 = 0b0000,
        NV12_YUV_420 = 0b0001,
        RGB_2_10_10_10 = 0b0010,
        RGB_8888 = 0b0100,
        RGB_16_16_16_16_FLOAT = 0b0110,
        YUV_32_444 = 0b1000,
        RGB_XRBIAS_10_10_10 = 0b1010,
        INDEXED_8 = 0b1100,
        RGB_5_6_5 = 0b1101,
    };
    using SourcePixelFormat = Field<PLANE_CTL, 24, 4, PixelFormat>;

    using PipeCSCEnable = Field<PLANE_CTL, 23, 1, bool>;

    enum class KeyEnableValue : u8 {
        Disable = 0b00,
        SourceKeyEnable = 0b01,
        DestinationKeyEnable = 0b10,
        SourceKeyWindowEnable = 0b11,
    };
    using KeyEnable = Field<PLANE_CTL, 21, 2, KeyEnableValue>;

    enum class RGBColorOrderValue : u8 {
        BGRX = 0b0,
        RGBX = 0b1,
    };
    using RGBColorOrder = Field<PLANE_CTL, 20, 1, RGBColorOrderValue>;

    using YUVToRGBCSCDisable = Field<PLANE_CTL, 19, 1, bool>;

    enum class YUVToRGBFormatValue : u8 {
        BT601 = 0b0,
        BT709 = 0b1,
    };
    using YUVToRGBFormat = Field<PLANE_CTL, 18, 1, YUVToRGBFormatValue>;

    enum class YUV422ByteOrderValue : u8 {
        YUYV = 0b00,
        UYVY = 0b01,
        YVYU = 0b10,
        VYUY = 0b11,
    };
    using YUV422ByteOrder = Field<PLANE_CTL, 16, 2, YUV422ByteOrderValue>;

    using RenderDecompression = Field<PLANE_CTL, 15, 1, bool>;
    using TrickleFeedEnable = Field<PLANE_CTL, 14, 1, bool>;
    using PlaneGammaDisable = Field<PLANE_CTL, 13, 1, bool>;

    enum class TiledSurfaceValue : u8 {
        Linear = 0b000,
        TileX = 0b001,
        TileYLegacy = 0b100,
        TileYF = 0b101,
    };
    using TiledSurface = Field<PLANE_CTL, 10, 3, TiledSurfaceValue>;

    using AsyncAddressUpdateEnable = Field<PLANE_CTL, 9, 1, bool>;
    using StereoSurfaceVblankMask = Field<PLANE_CTL, 6, 2, u8>;

    enum class AlphaModeValue : u8 {
        Disable = 0b00,
        EnableWithSWPremultiply = 0b10,
        EnableWithHWPremultiply = 0b11,
    };
    using AlphaMode = Field<PLANE_CTL, 4, 2, AlphaModeValue>;

    using AllowDoubleBufferUpdateDisable = Field<PLANE_CTL, 3, 1, bool>;

    enum class PlaneRotationValue : u8 {
        Disable = 0b00,
        Rotate90 = 0b01,
        Rotate180 = 0b10,
        Rotate270 = 0b11,
    };
    using PlaneRotation = Field<PLANE_CTL, 0, 2, PlaneRotationValue>;
};

struct PLANE_STRIDE {
    using Storage = u32;
    using Stride = Field<PLANE_STRIDE, 0, 10, u16>;
};

struct PLANE_POS {
    using Storage = u32;
    using YPosition = Field<PLANE_POS, 16, 12, u16>;
    using XPosition = Field<PLANE_POS, 0, 13, u16>;
};

struct PLANE_SIZE {
    using Storage = u32;
    using Height = Field<PLANE_SIZE, 16, 12, u16>;
    using Width = Field<PLANE_SIZE, 0, 13, u16>;
};

struct PLANE_SURF {
    using Storage = u32;
    using SurfaceBaseAddress = Field<PLANE_SURF, 12, 20, u32>;
    using RingFlipSource = Field<PLANE_SURF, 3, 1, bool>;
};

struct PLANE_OFFSET {
    using Storage = u32;

    using StartYPosition = Field<PLANE_OFFSET, 16, 12, u16>;
    using StartXPosition = Field<PLANE_OFFSET, 0, 13, u16>;
};

struct PLANE_SURFLIVE {
    using Storage = u32;

    using LiveSurfaceBaseAddress = Field<PLANE_SURFLIVE, 12, 20, u32>;
};

struct PLANE {
    using CTL = RegisterDescription<PLANE_CTL, 0x00>;
    using STRIDE = RegisterDescription<PLANE_STRIDE, 0x08>;
    using POS = RegisterDescription<PLANE_POS, 0x0C>;
    using SIZE = RegisterDescription<PLANE_SIZE, 0x10>;
    using SURF = RegisterDescription<PLANE_SURF, 0x1C>;
    using OFFSET = RegisterDescription<PLANE_OFFSET, 0x24>;
    using SURFLIVE = RegisterDescription<PLANE_SURFLIVE, 0x2C>;
    using LEFT_SURFLIVE = RegisterDescription<PLANE_SURFLIVE, 0x3C>;
    using AUX_OFFSET = RegisterDescription<PLANE_OFFSET, 0x44>;
};

using PLANE_1_A = RegisterGroupDescription<PLANE, 0x70180>;
using PLANE_2_A = RegisterGroupDescription<PLANE, 0x70280>;
using PLANE_3_A = RegisterGroupDescription<PLANE, 0x70380>;
using PLANE_1_B = RegisterGroupDescription<PLANE, 0x71180>;
using PLANE_2_B = RegisterGroupDescription<PLANE, 0x71280>;
using PLANE_3_B = RegisterGroupDescription<PLANE, 0x71380>;
using PLANE_1_C = RegisterGroupDescription<PLANE, 0x72180>;
using PLANE_2_C = RegisterGroupDescription<PLANE, 0x72280>;
using PLANE_3_C = RegisterGroupDescription<PLANE, 0x72380>;

struct SFUSE_STRAP : RegisterDescription<SFUSE_STRAP, 0xC2014, u32> {
    using DigitalPortBPresentStrap = Field<SFUSE_STRAP, 2, 1, bool>;
    using DigitalPortCPresentStrap = Field<SFUSE_STRAP, 1, 1, bool>;
    using DigitalPortDPresentStrap = Field<SFUSE_STRAP, 0, 1, bool>;
};

struct GMBUS0 : RegisterDescription<GMBUS0, 0xC5100, u32> {
    enum class RateSelectValue : u8 {
        _100KHz = 0b000,
        _500KHz = 0b001,
    };
    using RateSelect = Field<GMBUS0, 8, 3, RateSelectValue>;

    using ByteCountOverride = Field<GMBUS0, 6, 1, bool>;
    using DDCPin = Field<GMBUS0, 0, 3, u8>;
};

struct GMBUS1 : RegisterDescription<GMBUS1, 0xC5104, u32> {
    using SoftwareClearInterrupt = Field<GMBUS1, 31, 1, bool>;
    using SoftwareReady = Field<GMBUS1, 30, 1, bool>;
    using EnableTimeout = Field<GMBUS1, 29, 1, bool>;

    using BusCycleStop = Field<GMBUS1, 27, 1, bool>;
    using BusCycleIndex = Field<GMBUS1, 26, 1, bool>;
    using BusCycleWait = Field<GMBUS1, 25, 1, bool>;

    using TotalByteCount = Field<GMBUS1, 16, 9, u16>;
    using SlaveRegisterIndex = Field<GMBUS1, 8, 8, u8>;
    using SlaveAddress = Field<GMBUS1, 1, 7, u8>;
    using Direction = Field<GMBUS1, 0, 1, bool>;
};

struct GMBUS2 : RegisterDescription<GMBUS2, 0xC5108, u32> {
    using InUse = Field<GMBUS2, 15, 1, bool>;
    using HardwareWaitPhase = Field<GMBUS2, 14, 1, bool>;
    using SlaveStallTimeoutError = Field<GMBUS2, 13, 1, bool>;
    using GMBUSInterruptStatus = Field<GMBUS2, 12, 1, bool>;
    using HardwareReady = Field<GMBUS2, 11, 1, bool>;
    using Error = Field<GMBUS2, 10, 1, bool>;
    using Active = Field<GMBUS2, 9, 1, bool>;
    using CurrentByteCount = Field<GMBUS2, 0, 9, u16>;
};

using GMBUS3 = RegisterDescription<u32, 0xC510C>;

struct GMBUS4 : RegisterDescription<GMBUS4, 0xC5110, u32> {
    using InterruptMask = Field<GMBUS4, 0, 5, u8>;
};

struct GMBUS5 : RegisterDescription<GMBUS5, 0xC5120, u32> {
    using TwoByteIndexEnable = Field<GMBUS5, 31, 1, bool>;
    using TwoByteSlaveIndex = Field<GMBUS5, 0, 16, u16>;
};

struct GMCH {
    using Storage = u16;

    using GraphicsModeSelect = Field<GMCH, 8, 8, u8>;
    using GTTGraphicsMemorySize = Field<GMCH, 6, 2, u8>;
    using VersatileAccelerationModeEnable = Field<GMCH, 2, 1, bool>;
    using IGDVGADisable = Field<GMCH, 1, 1, bool>;
    using GGCLock = Field<GMCH, 0, 1, bool>;
};

}
