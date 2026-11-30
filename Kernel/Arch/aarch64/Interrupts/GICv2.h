/*
 * Copyright (c) 2024, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Arch/aarch64/IRQController.h>
#include <Kernel/Firmware/DeviceTree/Device.h>
#include <Kernel/Firmware/DeviceTree/InterruptController.h>
#include <Kernel/Library/IORegion.h>
#include <Kernel/Memory/TypedMapping.h>

// GICv2 Architecture Specification: https://documentation-service.arm.com/static/5f8ff21df86e16515cdbfafe
// GIC-400 Technical Reference Manual: https://documentation-service.arm.com/static/5e8f15e27100066a414f7424

namespace Kernel {

class GICv2 final
    : public IRQController
    , public DeviceTree::InterruptController {
public:
    static ErrorOr<NonnullLockRefPtr<GICv2>> try_to_initialize(DeviceTree::Device::Resource distributor_registers_resource, DeviceTree::Device::Resource cpu_interface_registers_registers_resource);
    static ErrorOr<NonnullLockRefPtr<GICv2>> try_to_initialize(PhysicalAddress distributor_registers_paddr, PhysicalAddress cpu_interface_registers_registers_paddr);

    virtual void enable(GenericInterruptHandler const&) override;
    virtual void disable(GenericInterruptHandler const&) override;

    virtual void eoi(GenericInterruptHandler const&) override;

    virtual Optional<InterruptNumber> pending_interrupt() const override;

    virtual StringView model() const override { return "GICv2"sv; }

    // ^DeviceTree::InterruptController
    virtual ErrorOr<InterruptNumber> translate_interrupt_specifier_to_interrupt_number(ReadonlyBytes) const override;

    struct DistributorRegisters;
    struct CPUInterfaceRegisters;

private:
    GICv2(Memory::TypedMapping<u8>, Memory::TypedMapping<u8>);

    ErrorOr<void> initialize();

    Memory::TypedMapping<u8> m_distributor_registers_mapping;
    Memory::TypedMapping<u8> m_cpu_interface_registers_mapping;
    MMIORegion m_distributor_registers;
    MMIORegion m_cpu_interface_registers;
};

}
