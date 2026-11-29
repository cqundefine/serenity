/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/StringView.h>
#include <Kernel/Devices/GPU/IntelHD/VBT.h>
#include <Kernel/Library/Assertions.h>
#include <Kernel/Library/StdLib.h>

namespace Kernel::IntelHD {

struct [[gnu::packed]] VBTHeader {
    char signature[20];
    u16 version;
    u16 header_size;
    u16 vbt_size;
    u8 vbt_checksum;
    u8 reserved;
    u32 bdb_offset;
    u32 aim_offset[4];
};

struct [[gnu::packed]] BDBHeader {
    char signature[16];
    u16 version;
    u16 header_size;
    u16 bdb_size;
};

enum class BDBBlockID : u8 {
    GeneralDefinitions = 2,
    MipiSequence = 53,
};

struct [[gnu::packed]] BDBBlockHeader {
    BDBBlockID block_id;
    u16 block_size;
};

struct [[gnu::packed]] BDBGeneralDefinitions {
    u8 crt_ddc_gmbus_pin;
    u8 flags;
    u16 boot_display;
    u8 child_device_size;
};

enum class DeviceType : u16 {
    None = 0x0000,
    HDMI = 0x60D2,
    DisplayPortDualMode = 0x60D6,
    DisplayPort = 0x68C6,
    EmbeddedDisplayPort = 0x78C6,
};

// FIXME: This is not the full struct, but only what we need for now
struct [[gnu::packed]] ChildDevice {
    u16 handle;
    DeviceType device_type;
    u8 device_id[10];
    u16 addin_offset;
    u8 dvo_port;
    u8 i2c_pin;
    u8 slave_addr;
    u8 ddc_pin;
};

static ErrorOr<ConnectorType> connector_type_from_device_type(DeviceType device_type)
{
    switch (device_type) {
    case DeviceType::HDMI:
        return ConnectorType::HDMI;
    case DeviceType::DisplayPortDualMode:
        return ConnectorType::DisplayPortDualMode;
    case DeviceType::DisplayPort:
        return ConnectorType::DisplayPort;
    case DeviceType::EmbeddedDisplayPort:
        return ConnectorType::EmbeddedDisplayPort;
    default:
        return EINVAL;
    }
}

static Optional<StringView> ddi_from_dvo_port(u8 dvo_port)
{
    switch (dvo_port) {
    case 0:  // HDMI A
    case 10: // DP A
        return "A"sv;
    case 1: // HDMI B
    case 7: // DP B
        return "B"sv;
    case 2: // HDMI C
    case 8: // DP C
        return "C"sv;
    case 3: // HDMI D
    case 9: // DP D
        return "D"sv;
    case 11: // DP E
    case 12: // HDMI E
        return "E"sv;
    default:
        dbgln("IntelHD: Unknown DVO port: {}", dvo_port);
        return {};
    }
}

ErrorOr<HashMap<StringView, ConnectorInfo>> parse_vbt_connectors(ReadonlyBytes bytes)
{
    auto const* vbt_header = reinterpret_cast<VBTHeader const*>(bytes.offset_pointer(0));
    if (StringView { vbt_header->signature, 4 } != "$VBT"sv) {
        dbgln("VBT: Invalid signature");
        return EINVAL;
    }

    size_t vbt_size = vbt_header->vbt_size;
    size_t bdb_offset = vbt_header->bdb_offset;
    if (vbt_size < sizeof(VBTHeader) || vbt_size > bytes.size() || bdb_offset > vbt_size || vbt_size - bdb_offset < sizeof(BDBHeader)) {
        dmesgln("VBT: Invalid VBT size or BDB offset");
        return EINVAL;
    }

    auto const* bdb_header = reinterpret_cast<BDBHeader const*>(bytes.offset_pointer(bdb_offset));
    size_t header_size = bdb_header->header_size;
    size_t bdb_size = bdb_header->bdb_size;
    if (header_size < sizeof(BDBHeader) || header_size > bdb_size || bdb_size > vbt_size - bdb_offset) {
        dbgln("VBT: Invalid BDB size or header size");
        return EINVAL;
    }

    auto bdb_end = bdb_offset + bdb_size;
    auto position = bdb_offset + header_size;
    while (position < bdb_end) {
        if (bdb_end - position < sizeof(BDBBlockHeader)) {
            dbgln("VBT: Truncated BDB block header");
            return EINVAL;
        }

        auto const* block_header = reinterpret_cast<BDBBlockHeader const*>(bytes.offset_pointer(position));
        size_t block_size = block_header->block_size;
        auto block_data = position + sizeof(BDBBlockHeader);

        // NOTE: The MIPI sequence block uses a 32-bit size from version 3 onwards.
        if (block_header->block_id == BDBBlockID::MipiSequence && bdb_end - block_data >= 5 && bytes[block_data] >= 3)
            block_size = *reinterpret_cast<u32 const*>(bytes.offset_pointer(block_data + 1));

        if (block_size > bdb_end - block_data) {
            dbgln("VBT: BDB block extends beyond BDB");
            return EINVAL;
        }

        if (block_header->block_id == BDBBlockID::GeneralDefinitions) {
            if (block_size < sizeof(BDBGeneralDefinitions)) {
                dbgln("VBT: Truncated general definitions block");
                return EINVAL;
            }

            auto const* definitions = reinterpret_cast<BDBGeneralDefinitions const*>(bytes.offset_pointer(block_data));

            if (definitions->child_device_size == 0)
                return HashMap<StringView, ConnectorInfo> {};

            if (definitions->child_device_size < sizeof(ChildDevice)) {
                dbgln("VBT: Child device record is too short");
                return EINVAL;
            }

            HashMap<StringView, ConnectorInfo> connectors;
            auto child_count = (block_size - sizeof(BDBGeneralDefinitions)) / definitions->child_device_size;
            TRY(connectors.try_ensure_capacity(child_count));

            for (size_t i = 0; i < child_count; ++i) {
                auto const* child = reinterpret_cast<ChildDevice const*>(bytes.offset_pointer(block_data + sizeof(BDBGeneralDefinitions) + i * definitions->child_device_size));
                if (child->device_type == DeviceType::None)
                    continue;

                auto ddi = ddi_from_dvo_port(child->dvo_port);
                if (!ddi.has_value())
                    continue;

                TRY(connectors.try_set(ddi.value(),
                    ConnectorInfo {
                        .type = TRY(connector_type_from_device_type(child->device_type)),
                        .vbt_ddc_pin = child->ddc_pin,
                    }));
            }

            return connectors;
        }

        position = block_data + block_size;
    }

    dbgln("VBT: General definitions block not found");
    return EINVAL;
}

StringView connector_type_name(ConnectorType type)
{
    switch (type) {
    case ConnectorType::HDMI:
        return "HDMI"sv;
    case ConnectorType::DisplayPort:
        return "DisplayPort"sv;
    case ConnectorType::DisplayPortDualMode:
        return "DisplayPort (dual mode)"sv;
    case ConnectorType::EmbeddedDisplayPort:
        return "eDP"sv;
    }

    VERIFY_NOT_REACHED();
}

}
