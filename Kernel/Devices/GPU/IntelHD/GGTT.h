/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/NonnullOwnPtr.h>
#include <AK/Vector.h>
#include <Kernel/Memory/PhysicalAddress.h>
#include <Kernel/Memory/Region.h>

namespace Kernel::IntelHD {

static constexpr size_t GGTT_PAGE_SIZE = 4096;
// FIXME: Does this alignment apply to other things than surface addresses
static constexpr size_t GGTT_ALIGNMENT = 256 * KiB;

class GGTT {
public:
    GGTT(u64 volatile* entries, size_t usable_size, PhysicalAddress aperture_address)
        : m_entries(entries)
        , m_usable_size(usable_size)
        , m_aperture_address(aperture_address)
    {
    }

    struct Allocation {
        NonnullOwnPtr<Memory::Region> region;
        size_t offset;
    };

    ErrorOr<NonnullOwnPtr<Allocation>> allocate(size_t size, StringView name);

    enum class RangeKind {
        Used,
        Reserved,
        FirmwareReclaimable,
    };
    ErrorOr<void> reserve(size_t offset, size_t size, RangeKind kind);

    PhysicalAddress aperture_address(size_t offset) const { return m_aperture_address.offset(offset); }

private:
    bool range_collides(size_t start, size_t size) const;

    u64 volatile* m_entries;
    size_t m_usable_size;
    PhysicalAddress m_aperture_address;

    struct MemoryRange {
        size_t start;
        size_t size;

        RangeKind kind;

        bool overlaps(size_t start, size_t size) const
        {
            return this->start < start + size && start < this->start + this->size;
        }
    };

    Vector<MemoryRange> m_memory_ranges;
};

}
