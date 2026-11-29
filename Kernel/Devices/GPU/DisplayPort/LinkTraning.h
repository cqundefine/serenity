/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Devices/GPU/DisplayPort/AUX.h>
#include <Kernel/Devices/GPU/DisplayPort/DCPD.h>

namespace Kernel::DisplayPort {

class LinkTrainable : public AUXController {
public:
    virtual ~LinkTrainable() = default;

    virtual ErrorOr<void> set_display_port_training_pattern(DisplayPort::TrainingPatternSet::TrainingPattern pattern) const = 0;
    virtual ErrorOr<void> finish_display_port_training() const = 0;

    ErrorOr<void> train_display_port_link();
};

}
