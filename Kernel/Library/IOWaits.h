#pragma once

#include <AK/Error.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Library/IORegion.h>

namespace Kernel {

template<CallableAs<bool> Predicate>
static ErrorOr<void> wait_until(Predicate&& predicate, Optional<size_t> timeout_us, size_t poll_us = 10)
{
    for (size_t waited = 0;; waited += poll_us) {
        if (predicate())
            return {};

        if (timeout_us.has_value() && waited >= timeout_us.value())
            return Error::from_errno(ETIMEDOUT);

        if (timeout_us.has_value())
            microseconds_delay(min(poll_us, timeout_us.value_or(poll_us) - waited));
        else
            microseconds_delay(poll_us);
    }
}

template<typename T, typename Storage>
static ErrorOr<void> wait_for_field(MMIOFieldRef<T, Storage> field, T expected, Optional<size_t> timeout_us, size_t poll_us = 10)
{
    return wait_until([&] { return field.get() == expected; }, timeout_us, poll_us);
}

template<typename Layout, typename Backend, typename... Values>
static ErrorOr<void> wait_for_fields(Register<Layout, Backend> reg, Optional<size_t> timeout_us, Values... v)
{
    static_assert(sizeof...(Values) > 0);
    constexpr size_t poll_us = 10;
    u32 mask = (v.mask | ...);
    u32 bits = (v.bits | ...);
    auto result = wait_until([&] { return (reg.raw() & mask) == bits; }, timeout_us, poll_us);
    if (result.is_error())
        dbgln("Timeout while waiting {}us for register {:p} with mask {:x} and bits {:x}", timeout_us.value_or(0), reg.index(), mask, bits);
    return result;
}

}
