/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Array.h>
#include <AK/Format.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Devices/GPU/IntelHD/Connector.h>
#include <Kernel/Devices/GPU/IntelHD/DPLL.h>
#include <Kernel/Library/IOWaits.h>

namespace Kernel::IntelHD {

static ErrorOr<DPLL_CFGCR2::KDivValue> to_kdiv_value(u8 p0)
{
    switch (p0) {
    case 1:
        return DPLL_CFGCR2::KDivValue::_1;
    case 2:
        return DPLL_CFGCR2::KDivValue::_2;
    case 3:
        return DPLL_CFGCR2::KDivValue::_3;
    case 5:
        return DPLL_CFGCR2::KDivValue::_5;
    default:
        return EINVAL;
    }
}

static ErrorOr<DPLL_CFGCR2::PDivValue> to_pdiv_value(u8 p1)
{
    switch (p1) {
    case 1:
        return DPLL_CFGCR2::PDivValue::_1;
    case 2:
        return DPLL_CFGCR2::PDivValue::_2;
    case 3:
        return DPLL_CFGCR2::PDivValue::_3;
    case 7:
        return DPLL_CFGCR2::PDivValue::_7;
    default:
        return EINVAL;
    }
}

static ErrorOr<DPLL_CFGCR2::CentralFrequencyValue> to_central_frequency_value(u32 central_frequency_khz)
{
    switch (central_frequency_khz) {
    case 8400000:
        return DPLL_CFGCR2::CentralFrequencyValue::_8400MHz;
    case 9000000:
        return DPLL_CFGCR2::CentralFrequencyValue::_9000MHz;
    case 9600000:
        return DPLL_CFGCR2::CentralFrequencyValue::_9600MHz;
    default:
        return EINVAL;
    }
}

struct DPLLDivisors {
    u8 p0; // P (1, 2, 3, 7)
    u8 p1; // Q
    u8 p2; // K (1, 2, 3, 5)
};

// Based on Kaby Lake PRM: Volume 12: Page 134: Pseudo-code for HDMI and DVI DPLL Programming
static DPLLDivisors get_dpll_divisors(u32 divisor)
{
    if (divisor % 2 == 0) {
        auto half_divisor = divisor / 2;
        if (half_divisor == 1 || half_divisor == 2 || half_divisor == 3 || half_divisor == 5)
            return { 2, 1, static_cast<u8>(half_divisor) };
        if (half_divisor % 2 == 0)
            return { 2, static_cast<u8>(half_divisor / 2), 2 };
        if (half_divisor % 3 == 0)
            return { 3, static_cast<u8>(half_divisor / 3), 2 };
        if (half_divisor % 7 == 0)
            return { 7, static_cast<u8>(half_divisor / 7), 2 };
        VERIFY_NOT_REACHED();
    }

    switch (divisor) {
    case 3:
    case 9:
        return { 3, 1, static_cast<u8>(divisor / 3) };
    case 5:
        return { 1, 1, 5 };
    case 7:
        return { 7, 1, 1 };
    case 15:
        return { 3, 1, 5 };
    case 21:
        return { 7, 1, 3 };
    case 35:
        return { 7, 1, 5 };
    default:
        VERIFY_NOT_REACHED();
    }
}

struct DPLLConfiguration {
    DPLLDivisors divisors;
    u32 central_frequency_khz;
    u32 dco_frequency_khz;
};

// Based on Kaby Lake PRM: Volume 12: Page 134: Pseudo-code for HDMI and DVI DPLL Programming
static Optional<DPLLConfiguration> calculate_dpll_configuration(u32 symbol_clock_khz)
{
    constexpr u32 MAXIMUM_POSITIVE_DEVIATION = 1;
    constexpr u32 MAXIMUM_NEGATIVE_DEVIATION = 6;

    // clang-format off
    constexpr auto CADIDATE_DIVIDERS = to_array<u32>({
        // Even candidate dividers
        4, 6, 8, 10, 12, 14, 16, 18, 20,
        24, 28, 30, 32, 36, 40, 42, 44, 48,
        52, 54, 56, 60, 64, 66, 68, 70, 72,
        76, 78, 80, 84, 88, 90, 92, 96, 98,
    
        // Odd candidate dividers
        3, 5, 7, 9, 15, 21, 35,
    });
    // clang-format on

    constexpr auto DCO_CENTRAL_FREQUENCIES_KHZ = to_array<u32>({ 9600000, 9000000, 8400000 });

    Optional<DPLLConfiguration> chosen;
    u64 smallest_deviation = 0;
    u64 chosen_central_frequency_khz = 0;

    for (u32 parity = 0; parity < 2; ++parity) {
        for (auto central_frequency_khz : DCO_CENTRAL_FREQUENCIES_KHZ) {
            for (auto divider : CADIDATE_DIVIDERS) {
                if (divider % 2 != parity)
                    continue;

                u64 dco_frequency_khz = static_cast<u64>(symbol_clock_khz) * 5 * divider;
                bool positive = dco_frequency_khz > central_frequency_khz;
                u64 deviation = positive ? dco_frequency_khz - central_frequency_khz : central_frequency_khz - dco_frequency_khz;
                if (deviation * 100 >= static_cast<u64>(central_frequency_khz) * (positive ? MAXIMUM_POSITIVE_DEVIATION : MAXIMUM_NEGATIVE_DEVIATION))
                    continue;
                if (chosen.has_value() && deviation * chosen_central_frequency_khz >= smallest_deviation * central_frequency_khz)
                    continue;

                chosen = DPLLConfiguration {
                    .divisors = get_dpll_divisors(divider),
                    .central_frequency_khz = central_frequency_khz,
                    .dco_frequency_khz = static_cast<u32>(dco_frequency_khz),
                };
                smallest_deviation = deviation;
                chosen_central_frequency_khz = central_frequency_khz;
            }
        }
        if (chosen.has_value())
            break;
    }

    return chosen;
}

struct DCOFrequencyFields {
    u32 integer;
    u32 fraction;
};

static DCOFrequencyFields dco_frequency_fields(u32 frequency_khz)
{
    constexpr u32 reference_frequency_khz = 24000;
    return {
        frequency_khz / reference_frequency_khz,
        (frequency_khz % reference_frequency_khz) * (1u << 15) / reference_frequency_khz,
    };
}

ErrorOr<void> DPLL::set_clock(u32 pixel_clock_in_khz, ConnectorType type)
{
    if (m_enable.get()) {
        m_enable.set(false);
        if (auto result = wait_for_field(m_lock, false, 50000); result.is_error()) {
            dbgln("IntelHD: DPLL {} did not unlock: {}", static_cast<u8>(m_dpll), result.error());
            return result.release_error();
        }
    }

    if (type == ConnectorType::HDMI) {
        // Kaby Lake PRM: Volume 12: Page 134: HDMI and DVI PLL Enable Sequence

        // 1. Configure DPLL_CTRL1 to enable programming, disable SSC, and use HDMI mode.
        m_override.set(true);
        m_ssc.set(false);
        m_hdmi_mode.set(true);

        auto maybe_dpll_configuration = calculate_dpll_configuration(pixel_clock_in_khz);
        if (!maybe_dpll_configuration.has_value()) {
            dbgln("IntelHD: No valid DPLL configuration found for symbol clock {} kHz", pixel_clock_in_khz);
            return ENOTSUP;
        }

        auto dpll_configuration = maybe_dpll_configuration.release_value();
        auto dco_fields = dco_frequency_fields(dpll_configuration.dco_frequency_khz);
        dbgln("IntelHD: DPLL configuration calculated:");
        dbgln("IntelHD: - DCO Frequency: {} kHz", dpll_configuration.dco_frequency_khz);
        dbgln("IntelHD: - Central Frequency: {} kHz", dpll_configuration.central_frequency_khz);
        dbgln("IntelHD: - P0: {}, P1: {}, P2: {}", dpll_configuration.divisors.p0, dpll_configuration.divisors.p1, dpll_configuration.divisors.p2);

        // Restriction: If K (P2) is not 2, Q (P1) MUST be 1 to ensure 50% duty cycle.
        if (dpll_configuration.divisors.p2 != 2)
            VERIFY(dpll_configuration.divisors.p1 == 1);

        // 2. Configure DPLL_CFGCR1 to enable programming and set DCO frequency.
        m_cfgcr1.write(
            DPLL_CFGCR1::FrequencyEnable::value(true),
            DPLL_CFGCR1::DCOInteger::value(dco_fields.integer),
            DPLL_CFGCR1::DCOFraction::value(dco_fields.fraction));

        // 3. Configure DPLL_CFGCR2 to set the dividers and DCO central frequency.
        m_cfgcr2.write(
            DPLL_CFGCR2::QDivRatio::value(dpll_configuration.divisors.p1),
            DPLL_CFGCR2::QDivMode::value(dpll_configuration.divisors.p1 != 1),
            DPLL_CFGCR2::KDiv::value(TRY(to_kdiv_value(dpll_configuration.divisors.p2))),
            DPLL_CFGCR2::PDiv::value(TRY(to_pdiv_value(dpll_configuration.divisors.p0))),
            DPLL_CFGCR2::CentralFrequency::value(TRY(to_central_frequency_value(dpll_configuration.central_frequency_khz))));

        // FIXME: 4. Read back DPLL_CTRL1, DPLL_CFGCR1, and DPLL_CFGCR2 ensure writes completed before the next step.

        // 5. Enable DPLL through LCPLL2_CTL (DPLL1), WRPLL_CTL1 (DPLL2), or WRPL_CTL2 (DPLL3).
        m_enable.set(true);

        // FIXME: Figure out if this is needed
        (void)m_cfgcr2.raw();
        microseconds_delay(10);

        // 6. Wait for PLL lock status in DPLL_STATUS.
        if (auto result = wait_for_field(m_lock, true, 50000); result.is_error()) {
            dbgln("IntelHD: DPLL {} did not lock in HDMI mode: {}", static_cast<u8>(m_dpll), result.error());
            return result.release_error();
        }

        // 7. For each DDI that will use this DPLL. Configure DPLL_CTRL2 to turn on the clock for the DDI and
        //    map the DPLL to the DDI.
        // NOTE: This is done by the DDI class
    } else {
        // Kaby Lake PRM: Volume 12: Page 133: DisplayPort PLL Enable Sequence

        // 1. Configure DPLL_CTRL1 to enable programming, set SSC enable/disable (no SSC for DPLL0), select
        //    DP mode, and set link rate.
        m_override.set(true);
        m_ssc.set(true);
        m_hdmi_mode.set(false);
        // FIXME: Don't hardcode this
        m_link_rate.set(DPLL_CTRL1::LinkRate::_1350MHz);

        // FIXME: 2. Read back DPLL_CTRL1 to ensure writes completed before the next step.

        // 3. Enable DPLL through LCPLL1_CTL (DPLL0), LCPLL2_CTL (DPLL1), WRPLL_CTL1 (DPLL2), or WRPL_CTL2 (DPLL3).
        m_enable.set(true);

        // FIXME: Figure out if this is needed
        (void)m_cfgcr2.raw();
        microseconds_delay(10);

        // 4. Wait for PLL lock status in DPLL_STATUS.
        if (auto result = wait_for_field(m_lock, true, 50000); result.is_error()) {
            dbgln("IntelHD: DPLL {} did not lock in DP mode: {}", static_cast<u8>(m_dpll), result.error());
            return result.release_error();
        }

        // 5. For each DDI that will use this DPLL. Configure DPLL_CTRL2 to turn on the clock for the DDI and
        //    map the DPLL to the DDI.
        // NOTE: This is done by the DDI class
    }

    return {};
}

}
