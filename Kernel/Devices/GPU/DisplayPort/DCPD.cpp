/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Devices/GPU/DisplayPort/DCPD.h>

namespace Kernel::DisplayPort {

u32 link_rate_to_khz(LinkRate link_rate)
{
    switch (link_rate) {
    case LinkRate::RBR:
        return 162000;
    case LinkRate::HBR:
        return 270000;
    case LinkRate::HBR2:
        return 540000;
    case LinkRate::HBR3:
        return 810000;
    default:
        return 0;
    }
}

}
