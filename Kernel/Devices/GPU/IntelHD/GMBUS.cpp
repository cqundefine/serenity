/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ScopeGuard.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Devices/GPU/IntelHD/GMBUS.h>
#include <Kernel/Devices/GPU/IntelHD/Registers.h>

namespace Kernel::IntelHD {

static constexpr size_t MAX_GMBUS_BYTE_COUNT = 256;

I2COverGMBUS::I2COverGMBUS(u8 ddc_pin, MMIORegion region)
    : m_ddc_pin(ddc_pin)
    , m_gmbus0(region.reg<GMBUS0>())
    , m_gmbus1(region.reg<GMBUS1>())
    , m_gmbus2(region.reg<GMBUS2>())
    , m_gmbus3(region.reg<GMBUS3>())
{
}

ErrorOr<void> I2COverGMBUS::do_transfers(Span<I2C::Transfer> transfers)
{
    if (m_gmbus0.raw() != 0)
        TRY(wait_for_gmbus(GMBUSWait::NotActive));

    bool completed = false;
    auto cleanup = ScopeGuard([&] {
        if (!completed) {
            if (m_gmbus2.get<GMBUS2::Error>())
                (void)wait_for_gmbus(GMBUSWait::NotActive);

            m_gmbus1.write(GMBUS1::SoftwareClearInterrupt::value(true));
            m_gmbus1.write_raw(0);
        }

        m_gmbus0.write_raw(0);
        (void)wait_for_gmbus(GMBUSWait::NotActive);
    });

    if (m_ddc_pin > 0b111)
        return ENOTSUP;

    m_gmbus0.write(GMBUS0::DDCPin::value(m_ddc_pin));

    for (size_t i = 0; i < transfers.size(); i++) {
        // FIXME: This is ugly, but maybe needed to ensure an indexed read is done in one cycle
        if (i + 1 < transfers.size() && transfers[i].has<I2C::WriteTransfer>() && transfers[i + 1].has<I2C::ReadTransfer>()) {
            auto& write = transfers[i].get<I2C::WriteTransfer>();
            auto& read = transfers[i + 1].get<I2C::ReadTransfer>();

            if (read.target_address > 0x7F || write.target_address > 0x7F)
                return ENOTSUP;

            if (write.target_address == read.target_address && write.data_to_write.size() == 1 && !read.data_read.is_empty() && read.data_read.size() <= MAX_GMBUS_BYTE_COUNT) {
                TRY(read_chunk(write.target_address.value(), read.data_read, write.data_to_write[0]));
                i++;
                continue;
            }
        }

        TRY(transfers[i].visit(
            [&](I2C::ReadTransfer& read) -> ErrorOr<void> {
                if (read.target_address > 0x7F)
                    return ENOTSUP;

                for (size_t offset = 0; offset < read.data_read.size(); offset += MAX_GMBUS_BYTE_COUNT)
                    TRY(read_chunk(read.target_address.value(), read.data_read.slice(offset, min(MAX_GMBUS_BYTE_COUNT, read.data_read.size() - offset)), {}));
                return {};
            },
            [&](I2C::WriteTransfer& write) -> ErrorOr<void> {
                if (write.target_address > 0x7F)
                    return ENOTSUP;

                for (size_t offset = 0; offset < write.data_to_write.size(); offset += MAX_GMBUS_BYTE_COUNT)
                    TRY(write_chunk(write.target_address.value(), write.data_to_write.slice(offset, min(MAX_GMBUS_BYTE_COUNT, write.data_to_write.size() - offset))));
                return {};
            }));
    }

    m_gmbus1.write(GMBUS1::SoftwareReady::value(true), GMBUS1::BusCycleStop::value(true));
    TRY(wait_for_gmbus(GMBUSWait::NotActive));

    completed = true;
    return {};
}

ErrorOr<void> I2COverGMBUS::read_chunk(u8 address, Bytes data, Optional<u8> index) const
{
    VERIFY(!data.is_empty() && data.size() <= MAX_GMBUS_BYTE_COUNT);

    m_gmbus1.write(
        GMBUS1::SoftwareReady::value(true),
        GMBUS1::BusCycleWait::value(true),
        GMBUS1::BusCycleIndex::value(index.has_value()),
        GMBUS1::TotalByteCount::value(data.size()),
        GMBUS1::SlaveRegisterIndex::value(index.value_or(0)),
        GMBUS1::SlaveAddress::value(address),
        GMBUS1::Direction::value(true));

    for (size_t offset = 0; offset < data.size(); offset += sizeof(u32)) {
        TRY(wait_for_gmbus(GMBUSWait::HardwareReady));

        u32 word = m_gmbus3.raw();
        for (size_t i = 0; i < sizeof(u32) && offset + i < data.size(); i++)
            data[offset + i] = (word >> (8 * i)) & 0xff;
    }

    TRY(wait_for_gmbus(GMBUSWait::WaitPhase));
    return {};
}

ErrorOr<void> I2COverGMBUS::write_chunk(u8 address, ReadonlyBytes data) const
{
    VERIFY(!data.is_empty() && data.size() <= MAX_GMBUS_BYTE_COUNT);

    auto pack_word = [&](size_t offset) {
        u32 word = 0;
        for (size_t i = 0; i < sizeof(u32) && offset + i < data.size(); i++)
            word |= static_cast<u32>(data[offset + i]) << (8 * i);
        return word;
    };

    m_gmbus3.write_raw(pack_word(0));
    m_gmbus1.write(
        GMBUS1::SoftwareReady::value(true),
        GMBUS1::BusCycleWait::value(true),
        GMBUS1::TotalByteCount::value(data.size()),
        GMBUS1::SlaveAddress::value(address),
        GMBUS1::Direction::value(false));

    for (size_t offset = sizeof(u32); offset < data.size(); offset += sizeof(u32)) {
        TRY(wait_for_gmbus(GMBUSWait::HardwareReady));
        m_gmbus3.write_raw(pack_word(offset));
    }

    TRY(wait_for_gmbus(GMBUSWait::WaitPhase));
    return {};
}

ErrorOr<void> I2COverGMBUS::wait_for_gmbus(GMBUSWait wait) const
{
    for (size_t elapsed_us = 0; elapsed_us < 50000; elapsed_us += 100) {
        if (wait != GMBUSWait::NotActive && m_gmbus2.get<GMBUS2::Error>()) {
            return ENXIO;
        }

        switch (wait) {
        case GMBUSWait::NotActive:
            if (!m_gmbus2.get<GMBUS2::Active>())
                return {};
            break;
        case GMBUSWait::WaitPhase:
            if (m_gmbus2.get<GMBUS2::HardwareWaitPhase>())
                return {};
            break;
        case GMBUSWait::HardwareReady:
            if (m_gmbus2.get<GMBUS2::HardwareReady>())
                return {};
            break;
        }

        microseconds_delay(100);
    }

    return ETIMEDOUT;
}

}
