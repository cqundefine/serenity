/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Devices/Device.h>
#include <Kernel/Devices/GPU/Console/ContiguousFramebufferConsole.h>
#include <Kernel/Devices/GPU/EDIDHelper.h>
#include <Kernel/Devices/GPU/IntelHD/Adapter.h>
#include <Kernel/Devices/GPU/IntelHD/DisplayConnector.h>
#include <Kernel/Devices/GPU/Management.h>
#include <Kernel/Devices/GPU/ModeSetting.h>
#include <LibEDID/DMT.h>

namespace Kernel::IntelHD {

ErrorOr<NonnullRefPtr<IntelDisplayConnector>> IntelDisplayConnector::create(Adapter& adapter, DDI& ddi, Transcoder& transcoder, MMIORegion mmio, GGTT& ggtt)
{
    auto framebuffer_allocation = TRY(ggtt.allocate(FRAMEBUFFER_SIZE, "IntelHD Framebuffer"sv));
    auto framebuffer_address = ggtt.aperture_address(framebuffer_allocation->offset);
    auto& framebuffer_vmobject = static_cast<Memory::AnonymousVMObject&>(framebuffer_allocation->region->vmobject());

    auto i2c_controller = TRY(ddi.create_i2c_controller(mmio));
    auto edid = TRY(read_edid_over_i2c(*i2c_controller));

    auto connector = TRY(Device::try_create_device<IntelDisplayConnector>(adapter, ddi, transcoder, framebuffer_address, move(framebuffer_allocation), framebuffer_vmobject));
    TRY(connector->set_edid_bytes(move(edid)));
    TRY(connector->set_safe_mode_setting());
    TRY(connector->create_attached_framebuffer_console());
    return connector;
}

IntelDisplayConnector::IntelDisplayConnector(Adapter& adapter, DDI& ddi, Transcoder& transcoder, PhysicalAddress framebuffer_address, NonnullOwnPtr<GGTT::Allocation> framebuffer_allocation, Memory::AnonymousVMObject& backing_framebuffer)
    : DisplayConnector(framebuffer_address, FRAMEBUFFER_SIZE, Memory::MemoryType::NonCacheable, Capabilities::MutableModeSettingCapable | Capabilities::RefreshRateSupport, &backing_framebuffer)
    , m_adapter_owner(adapter)
    , m_adapter(adapter)
    , m_ddi(ddi)
    , m_transcoder(transcoder)
    , m_framebuffer_allocation(move(framebuffer_allocation))
{
}

// FIXME: This shouldn't be needed here and definetely shouldn't be driver specific
ErrorOr<Optional<ModeSetting>> IntelDisplayConnector::find_dmt_mode(size_t width, size_t height) const
{
    // FIXME: Let's not hard code this
    constexpr u32 PREFERRED_REFRESH_RATE = 60000;
    Optional<EDID::DMT::MonitorTiming> best_timing;
    auto consider_dmt_id = [&](u8 dmt_id) {
        auto const* timing = EDID::DMT::find_timing_by_dmt_id(dmt_id);
        if (!timing || timing->scan_type == EDID::DMT::MonitorTiming::ScanType::Interlaced || timing->horizontal_pixels != width || timing->vertical_lines != height)
            return;

        auto distance = [](auto const& t) { return t.vertical_frequency_millihz > PREFERRED_REFRESH_RATE ? t.vertical_frequency_millihz - PREFERRED_REFRESH_RATE : PREFERRED_REFRESH_RATE - t.vertical_frequency_millihz; };
        if (!best_timing.has_value() || distance(*timing) < distance(*best_timing))
            best_timing = *timing;
    };

    TRY(m_edid_parser->for_each_established_timing([&](auto const& timing) {
        consider_dmt_id(timing.dmt_id());
        return IterationDecision::Continue;
    }));
    TRY(m_edid_parser->for_each_standard_timing([&](auto const& timing) {
        consider_dmt_id(timing.dmt_id());
        return IterationDecision::Continue;
    }));

    if (!best_timing.has_value())
        return Optional<ModeSetting> {};

    return ModeSetting {
        .horizontal_stride = best_timing->horizontal_pixels * sizeof(u32),
        .pixel_clock_in_khz = best_timing->pixel_clock_khz,
        .horizontal_active = best_timing->horizontal_pixels,
        .horizontal_front_porch_pixels = best_timing->horizontal_front_porch_pixels,
        .horizontal_sync_time_pixels = best_timing->horizontal_sync_time_pixels,
        .horizontal_blank_pixels = best_timing->horizontal_blank_pixels,
        .vertical_active = best_timing->vertical_lines,
        .vertical_front_porch_lines = best_timing->vertical_front_porch_lines,
        .vertical_sync_time_lines = best_timing->vertical_sync_time_lines,
        .vertical_blank_lines = best_timing->vertical_blank_lines,
        .horizontal_offset = 0,
        .vertical_offset = 0,
    };
}

// FIXME: This should not be needed
ErrorOr<ModeSetting> IntelDisplayConnector::find_actual_mode_setting(ModeSetting const& requested) const
{
    VERIFY(m_modeset_lock.is_locked());

    if (requested.horizontal_active == 0 || requested.vertical_active == 0)
        return EINVAL;

    if (!m_edid_parser.has_value())
        return ENOTSUP;

    Optional<ModeSetting> best_mode;
    FixedPoint<16, u32> best_refresh_rate;
    TRY(m_edid_parser->for_each_detailed_timing([&](auto const& timing, unsigned) {
        if (timing.is_interlaced() || timing.horizontal_addressable_pixels() != requested.horizontal_active || timing.vertical_addressable_lines() != requested.vertical_active)
            return IterationDecision::Continue;

        if (best_mode.has_value() && timing.refresh_rate() <= best_refresh_rate)
            return IterationDecision::Continue;

        best_refresh_rate = timing.refresh_rate();
        best_mode = ModeSetting {
            .horizontal_stride = timing.horizontal_addressable_pixels() * sizeof(u32),
            .pixel_clock_in_khz = timing.pixel_clock_khz(),
            .horizontal_active = timing.horizontal_addressable_pixels(),
            .horizontal_front_porch_pixels = timing.horizontal_front_porch_pixels(),
            .horizontal_sync_time_pixels = timing.horizontal_sync_pulse_width_pixels(),
            .horizontal_blank_pixels = timing.horizontal_blanking_pixels(),
            .vertical_active = timing.vertical_addressable_lines(),
            .vertical_front_porch_lines = timing.vertical_front_porch_lines(),
            .vertical_sync_time_lines = timing.vertical_sync_pulse_width_lines(),
            .vertical_blank_lines = timing.vertical_blanking_lines(),
            .horizontal_offset = 0,
            .vertical_offset = 0,
        };
        return IterationDecision::Continue;
    }));

    if (!best_mode.has_value())
        best_mode = TRY(find_dmt_mode(requested.horizontal_active, requested.vertical_active));

    if (!best_mode.has_value()) {
        dbgln("IntelHD: No known timings for {}x{}", requested.horizontal_active, requested.vertical_active);
        return ENOTSUP;
    }

    VERIFY(best_mode->horizontal_stride % 64 == 0);
    VERIFY(best_mode->horizontal_stride * best_mode->vertical_active < FRAMEBUFFER_SIZE);
    return best_mode.release_value();
}

ErrorOr<void> IntelDisplayConnector::apply_mode_setting(ModeSetting const& mode)
{
    VERIFY(m_modeset_lock.is_locked());

    if (auto result = m_adapter.program_mode(mode, m_ddi, m_transcoder, m_framebuffer_allocation->offset / PAGE_SIZE); result.is_error()) {
        dbgln("IntelHD: Failed to set mode {}x{} ({} kHz), restoring previous mode: {}", mode.horizontal_active, mode.vertical_active, mode.pixel_clock_in_khz, result.error());
        if (auto restore_result = m_adapter.program_mode(m_current_mode_setting, m_ddi, m_transcoder, m_framebuffer_allocation->offset / PAGE_SIZE); restore_result.is_error())
            dbgln("IntelHD: Failed to restore previous mode: {}", restore_result.error());
        return result.release_error();
    }

    m_current_mode_setting = mode;
    if (m_console)
        m_console->set_resolution(mode.horizontal_active, mode.vertical_active, mode.horizontal_stride);

    return {};
}

ErrorOr<void> IntelDisplayConnector::set_mode_setting(ModeSetting const& mode_setting)
{
    SpinlockLocker locker(m_modeset_lock);
    return apply_mode_setting(TRY(find_actual_mode_setting(mode_setting)));
}

ErrorOr<void> IntelDisplayConnector::set_safe_mode_setting()
{
    SpinlockLocker locker(m_modeset_lock);
    auto timing = m_edid_parser->detailed_timing(0).release_value();
    return apply_mode_setting(ModeSetting {
        .horizontal_stride = timing.horizontal_addressable_pixels() * sizeof(u32),
        .pixel_clock_in_khz = timing.pixel_clock_khz(),
        .horizontal_active = timing.horizontal_addressable_pixels(),
        .horizontal_front_porch_pixels = timing.horizontal_front_porch_pixels(),
        .horizontal_sync_time_pixels = timing.horizontal_sync_pulse_width_pixels(),
        .horizontal_blank_pixels = timing.horizontal_blanking_pixels(),
        .vertical_active = timing.vertical_addressable_lines(),
        .vertical_front_porch_lines = timing.vertical_front_porch_lines(),
        .vertical_sync_time_lines = timing.vertical_sync_pulse_width_lines(),
        .vertical_blank_lines = timing.vertical_blanking_lines(),
        .horizontal_offset = 0,
        .vertical_offset = 0,
    });
}

ErrorOr<void> IntelDisplayConnector::create_attached_framebuffer_console()
{
    auto width = m_current_mode_setting.horizontal_active;
    auto height = m_current_mode_setting.vertical_active;
    auto pitch = m_current_mode_setting.horizontal_stride;

    m_console = Graphics::ContiguousFramebufferConsole::initialize(m_framebuffer_address.value(), width, height, pitch);
    GraphicsManagement::the().set_console(*m_console);
    return {};
}
}
