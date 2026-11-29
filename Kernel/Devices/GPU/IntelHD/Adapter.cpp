/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Checked.h>
#include <AK/NonnullOwnPtr.h>
#include <AK/ScopeGuard.h>
#include <AK/Vector.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Arch/MemoryFences.h>
#include <Kernel/Boot/BootInfo.h>
#include <Kernel/Bus/PCI/API.h>
#include <Kernel/Bus/PCI/BarMapping.h>
#include <Kernel/Devices/GPU/DisplayConnector.h>
#include <Kernel/Devices/GPU/DisplayPort/AUX.h>
#include <Kernel/Devices/GPU/EDIDHelper.h>
#include <Kernel/Devices/GPU/IntelHD/Adapter.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>
#include <Kernel/Devices/GPU/IntelHD/DPLL.h>
#include <Kernel/Devices/GPU/IntelHD/DisplayConnector.h>
#include <Kernel/Devices/GPU/IntelHD/GMBUS.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Library/IORegion.h>
#include <Kernel/Library/IOWaits.h>
#include <Kernel/Library/IOWindow.h>
#include <Kernel/Library/LockRefPtr.h>
#include <Kernel/Memory/AnonymousVMObject.h>
#include <Kernel/Memory/MemoryManager.h>
#include <LibEDID/EDID.h>

namespace Kernel::IntelHD {

ErrorOr<bool> Adapter::probe(PCI::DeviceIdentifier const& device_identifier)
{
    return device_identifier.hardware_id().vendor_id == 0x8086 && device_identifier.hardware_id().device_id == 0x9bc5;
}

ErrorOr<NonnullLockRefPtr<GPUDevice>> Adapter::create(PCI::DeviceIdentifier const& device_identifier)
{
    auto mmio = TRY(PCI::adopt_new_nonnull_own_bar_mapping<u8 volatile>(device_identifier, PCI::HeaderType0BaseRegister::BAR0, PCI::get_BAR_space_size(device_identifier, PCI::HeaderType0BaseRegister::BAR0)));
    dbgln("IntelHD MMIO address: {}", mmio.ptr());

    auto adapter = TRY(adopt_nonnull_lock_ref_or_enomem(new (nothrow) Adapter(device_identifier, move(mmio))));
    TRY(adapter->initialize());
    return adapter;
}

static constexpr size_t GGTT_OFFSET = 0x800000;

ErrorOr<void> Adapter::initialize()
{
    PCI::enable_bus_mastering(device_identifier());
    PCI::enable_memory_space(device_identifier());
    PCI::enable_io_space(device_identifier());

    TRY(discover_connectors());

    auto dpll_ctrl1 = m_region.reg<DPLL_CTRL1>();
    TRY(m_dplls.try_set(1, TRY(DPLL::create({}, DPLL_CTRL2::DPLLValue::DPLL1, m_region.reg<DPLL1_CFGCR1>(), m_region.reg<DPLL1_CFGCR2>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL1HDMIMode>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL1SSC>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL1LinkRate>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL1Override>(), m_region.reg<LCPLL2_CTL>().field<LCPLL2_CTL::PLLEnable>(), m_region.reg<DPLL_STATUS>().field<DPLL_STATUS::DPLL1Lock>()))));
    TRY(m_dplls.try_set(2, TRY(DPLL::create({}, DPLL_CTRL2::DPLLValue::DPLL2, m_region.reg<DPLL2_CFGCR1>(), m_region.reg<DPLL2_CFGCR2>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL2HDMIMode>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL2SSC>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL2LinkRate>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL2Override>(), m_region.reg<WRPLL1_CTL>().field<WRPLL_CTL::PLLEnable>(), m_region.reg<DPLL_STATUS>().field<DPLL_STATUS::DPLL2Lock>()))));
    TRY(m_dplls.try_set(3, TRY(DPLL::create({}, DPLL_CTRL2::DPLLValue::DPLL3, m_region.reg<DPLL3_CFGCR1>(), m_region.reg<DPLL3_CFGCR2>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL3HDMIMode>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL3SSC>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL3LinkRate>(), dpll_ctrl1.field<DPLL_CTRL1::DPLL3Override>(), m_region.reg<WRPLL2_CTL>().field<WRPLL_CTL::PLLEnable>(), m_region.reg<DPLL_STATUS>().field<DPLL_STATUS::DPLL3Lock>()))));

    auto dpll_ctrl2 = m_region.reg<DPLL_CTRL2>();
    TRY(m_ddis.try_set("B"sv, TRY(DDI::create({}, "B"sv, m_connectors.get("B"sv).release_value(), TRANS_CLK_SEL::DDIValue::DDI_B, TRANS_DDI_FUNC_CTL::DDIValue::DDI_B, m_region.group<DDI_CTL_B>(), dpll_ctrl2.field<DPLL_CTRL2::DDIBClockOff>(), dpll_ctrl2.field<DPLL_CTRL2::DDIBClockSelect>(), dpll_ctrl2.field<DPLL_CTRL2::DDIBSelectOverride>()))));
    TRY(m_ddis.try_set("C"sv, TRY(DDI::create({}, "C"sv, m_connectors.get("C"sv).release_value(), TRANS_CLK_SEL::DDIValue::DDI_C, TRANS_DDI_FUNC_CTL::DDIValue::DDI_C, m_region.group<DDI_CTL_C>(), dpll_ctrl2.field<DPLL_CTRL2::DDICClockOff>(), dpll_ctrl2.field<DPLL_CTRL2::DDICClockSelect>(), dpll_ctrl2.field<DPLL_CTRL2::DDICSelectOverride>()))));
    TRY(m_ddis.try_set("D"sv, TRY(DDI::create({}, "D"sv, m_connectors.get("D"sv).release_value(), TRANS_CLK_SEL::DDIValue::DDI_D, TRANS_DDI_FUNC_CTL::DDIValue::DDI_D, m_region.group<DDI_CTL_D>(), dpll_ctrl2.field<DPLL_CTRL2::DDIDClockOff>(), dpll_ctrl2.field<DPLL_CTRL2::DDIDClockSelect>(), dpll_ctrl2.field<DPLL_CTRL2::DDIDSelectOverride>()))));

    constexpr auto transcoder_names = to_array({ "A"sv, "B"sv, "C"sv });
    auto plane_groups = to_array({
        to_array({ m_region.group<PLANE_1_A>(), m_region.group<PLANE_2_A>(), m_region.group<PLANE_3_A>() }),
        to_array({ m_region.group<PLANE_1_B>(), m_region.group<PLANE_2_B>(), m_region.group<PLANE_3_B>() }),
        to_array({ m_region.group<PLANE_1_C>(), m_region.group<PLANE_2_C>(), m_region.group<PLANE_3_C>() }),
    });
    auto transcoder_groups = to_array({ m_region.group<TRANS_A>(), m_region.group<TRANS_B>(), m_region.group<TRANS_C>() });
    auto transcoder_clocks = to_array({ m_region.reg<TRANS_CLK_SEL_A>(), m_region.reg<TRANS_CLK_SEL_B>(), m_region.reg<TRANS_CLK_SEL_C>() });
    auto cursor_groups = to_array({ m_region.group<CUR_A>(), m_region.group<CUR_B>(), m_region.group<CUR_C>() });
    auto pipe_srcsz_regs = to_array({ m_region.reg<PIPE_SRCSZ_A>(), m_region.reg<PIPE_SRCSZ_B>(), m_region.reg<PIPE_SRCSZ_C>() });

    for (u32 pipe = 0; pipe < transcoder_names.size(); ++pipe) {
        Array<NonnullOwnPtr<Plane>, 3> planes {
            TRY(adopt_nonnull_own_or_enomem(new (nothrow) Plane("1"sv, plane_groups[pipe][0]))),
            TRY(adopt_nonnull_own_or_enomem(new (nothrow) Plane("2"sv, plane_groups[pipe][1]))),
            TRY(adopt_nonnull_own_or_enomem(new (nothrow) Plane("3"sv, plane_groups[pipe][2]))),
        };

        auto name = transcoder_names[pipe];
        auto transcoder = TRY(adopt_nonnull_own_or_enomem(new (nothrow) Transcoder(*this, name, move(planes), transcoder_groups[pipe], transcoder_clocks[pipe], cursor_groups[pipe], pipe_srcsz_regs[pipe])));
        TRY(m_transcoders.try_set(name, move(transcoder)));
    }

    TRY(initialize_display());

    for (auto& [name, transcoder] : m_transcoders)
        TRY(transcoder->disable());

    for (auto& [name, ddi] : m_ddis)
        ddi->set_enabled(false);

    TRY(initialize_ggtt());

    for (auto ddi_name : { "B"sv, "C"sv, "D"sv }) {
        auto& ddi = *m_ddis.get(ddi_name).value();
        auto& transcoder = allocate_transcoder();
        auto maybe_display_connector = IntelDisplayConnector::create(*this, ddi, transcoder, m_region, *m_ggtt);
        if (maybe_display_connector.is_error()) {
            dmesgln("Failed to create display connector for DDI {}: {}", ddi_name, maybe_display_connector.release_error());
            transcoder.set_used(false);
            continue;
        }

        TRY(m_display_connectors.try_append(maybe_display_connector.release_value()));
    }

    return {};
}

ErrorOr<void> Adapter::initialize_display()
{
    // Kaby Lake PRM: Volume 12: Page 112: Sequences to Initialize Display
    // Initialize sequence
    // 1. Enable PCH Reset Handshake
    //  a. Set NDE_RSTWRN_OPT RST PCH Handshake En to 1b
    m_region.modify_reg<NDE_RSTWRN_OPT>(NDE_RSTWRN_OPT::RST_PCH_HandshakeEnable::value(true));

    // 2. Enable Power Well 1 (PG1) and Misc IO Power
    //  a. Poll for FUSE_STATUS Fuse PG0 Distribution Status = 1b.
    //     Timeout and fail after 5 us.
    TRY(wait_for_fields(m_region.reg<FUSE_STATUS>(), 5000, FUSE_STATUS::PG0DistributionStatus::value(true)));
    //  b. Set PWR_WELL_CTL Power Well 1 Request and Misc IO Power Request to 1b.
    m_region.modify_reg<PWR_WELL_CTL2>(PWR_WELL_CTL::PowerWell1Request::value(true), PWR_WELL_CTL::MiscIOPowerRequest::value(true));
    //  c. Poll for PWR_WELL_CTL Power Well 1 State and Misc IO Power State = 1b.
    //     Timeout and fail after 10 us.
    TRY(wait_for_fields(m_region.reg<PWR_WELL_CTL2>(), 1000, PWR_WELL_CTL::PowerWell1State::value(true), PWR_WELL_CTL::MiscIOPowerState::value(true)));
    //  d. Poll for FUSE_STATUS Fuse PG1 Distribution Status = 1b.
    //     Timeout and fail after 5 us.
    TRY(wait_for_fields(m_region.reg<FUSE_STATUS>(), 5000, FUSE_STATUS::PG1DistributionStatus::value(true)));

    // 3. Enable CDCLK PLL
    //  a. Set CDCLK_CTL CD Frequency Select to the minimum.
    m_region.modify_reg<CDCLK_CTL>(CDCLK_CTL::CDFrequencySelect::value(CDCLK_CTL::CDFrequencySelectValue::_337_5Or308_57Mhz), CDCLK_CTL::CDFrequencyDecimal::value(CDCLK_CTL::CDFrequencyDecimalValue::_337_5MHz));
    //  b. Configure DPLL0 link rate to the rate required for the eDP panel, or 810 MHz (DP 1.62 GHz) if
    //     there is no eDP panel.
    // FIXME: For now we assume there's no eDP panel and set the link rate to 810 MHz.
    m_region.modify_reg<DPLL_CTRL1>(DPLL_CTRL1::DPLL0LinkRate::value(DPLL_CTRL1::LinkRate::_810MHz), DPLL_CTRL1::DPLL0Override::value(true));
    //  c. Set LCPLL1_CTL PLL enable to 1b.
    m_region.modify_reg<LCPLL1_CTL>(LCPLL1_CTL::PLLEnable::value(true));
    //  d. Poll for LCPLL1_CTL PLL lock = 1b.
    //     Timeout and fail after 5 ms.
    TRY(wait_for_fields(m_region.reg<LCPLL1_CTL>(), 5000, LCPLL1_CTL::PLLLock::value(true)));

    // TODO: 4. Follow Sequences for Changing CD Clock Frequency

    // 5. Enable DBUF
    // a. Set DBUF_CTL DBUF Power Request to 1b.
    auto dbuf_ctl = m_region.reg<DBUF_CTL>();
    dbuf_ctl.modify(DBUF_CTL::DBUFPowerRequest::value(true));
    // b. Poll for DBUF_CTL DBUF Power State = 1b.
    //    Timeout and fail after 10 us.
    TRY(wait_for_fields(dbuf_ctl, 1000, DBUF_CTL::DBUFPowerState::value(true)));

    // AD-HOC: Enable Power Well 2 (PG2)
    // FIXME: We shouldn't keep this enabled all the time
    m_region.modify_reg<PWR_WELL_CTL2>(PWR_WELL_CTL::PowerWell2Request::value(true));
    TRY(wait_for_fields(m_region.reg<PWR_WELL_CTL2>(), 10000, PWR_WELL_CTL::PowerWell2State::value(true)));
    TRY(wait_for_fields(m_region.reg<FUSE_STATUS>(), 5000, FUSE_STATUS::PG2DistributionStatus::value(true)));

    return {};
}

ErrorOr<void> Adapter::initialize_ggtt()
{
    RegisterValue<GMCH> gmch_control;
    {
        SpinlockLocker locker(device_identifier().operation_lock());
        gmch_control = PCI::read16_locked(device_identifier(), static_cast<PCI::RegisterOffset>(0x50));
    }

    auto ggms = gmch_control.get<GMCH::GTTGraphicsMemorySize>();
    if (ggms == 0) {
        dbgln("IntelHD: GGTT is disabled");
        return ENODEV;
    }

    size_t ggtt_size = (1 << ggms) * MiB;
    if (m_mmio->length < GGTT_OFFSET || ggtt_size > m_mmio->length - GGTT_OFFSET) {
        dbgln("IntelHD: GGTT exceeds BAR0");
        return EIO;
    }

    auto* ggtt = reinterpret_cast<u64 volatile*>(m_mmio->ptr() + GGTT_OFFSET);
    auto entry_count = ggtt_size / sizeof(u64);

    auto aperture_size = PCI::get_BAR_space_size(device_identifier(), PCI::HeaderType0BaseRegister::BAR2);
    auto aperture_address = TRY(PCI::get_bar_address(device_identifier(), PCI::HeaderType0BaseRegister::BAR2));

    auto usable_size = min(aperture_size, entry_count * PAGE_SIZE);
    if (usable_size < 32 * MiB) {
        dbgln("IntelHD: Unusually small GGTT aperture");
        return ENOSPC;
    }

    auto allocator = TRY(adopt_nonnull_own_or_enomem(new (nothrow) GGTT(ggtt, usable_size, aperture_address)));

    TRY(allocator->reserve(0, 16 * MiB, GGTT::RangeKind::Reserved));
    TRY(allocator->reserve(usable_size - 16 * MiB, 16 * MiB, GGTT::RangeKind::Reserved));

    if (g_boot_info.boot_framebuffer.paddr.get() >= aperture_address.get()) {
        auto offset = g_boot_info.boot_framebuffer.paddr.get() - aperture_address.get();
        if (offset < aperture_size)
            TRY(allocator->reserve(offset, g_boot_info.boot_framebuffer.pitch * g_boot_info.boot_framebuffer.height, GGTT::RangeKind::FirmwareReclaimable));
    }

    for (auto const& entry : m_transcoders)
        TRY(entry.value->reserve_used_regions(*allocator));

    m_ggtt = move(allocator);
    return {};
}

ErrorOr<ByteBuffer> Adapter::read_vbt()
{
    constexpr size_t opregion_size = 8 * KiB;
    constexpr size_t opregion_asle_offset = 0x300;
    constexpr size_t opregion_vbt_offset = 0x400;
    constexpr u32 asls_register = 0xfc;

    u32 asls;
    {
        SpinlockLocker locker(device_identifier().operation_lock());
        asls = PCI::read32_locked(device_identifier(), static_cast<PCI::RegisterOffset>(asls_register));
    }

    if (asls == 0) {
        dmesgln_pci(*this, "No OpRegion found");
        return ENODEV;
    }

    auto opregion = TRY(Memory::adopt_new_nonnull_own_typed_mapping<u8 const>(PhysicalAddress(asls), opregion_size));
    auto const* base = opregion->ptr();
    if (StringView { base, 16 } != "IntelGraphicsMem"sv) {
        dmesgln_pci(*this, "Invalid OpRegion signature");
        return EINVAL;
    }

    auto read_misaligned_u32 = [base](u32 offset) {
        u32 value;
        memcpy(&value, base + offset, sizeof(u32));
        return value;
    };

    auto read_misaligned_u64 = [base](u32 offset) {
        u64 value;
        memcpy(&value, base + offset, sizeof(u64));
        return value;
    };

    u32 version = read_misaligned_u32(0x14);
    u8 major = version >> 24;
    u8 minor = (version >> 16) & 0xFF;
    dbgln("IntelHD: OpRegion at {:#x}, version {}.{}", asls, major, minor);

    if (major >= 2) {
        u64 rvda = read_misaligned_u64(opregion_asle_offset + 0xB2);
        u32 rvds = read_misaligned_u32(opregion_asle_offset + 0xBA);
        if (rvda != 0 && rvds != 0) {
            if (major > 2 || minor >= 1)
                rvda += asls;

            auto vbt = TRY(Memory::adopt_new_nonnull_own_typed_mapping<u8 const>(PhysicalAddress(rvda), rvds));
            if (rvds < 48 || StringView { vbt->ptr(), 4 } != "$VBT"sv) {
                dbgln("IntelHD: RVDA does not point to a valid VBT");
                return EINVAL;
            }

            return ByteBuffer::copy(vbt->ptr(), rvds);
        }
    }

    if (opregion_size - opregion_vbt_offset < 48 || StringView { base + opregion_vbt_offset, 4 } != "$VBT"sv) {
        dbgln("IntelHD: No valid VBT in OpRegion");
        return EINVAL;
    }

    return ByteBuffer::copy(base + opregion_vbt_offset, opregion_size - opregion_vbt_offset);
}

ErrorOr<void> Adapter::discover_connectors()
{
    auto vbt = TRY(read_vbt());
    m_connectors = TRY(parse_vbt_connectors(vbt.bytes()));

    for (auto const& [ddi, connector] : m_connectors)
        dbgln("IntelHD: Connector: DDI {}, type {}, VBT DDC pin {}", ddi, connector_type_name(connector.type), connector.vbt_ddc_pin);

    return {};
}

DPLL& Adapter::allocate_dpll()
{
    // NOTE: The Intel PRM recommends selecting DPLL1 first, then DPLL3, and finally DPLL2.
    for (auto number : { 1, 3, 2 }) {
        auto& dpll = *m_dplls.get(number).release_value();
        if (!dpll.used()) {
            dbgln("IntelHD: Allocating DPLL{}", number);
            dpll.set_used(true);
            return dpll;
        }
    }

    // FIXME: Handle this somehow
    VERIFY_NOT_REACHED();
}

Transcoder& Adapter::allocate_transcoder()
{
    for (auto name : { "A"sv, "B"sv, "C"sv }) {
        auto& transcoder = *m_transcoders.get(name).release_value();
        if (!transcoder.used()) {
            dbgln("IntelHD: Allocating Transcoder {}", name);
            transcoder.set_used(true);
            return transcoder;
        }
    }

    // FIXME: Handle this somehow
    VERIFY_NOT_REACHED();
}

ErrorOr<void> Adapter::program_mode(ModeSetting const& mode, DDI& ddi, Transcoder& transcoder, size_t framebuffer_offset)
{
    TRY(transcoder.disable());
    ddi.set_enabled(false);

    auto used_dpll = ddi.used_dpll();
    if (!used_dpll.has_value())
        used_dpll = allocate_dpll();

    TRY(used_dpll->set_clock(mode.pixel_clock_in_khz, ddi.type()));
    ddi.choose_clock(*used_dpll);

    if (ddi.type() != ConnectorType::HDMI) {
        auto link_info = ddi.get_max_display_port_link();

        dbgln("Max Lane Count: {}", to_underlying(link_info.lane_count));
        dbgln("Max Bandwidth: {}", to_underlying(link_info.link_rate));

        ddi.set_display_port_link(link_info);

        ddi.set_enabled(true, link_info);
        TRY(ddi.train_display_port_link());

        TRY(transcoder.enable(ddi, mode, ddi.type(), link_info, framebuffer_offset));
    } else {
        TRY(transcoder.enable(ddi, mode, ddi.type(), {}, framebuffer_offset));
        ddi.set_enabled(true);
    }

    dmesgln_pci(*this, "Configured transcoder");
    return {};
}

}
