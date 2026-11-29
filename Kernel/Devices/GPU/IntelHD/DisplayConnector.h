/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Devices/GPU/Console/GenericFramebufferConsole.h>
#include <Kernel/Devices/GPU/DisplayConnector.h>
#include <Kernel/Devices/GPU/IntelHD/DDI.h>
#include <Kernel/Devices/GPU/IntelHD/GGTT.h>
#include <Kernel/Devices/GPU/IntelHD/Transcoder.h>
#include <Kernel/Library/LockRefPtr.h>

namespace Kernel::IntelHD {

// FIXME: We shouldn't preallocate the framebuffer like this, but changing this will require
//        a DisplayConnector refactor, for now this is enough for 4K displays
constexpr size_t FRAMEBUFFER_SIZE = 32 * MiB;

class Adapter;

class IntelDisplayConnector : public DisplayConnector {
    friend class Device;

public:
    static ErrorOr<NonnullRefPtr<IntelDisplayConnector>> create(Adapter& adapter, DDI& ddi, Transcoder& transcoder, MMIORegion mmio, GGTT& ggtt);

    virtual ErrorOr<void> set_mode_setting(ModeSetting const& mode) override;
    virtual ErrorOr<void> set_safe_mode_setting() override;

private:
    IntelDisplayConnector(Adapter& adapter, DDI& ddi, Transcoder& transcoder, PhysicalAddress framebuffer_address, NonnullOwnPtr<GGTT::Allocation> framebuffer_allocation, Memory::AnonymousVMObject& backing_framebuffer);

    ErrorOr<void> create_attached_framebuffer_console();
    ErrorOr<Optional<ModeSetting>> find_dmt_mode(size_t width, size_t height) const;
    ErrorOr<ModeSetting> find_actual_mode_setting(ModeSetting const& requested) const;
    ErrorOr<void> apply_mode_setting(ModeSetting const&);

    NonnullLockRefPtr<GPUDevice> m_adapter_owner;
    Adapter& m_adapter;

    DDI& m_ddi;
    Transcoder& m_transcoder;

    NonnullOwnPtr<GGTT::Allocation> m_framebuffer_allocation;
};

}
