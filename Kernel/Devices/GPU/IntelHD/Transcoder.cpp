/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Devices/GPU/IntelHD/Transcoder.h>
#include <Kernel/Library/IOWaits.h>

namespace Kernel::IntelHD {

ErrorOr<void> Transcoder::enable(DDI const& ddi, ModeSetting const& mode, ConnectorType type, Optional<DisplayPort::LinkInformation> link_information, size_t framebuffer) const
{
    // FIXME: This is the responsibility of the pipe, but the pipes and transcoders are mapped 1 to 1 so it's fine for now
    m_pipe_srcsz.write(PIPE_SRCSZ::Horizontal::value(mode.horizontal_active - 1), PIPE_SRCSZ::Vertical::value(mode.vertical_active - 1));

    m_clock_select.modify(TRANS_CLK_SEL::TranscoderClockSelect::value(ddi.ddi_clk_sel()));

    m_registers.write_reg<TRANS::HTOTAL>(TRANS_TOTAL::Total::value(mode.horizontal_total() - 1), TRANS_TOTAL::Active::value(mode.horizontal_active - 1));
    m_registers.write_reg<TRANS::HBLANK>(TRANS_BLANK::BlankStart::value(mode.horizontal_blanking_start() - 1), TRANS_BLANK::BlankEnd::value(mode.horizontal_total() - 1));
    m_registers.write_reg<TRANS::HSYNC>(TRANS_SYNC::SyncStart::value(mode.horizontal_sync_start() - 1), TRANS_SYNC::SyncEnd::value(mode.horizontal_sync_end() - 1));

    m_registers.write_reg<TRANS::VTOTAL>(TRANS_TOTAL::Total::value(mode.vertical_total() - 1), TRANS_TOTAL::Active::value(mode.vertical_active - 1));
    m_registers.write_reg<TRANS::VBLANK>(TRANS_BLANK::BlankStart::value(mode.vertical_blanking_start() - 1), TRANS_BLANK::BlankEnd::value(mode.vertical_total() - 1));
    m_registers.write_reg<TRANS::VSYNC>(TRANS_SYNC::SyncStart::value(mode.vertical_sync_start() - 1), TRANS_SYNC::SyncEnd::value(mode.vertical_sync_end() - 1));

    auto ddi_func_ctl = TRANS_DDI_FUNC_CTL::Enable::value(true) | TRANS_DDI_FUNC_CTL::DDISelect::value(ddi.ddi_func_select());
    if (type == ConnectorType::HDMI) {
        ddi_func_ctl |= TRANS_DDI_FUNC_CTL::DDIModeSelect::value(TRANS_DDI_FUNC_CTL::DDIModeSelectValue::HDMI);
    } else {
        VERIFY(link_information.has_value());

        ddi_func_ctl |= TRANS_DDI_FUNC_CTL::DDIModeSelect::value(TRANS_DDI_FUNC_CTL::DDIModeSelectValue::DP_SST);
        ddi_func_ctl |= TRANS_DDI_FUNC_CTL::DPPortWidthSelection::value(to_underlying(link_information->lane_count) - 1);
    }
    m_registers.modify_reg<TRANS::DDI_FUNC_CTL>(ddi_func_ctl);

    // Kaby Lake PRM: Volume 12: Page 175: Calculation of Data M, and Data N and Calculation of Link M and Link N
    if (type != ConnectorType::HDMI) {
        VERIFY(link_information.has_value());
        u32 link_clock_khz = link_rate_to_khz(link_information->link_rate);
        u32 lane_count = static_cast<u32>(link_information->lane_count);

        constexpr u32 bytes_per_pixel = 3;
        constexpr u32 data_link_n = 0x00FFFFFF;

        u64 data_m = (static_cast<u64>(mode.pixel_clock_in_khz) * bytes_per_pixel * data_link_n) / ((uint64_t)link_clock_khz * lane_count);
        u64 link_m = (static_cast<u64>(mode.pixel_clock_in_khz) * data_link_n) / link_clock_khz;

        m_registers.write_reg<TRANS::DATAM>(DATAM::TUSize::value(63), DATAM::DataM::value(data_m & 0x00FFFFFF));
        m_registers.write_reg<TRANS::DATAN>(DATAN::DataN::value(data_link_n));
        m_registers.write_reg<TRANS::LINKM>(LINKM::LinkM::value(link_m & 0x00FFFFFF));
        m_registers.write_reg<TRANS::LINKN>(LINKN::LinkN::value(data_link_n));
    }

    TRY(set_enabled(true));

    m_planes[0]->enable(mode, framebuffer);
    return {};
}

ErrorOr<void> Transcoder::disable() const
{
    m_planes[0]->disable();

    (void)set_enabled(false);

    m_registers.modify_reg<TRANS::DDI_FUNC_CTL>(TRANS_DDI_FUNC_CTL::Enable::value(false), TRANS_DDI_FUNC_CTL::DDISelect::value(TRANS_DDI_FUNC_CTL::DDIValue::Disabled));
    m_clock_select.modify(TRANS_CLK_SEL::TranscoderClockSelect::value(TRANS_CLK_SEL::DDIValue::Disabled));
    return {};
}

ErrorOr<void> Transcoder::reserve_used_regions(GGTT& ggtt) const
{
    for (auto const& plane : m_planes)
        TRY(plane->reserve_used_regions(ggtt));

    if (m_cursor_registers.reg<CUR::CTL>().get<CUR_CTL::CursorModeSelect>() != 0) {
        constexpr size_t cursor_size = 256 * KiB;
        TRY(ggtt.reserve(m_cursor_registers.reg<CUR::BASE>().get<CUR_BASE::BaseAddress>() * PAGE_SIZE, cursor_size, GGTT::RangeKind::FirmwareReclaimable));
        TRY(ggtt.reserve(m_cursor_registers.reg<CUR::SURFLIVE>().get<CUR_SURFLIVE::LiveSurfaceAddress>() * PAGE_SIZE, cursor_size, GGTT::RangeKind::FirmwareReclaimable));
    }
    return {};
}

ErrorOr<void> Transcoder::set_enabled(bool enabled) const
{
    m_registers.modify_reg<TRANS::CONF>(TRANS_CONF::TranscoderEnable::value(enabled));
    TRY(wait_for_fields(m_registers.reg<TRANS::CONF>(), 250000, TRANS_CONF::TranscoderState::value(enabled)));
    return {};
}

}
