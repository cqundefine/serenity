/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ScopeGuard.h>
#include <Kernel/Arch/MemoryFences.h>
#include <Kernel/Devices/GPU/IntelHD/GGTT.h>
#include <Kernel/Memory/MemoryManager.h>

namespace Kernel::IntelHD {

ErrorOr<NonnullOwnPtr<GGTT::Allocation>> GGTT::allocate(size_t size, StringView name)
{
    VERIFY(size > 0);
    size = TRY(Memory::page_round_up(size));

    if (size > m_usable_size) {
        dbgln("IntelHD: GGTT allocation is too large");
        return ENOSPC;
    }

    size_t first_entry = 0;
    bool found = false;
    for (; first_entry * GGTT_PAGE_SIZE + size <= m_usable_size - 16 * MiB; first_entry += GGTT_ALIGNMENT / GGTT_PAGE_SIZE) {
        if (!range_collides(first_entry * GGTT_PAGE_SIZE, size)) {
            found = true;
            break;
        }
    }

    if (!found)
        return ENOSPC;

    auto region = TRY(MM.allocate_kernel_region(size, name, Memory::Region::Access::ReadWrite, AllocationStrategy::AllocateNow, Memory::MemoryType::NonCacheable));
    size_t page_count = size / GGTT_PAGE_SIZE;
    for (size_t i = 0; i < page_count; ++i)
        m_entries[first_entry + i] = region->physical_page(i)->paddr().get() | 1;

    TRY(m_memory_ranges.try_append({
        .start = first_entry * GGTT_PAGE_SIZE,
        .size = size,
        .kind = GGTT::RangeKind::Used,
    }));
    return adopt_nonnull_own_or_enomem(new (nothrow) GGTT::Allocation { move(region), first_entry * GGTT_PAGE_SIZE });
}

ErrorOr<void> GGTT::reserve(size_t offset, size_t size, RangeKind kind)
{
    if (offset >= m_usable_size || size == 0)
        return {};

    dbgln("IntelHD: Reserving GGTT range at offset 0x{:x} with size 0x{:x}", offset, size);

    size_t start = offset & ~(GGTT_PAGE_SIZE - 1);
    size_t end = min(TRY(Memory::page_round_up(offset + size)), m_usable_size);
    TRY(m_memory_ranges.try_append({ .start = start, .size = end - start, .kind = kind }));

    return {};
}

bool GGTT::range_collides(size_t start, size_t size) const
{
    for (auto const& range : m_memory_ranges) {
        if (range.overlaps(start, size))
            return true;
    }
    return false;
}

}
