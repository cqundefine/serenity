/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Devices/GPU/IntelHD/Plane.h>

namespace Kernel::IntelHD {

void Plane::enable(ModeSetting const& mode, size_t framebuffer) const
{
    m_registers.write_reg<PLANE::STRIDE>(PLANE_STRIDE::Stride::value(mode.horizontal_stride / 64));
    m_registers.write_reg<PLANE::POS>(PLANE_POS::XPosition::value(0), PLANE_POS::YPosition::value(0));
    m_registers.write_reg<PLANE::SIZE>(PLANE_SIZE::Height::value(mode.vertical_active - 1), PLANE_SIZE::Width::value(mode.horizontal_active - 1));
    m_registers.write_reg<PLANE::OFFSET>(PLANE_OFFSET::StartXPosition::value(0), PLANE_OFFSET::StartYPosition::value(0));
    m_registers.write_reg<PLANE::CTL>(PLANE_CTL::PlaneEnable::value(true), PLANE_CTL::SourcePixelFormat::value(PLANE_CTL::PixelFormat::RGB_8888), PLANE_CTL::RGBColorOrder::value(PLANE_CTL::RGBColorOrderValue::BGRX));
    m_registers.write_reg<PLANE::SURF>(PLANE_SURF::SurfaceBaseAddress::value(framebuffer));
}

void Plane::disable() const
{
    m_registers.write_reg<PLANE::CTL>(PLANE_CTL::PlaneEnable::value(false));
}

ErrorOr<void> Plane::reserve_used_regions(GGTT& ggtt) const
{
    if (!m_registers.reg<PLANE::CTL>().get<PLANE_CTL::PlaneEnable>())
        return {};

    // The firmware surface size is unknown, so assume the largest framebuffer.
    constexpr size_t max_surface_size = 32 * MiB;
    TRY(ggtt.reserve(m_registers.reg<PLANE::SURF>().get<PLANE_SURF::SurfaceBaseAddress>() * PAGE_SIZE, max_surface_size, GGTT::RangeKind::FirmwareReclaimable));
    TRY(ggtt.reserve(m_registers.reg<PLANE::SURFLIVE>().get<PLANE_SURFLIVE::LiveSurfaceBaseAddress>() * PAGE_SIZE, max_surface_size, GGTT::RangeKind::FirmwareReclaimable));
    return {};
}

}
