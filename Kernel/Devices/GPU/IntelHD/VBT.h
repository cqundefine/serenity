/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Error.h>
#include <AK/HashMap.h>
#include <AK/Span.h>
#include <AK/StringView.h>
#include <AK/Types.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>

namespace Kernel::IntelHD {

struct ConnectorInfo {
    ConnectorType type;
    u8 vbt_ddc_pin;
};

ErrorOr<HashMap<StringView, ConnectorInfo>> parse_vbt_connectors(ReadonlyBytes bytes);

StringView connector_type_name(ConnectorType);

}
