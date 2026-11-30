/*
 * Copyright (c) 2024, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Arch/aarch64/InterruptManagement.h>
#include <Kernel/Arch/aarch64/Interrupts/GICv2.h>
#include <Kernel/Firmware/DeviceTree/DeviceTree.h>
#include <Kernel/Firmware/DeviceTree/Driver.h>
#include <Kernel/Firmware/DeviceTree/Management.h>
#include <Kernel/Interrupts/GenericInterruptHandler.h>

namespace Kernel {

struct GICv2::DistributorRegisters {
    static constexpr size_t SIZE = 0x1000;

    struct Control : RegisterDescription<Control, 0x000> {
        using Storage = u32;
        using Enable = Field<Control, 0, 1, bool>;
    };

    struct InterruptControllerType : RegisterDescription<InterruptControllerType, 0x004> {
        using Storage = u32;
        using ITLinesNumber = Field<InterruptControllerType, 0, 5>;
    };

    using InterruptSetEnable = RegisterArrayDescription<u32, 0x100, 32>;
    using InterruptClearEnable = RegisterArrayDescription<u32, 0x180, 32>;
    using InterruptClearPending = RegisterArrayDescription<u32, 0x280, 32>;
    using ClearActive = RegisterArrayDescription<u32, 0x380, 32>;
    using InterruptPriority = RegisterArrayDescription<u32, 0x400, 256>;
    using InterruptProcessorTargets = RegisterArrayDescription<u32, 0x800, 256>;
};

struct GICv2::CPUInterfaceRegisters {
    static constexpr size_t SIZE = 0x1004;

    struct Control : RegisterDescription<Control, 0x000> {
        using Storage = u32;
        using Enable = Field<Control, 0, 1, bool>;
    };

    using InterruptPriorityMask = RegisterDescription<u32, 0x004>;
    using InterruptAcknowledge = RegisterDescription<u32, 0x00C>;
    using EndOfInterrupt = RegisterDescription<u32, 0x010>;

    struct Identification : RegisterDescription<Identification, 0x0FC> {
        using Storage = u32;
        using ArchitectureVersion = Field<Identification, 16, 4>;
    };
};

UNMAP_AFTER_INIT ErrorOr<NonnullLockRefPtr<GICv2>> GICv2::try_to_initialize(DeviceTree::Device::Resource distributor_registers_resource, DeviceTree::Device::Resource cpu_interface_registers_resource)
{
    if (distributor_registers_resource.size < DistributorRegisters::SIZE)
        return EINVAL;

    if (cpu_interface_registers_resource.size < CPUInterfaceRegisters::SIZE)
        return EINVAL;

    return try_to_initialize(distributor_registers_resource.paddr, cpu_interface_registers_resource.paddr);
}

UNMAP_AFTER_INIT ErrorOr<NonnullLockRefPtr<GICv2>> GICv2::try_to_initialize(PhysicalAddress distributor_registers_paddr, PhysicalAddress cpu_interface_registers_paddr)
{
    auto distributor_registers = TRY(Memory::map_typed<u8>(distributor_registers_paddr, DistributorRegisters::SIZE, Memory::Region::Access::ReadWrite));
    auto cpu_interface_registers = TRY(Memory::map_typed<u8>(cpu_interface_registers_paddr, CPUInterfaceRegisters::SIZE, Memory::Region::Access::ReadWrite));

    auto gic = TRY(adopt_nonnull_lock_ref_or_enomem(new (nothrow) GICv2(move(distributor_registers), move(cpu_interface_registers))));
    TRY(gic->initialize());

    return gic;
}

void GICv2::enable(GenericInterruptHandler const& handler)
{
    // FIXME: Set the trigger mode in DistributorRegisters::interrupt_configuration (GICD_ICFGRn) to level-triggered or edge-triggered.

    auto interrupt_number = handler.interrupt_number();
    m_distributor_registers.array<DistributorRegisters::InterruptSetEnable>()[interrupt_number.value() / 32].write_raw(1u << (interrupt_number.value() % 32));
}

void GICv2::disable(GenericInterruptHandler const& handler)
{
    auto interrupt_number = handler.interrupt_number();
    m_distributor_registers.array<DistributorRegisters::InterruptClearEnable>()[interrupt_number.value() / 32].write_raw(1u << (interrupt_number.value() % 32));
}

void GICv2::eoi(GenericInterruptHandler const& handler)
{
    auto interrupt_number = handler.interrupt_number();
    m_cpu_interface_registers.reg<CPUInterfaceRegisters::EndOfInterrupt>().write_raw(interrupt_number.value());
}

Optional<InterruptNumber> GICv2::pending_interrupt() const
{
    auto interrupt_number = m_cpu_interface_registers.reg<CPUInterfaceRegisters::InterruptAcknowledge>().raw();

    // 1023 means no pending interrupt.
    if (interrupt_number == 1023)
        return {};

    return interrupt_number;
}

ErrorOr<InterruptNumber> GICv2::translate_interrupt_specifier_to_interrupt_number(ReadonlyBytes interrupt_specifier) const
{
    // https://www.kernel.org/doc/Documentation/devicetree/bindings/interrupt-controller/arm,gic.yaml

    if (interrupt_specifier.size() != 3 * sizeof(u32))
        return EINVAL;

    FixedMemoryStream stream { interrupt_specifier };

    enum class InterruptType : u32 {
        SPI = 0,
        PPI = 1,
    };

    auto interrupt_type = MUST(stream.read_value<BigEndian<InterruptType>>());
    auto interrupt_number = MUST(stream.read_value<BigEndian<u32>>());
    auto flags = MUST(stream.read_value<BigEndian<u32>>());

    (void)flags; // FIXME: Use this to configure the trigger mode properly.

    // Section 2.2.1 Interrupt IDs
    if (interrupt_type == InterruptType::SPI) {
        // "Interrupt numbers ID32-ID1019 are used for SPIs."
        if (interrupt_number + 32 > 1019)
            return ERANGE;

        return interrupt_number + 32;
    }

    if (interrupt_type == InterruptType::PPI) {
        // "ID16-ID31 are used for PPIs"
        if (interrupt_number + 16 > 31)
            return ERANGE;

        return interrupt_number + 16;
    }

    return EINVAL;
}

UNMAP_AFTER_INIT GICv2::GICv2(Memory::TypedMapping<u8> distributor_registers, Memory::TypedMapping<u8> cpu_interface_registers)
    : m_distributor_registers_mapping(move(distributor_registers))
    , m_cpu_interface_registers_mapping(move(cpu_interface_registers))
    , m_distributor_registers(reinterpret_cast<FlatPtr>(m_distributor_registers_mapping.ptr()))
    , m_cpu_interface_registers(reinterpret_cast<FlatPtr>(m_cpu_interface_registers_mapping.ptr()))
{
}

UNMAP_AFTER_INIT ErrorOr<void> GICv2::initialize()
{
    auto gic_architecture_version = m_cpu_interface_registers.reg<CPUInterfaceRegisters::Identification>().get<CPUInterfaceRegisters::Identification::ArchitectureVersion>();
    if (gic_architecture_version != 2)
        return ENOTSUP;

    // Disable forwarding of interrupts to the CPU interfaces during initialization.
    auto distributor_control = m_distributor_registers.reg<DistributorRegisters::Control>();
    distributor_control.modify(DistributorRegisters::Control::Enable::value(false));

    auto it_lines_number = m_distributor_registers.reg<DistributorRegisters::InterruptControllerType>().get<DistributorRegisters::InterruptControllerType::ITLinesNumber>();

    // 4.3.2 Interrupt Controller Type Register, GICD_TYPER:
    // "If ITLinesNumber=N, the maximum number of interrupts is 32(N+1)."
    // "The ITLinesNumber field only indicates the maximum number of SPIs that the GIC might support. This value determines the number of implemented interrupt registers [...]"
    u32 const max_number_of_interrupts = 32 * (it_lines_number + 1);

    // Disable all interrupts and mark them as non-pending.
    for (size_t i = 0; i < max_number_of_interrupts / 32; i++) {
        m_distributor_registers.array<DistributorRegisters::InterruptClearEnable>()[i].write_raw(0xffff'ffff);
        m_distributor_registers.array<DistributorRegisters::InterruptClearPending>()[i].write_raw(0xffff'ffff);
        m_distributor_registers.array<DistributorRegisters::ClearActive>()[i].write_raw(0xffff'ffff);
    }

    // Initialize the priority of all interrupts to 0 (the highest priority) and configure them to target all processors.
    for (size_t i = 0; i < max_number_of_interrupts / 4; i++) {
        m_distributor_registers.array<DistributorRegisters::InterruptPriority>()[i].write_raw(0);
        m_distributor_registers.array<DistributorRegisters::InterruptProcessorTargets>()[i].write_raw(static_cast<u32>(explode_byte(0xff)));
    }

    // FIXME: We need to configure the CPU interface for each processor once we support SMP.

    // Set the interrupt priority threshold to the max value, so accept any interrupt with a priority below 0xff.
    m_cpu_interface_registers.reg<CPUInterfaceRegisters::InterruptPriorityMask>().write_raw(0xff);

    // Enable the distributor and CPU interface.
    m_cpu_interface_registers.reg<CPUInterfaceRegisters::Control>().modify(CPUInterfaceRegisters::Control::Enable::value(true));
    distributor_control.modify(DistributorRegisters::Control::Enable::value(true));

    return {};
}

static constinit Array const compatibles_array = {
    "arm,gic-400"sv,
    "arm,cortex-a15-gic"sv,
};

INTERRUPT_CONTROLLER_DEVICETREE_DRIVER(GICv2Driver, compatibles_array);

// https://www.kernel.org/doc/Documentation/devicetree/bindings/interrupt-controller/arm,gic.yaml
ErrorOr<void> GICv2Driver::probe(DeviceTree::Device const& device, StringView) const
{
    auto distributor_registers_resource = TRY(device.get_resource(0));
    auto cpu_interface_registers_resource = TRY(device.get_resource(1));

    auto gic = TRY(GICv2::try_to_initialize(distributor_registers_resource, cpu_interface_registers_resource));

    MUST(DeviceTree::Management::register_interrupt_controller(device, *gic));
    MUST(InterruptManagement::register_interrupt_controller(move(gic)));

    return {};
}

}
