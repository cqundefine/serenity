/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Array.h>
#include <AK/AtomicRefCounted.h>
#include <AK/ByteBuffer.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Bus/PCI/Device.h>
#include <Kernel/Devices/GPU/DisplayConnector.h>
#include <Kernel/Devices/GPU/GPUDevice.h>
#include <Kernel/Devices/GPU/IntelHD/DDI.h>
#include <Kernel/Devices/GPU/IntelHD/DPLL.h>
#include <Kernel/Devices/GPU/IntelHD/DisplayConnector.h>
#include <Kernel/Devices/GPU/IntelHD/GGTT.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>
#include <Kernel/Devices/GPU/IntelHD/Transcoder.h>
#include <Kernel/Devices/GPU/IntelHD/VBT.h>
#include <Kernel/Library/IORegion.h>
#include <Kernel/Memory/TypedMapping.h>

namespace Kernel::IntelHD {

class Adapter;

class Adapter final : public PCI::Device
    , public GPUDevice {

public:
    static ErrorOr<bool> probe(PCI::DeviceIdentifier const&);
    static ErrorOr<NonnullLockRefPtr<GPUDevice>> create(PCI::DeviceIdentifier const&);

    virtual StringView device_name() const override
    {
        return "Intel HD Graphics"sv;
    }

    ErrorOr<void> program_mode(ModeSetting const& mode, DDI& ddi, Transcoder& transcoder, size_t framebuffer_offset);

private:
    Adapter(PCI::DeviceIdentifier const& device_identifier, NonnullOwnPtr<Memory::TypedMapping<u8 volatile>> mmio)
        : PCI::Device(device_identifier)
        , m_mmio(move(mmio))
        , m_region(reinterpret_cast<FlatPtr>(m_mmio->ptr()))
    {
    }

    ErrorOr<void> initialize();

    ErrorOr<void> initialize_display();
    ErrorOr<void> initialize_ggtt();

    ErrorOr<ByteBuffer> read_vbt();
    ErrorOr<void> discover_connectors();

    DPLL& allocate_dpll();
    Transcoder& allocate_transcoder();

    NonnullOwnPtr<Memory::TypedMapping<u8 volatile>> m_mmio;
    MMIORegion m_region;
    OwnPtr<GGTT> m_ggtt;
    Vector<RefPtr<IntelDisplayConnector>> m_display_connectors;
    HashMap<StringView, ConnectorInfo> m_connectors;

    HashMap<u32, NonnullOwnPtr<DPLL>> m_dplls;
    HashMap<StringView, NonnullOwnPtr<DDI>> m_ddis;
    HashMap<StringView, NonnullOwnPtr<Transcoder>> m_transcoders;
};

}
