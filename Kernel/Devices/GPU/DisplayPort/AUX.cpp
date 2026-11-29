/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Array.h>
#include <AK/Endian.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Devices/GPU/DisplayPort/AUX.h>
#include <Kernel/Devices/GPU/DisplayPort/DCPD.h>
#include <Kernel/Library/IORegion.h>
#include <Kernel/Library/StdLib.h>

namespace Kernel::DisplayPort {

enum class AUXCommand : u8 {
    Write = 0b00,
    Read = 0b01,
    I2CWriteStatusUpdate = 0b10,
};

enum class AUXRequestType : u8 {
    I2C = 0,
    Native = 1,
};

struct AUXRequestHeader : public RegisterDescription<AUXRequestHeader, 0> {
    using Storage = u32;

    using IsNative = Field<AUXRequestHeader, 31, 1, AUXRequestType>;
    using MiddleOfTransaction = Field<AUXRequestHeader, 30, 1, bool>;
    using Command = Field<AUXRequestHeader, 28, 2, AUXCommand>;
    using Address = Field<AUXRequestHeader, 8, 20>;
    using LengthMinusOne = Field<AUXRequestHeader, 0, 8, u8>;
};

struct AUXReplyHeader : public RegisterDescription<AUXReplyHeader, 0> {
    using Storage = u8;

    enum class ReplyValue : u8 {
        ACK = 0,
        NACK = 1,
        DEFER = 2,
    };
    using NativeReply = Field<AUXReplyHeader, 4, 2, ReplyValue>;
    using I2CReply = Field<AUXReplyHeader, 6, 2, ReplyValue>;
};

static ErrorOr<void> aux_request(AUXController const& aux, AUXRequestType request_type, AUXCommand const command, bool middle_of_transaction, u32 address, ReadonlyBytes write_data, Bytes read_data)
{
    constexpr size_t MAX_RETRIES_AFTER_DEFER = 32;

    VERIFY(write_data.size() <= MAX_AUX_PAYLOAD_SIZE && read_data.size() <= MAX_AUX_PAYLOAD_SIZE);
    VERIFY(write_data.is_empty() || read_data.is_empty());

    size_t size = write_data.is_empty() ? read_data.size() : write_data.size();

    Array<u8, AUX_HEADER_SIZE + MAX_AUX_PAYLOAD_SIZE> message_buffer {};

    RegisterValue<AUXRequestHeader> request_header { 0 };
    request_header.modify(
        AUXRequestHeader::IsNative::value(request_type),
        AUXRequestHeader::Command::value(command),
        AUXRequestHeader::Address::value(address));

    if (request_type == AUXRequestType::I2C)
        request_header.modify(AUXRequestHeader::MiddleOfTransaction::value(middle_of_transaction));

    size_t message_size = 3;
    if (size > 0) {
        request_header.modify(AUXRequestHeader::LengthMinusOne::value(size - 1));
        memcpy(message_buffer.data() + AUX_HEADER_SIZE, write_data.data(), write_data.size());
        message_size = AUX_HEADER_SIZE + write_data.size();
    }

    u32 request_header_value = AK::convert_between_host_and_big_endian(request_header.raw());
    memcpy(message_buffer.data(), &request_header_value, AUX_HEADER_SIZE);

    for (size_t attempt = 0; attempt < MAX_RETRIES_AFTER_DEFER; attempt++) {
        auto reply = TRY(aux.aux_transfer({ message_buffer.data(), message_size }));
        if (reply.is_empty())
            return EIO;

        RegisterValue<AUXReplyHeader> reply_header { reply[0] };
        auto native_reply = reply_header.get<AUXReplyHeader::NativeReply>();
        auto i2c_reply = reply_header.get<AUXReplyHeader::I2CReply>();

        if (native_reply == AUXReplyHeader::ReplyValue::DEFER || (native_reply == AUXReplyHeader::ReplyValue::ACK && i2c_reply == AUXReplyHeader::ReplyValue::DEFER)) {
            if (request_type == AUXRequestType::I2C && native_reply == AUXReplyHeader::ReplyValue::ACK && command == AUXCommand::Write) {
                request_header.modify(AUXRequestHeader::Command::value(AUXCommand::I2CWriteStatusUpdate));
                u32 request_header_value = AK::convert_between_host_and_big_endian(request_header.raw());
                memcpy(message_buffer.data(), &request_header_value, AUX_HEADER_SIZE);
            }
            microseconds_delay(400);
            continue;
        }

        if (native_reply != AUXReplyHeader::ReplyValue::ACK || i2c_reply != AUXReplyHeader::ReplyValue::ACK) {
            dbgln("DisplayPort: AUX NACK or invalid reply {:#x} from address {:#x}", reply[0], address);
            return EIO;
        }

        if (!read_data.is_empty()) {
            auto received = reply.size() - 1;
            if (received == 0 || received > read_data.size())
                return EIO;

            reply.bytes().slice(1, received).copy_to(read_data);
            return {};
        }

        if (reply.size() > 2 || (reply.size() == 2 && reply[1] != write_data.size()))
            return EIO;

        return {};
    }

    return ETIMEDOUT;
}

// Splits a transfer (of either write_data or read_data) into requests of at most MAX_AUX_PAYLOAD_SIZE bytes.
static ErrorOr<void> aux_request_chunked(AUXController const& aux, AUXRequestType request_type, AUXCommand command, bool middle_of_transaction, u32 address, ReadonlyBytes write_data, Bytes read_data)
{
    VERIFY(write_data.is_empty() || read_data.is_empty());

    size_t total_size = write_data.size() + read_data.size();
    for (size_t offset = 0; offset < total_size; offset += MAX_AUX_PAYLOAD_SIZE) {
        size_t chunk_size = min(MAX_AUX_PAYLOAD_SIZE, total_size - offset);
        auto write_chunk = write_data.is_empty() ? ReadonlyBytes {} : write_data.slice(offset, chunk_size);
        auto read_chunk = read_data.is_empty() ? Bytes {} : read_data.slice(offset, chunk_size);

        u32 chunk_address = request_type == AUXRequestType::Native ? address + offset : address;
        TRY(aux_request(aux, request_type, command, middle_of_transaction, chunk_address, write_chunk, read_chunk));
    }

    return {};
}

ErrorOr<void> AUXController::read_dpcd(u32 address, Bytes data) const
{
    return aux_request_chunked(*this, AUXRequestType::Native, AUXCommand::Read, false, address, {}, data);
}

ErrorOr<void> AUXController::write_dpcd(u32 address, ReadonlyBytes data) const
{
    return aux_request_chunked(*this, AUXRequestType::Native, AUXCommand::Write, false, address, data, {});
}

LinkInformation AUXController::get_max_display_port_link()
{
    auto dcpd = DCPDRegion(0, { *this });

    auto link_rate = dcpd.reg<LinkBandwidthSet>().get<LinkBandwidthSet::LinkRateValue>();
    auto lane_count = dcpd.reg<LaneCountSet>().get<LaneCountSet::LaneCount>();
    return { link_rate, lane_count };
}

void AUXController::set_display_port_link(LinkInformation const& link_info)
{
    auto dcpd = DCPDRegion(0, { *this });
    dcpd.write_reg<LinkBandwidthSet>(LinkBandwidthSet::LinkRateValue::value(link_info.link_rate));
    dcpd.write_reg<LaneCountSet>(LaneCountSet::LaneCount::value(link_info.lane_count));
}

ErrorOr<void> I2COverAUXController::do_transfers(Span<I2C::Transfer> transfers)
{
    if (transfers.is_empty())
        return {};

    u8 last_address = 0;
    bool transaction_open = false;

    auto stop_transaction = [&]() -> ErrorOr<void> {
        if (!transaction_open)
            return {};
        transaction_open = false;
        TRY(aux_request(m_aux_controller, AUXRequestType::I2C, AUXCommand::Read, false, last_address, {}, {}));
        return {};
    };

    auto result = [&]() -> ErrorOr<void> {
        for (auto& transfer : transfers) {
            TRY(transfer.visit(
                [&](I2C::ReadTransfer& read) -> ErrorOr<void> {
                    if (read.target_address > 0x7f)
                        return ENOTSUP;
                    last_address = read.target_address.value();
                    transaction_open = true;
                    TRY(aux_request_chunked(m_aux_controller, AUXRequestType::I2C, AUXCommand::Read, true, last_address, {}, read.data_read));
                    return {};
                },
                [&](I2C::WriteTransfer& write) -> ErrorOr<void> {
                    if (write.target_address > 0x7f)
                        return ENOTSUP;
                    last_address = write.target_address.value();
                    transaction_open = true;
                    TRY(aux_request_chunked(m_aux_controller, AUXRequestType::I2C, AUXCommand::Write, true, last_address, write.data_to_write, {}));
                    return {};
                }));
        }
        return {};
    }();

    auto stop_result = stop_transaction();
    TRY(result);
    return stop_result;
}

}
