#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace fgc::dsp
{

/**
 * Physical circuit reference constants derived from the
 * Mad Professor Forest Green Compressor (FGC / FGC_CB) schematic.
 */
struct CircuitConstants
{
    // Input coupling & RF stability (C17=47nF + R1=1M, R3=5.6k + C3=47pF)
    static constexpr float kInputSubsonicCutoffHz = 7.5f;
    static constexpr float kInputRfRollOffHz      = 21500.0f;

    // IC1 (AD797) feedback network & CdS LDR resistance bounds
    static constexpr float kR7MinFeedbackOhm      = 2400.0f;      // R7 (2K4)
    static constexpr float kCompPotMaxOhm         = 500000.0f;    // COMP A500K audio taper
    static constexpr float kR8ShuntRefOhm         = 3600.0f;      // Effective AC shunt impedance (R8 + C5/C8)
    static constexpr float kLdrDarkOhm            = 1200000.0f;   // Unilluminated CdS cell (~1.2 MOhm)
    static constexpr float kLdrMinIlluminatedOhm  = 1150.0f;      // Saturated CdS cell under 5mm Red LED (~1.15 kOhm)

    // Sidechain concertina splitter (Q4 BC550C) + C10/C11 (100nF) + D1/D2 (1N914) + Q2/Q3
    static constexpr float kSidechainHpfHz        = 92.0f;

    // TONE 20KA network (C9=100nF + R12=5K6 / R18=5K6 + C8=22uF) & SUSTAIN (C12/R26)
    static constexpr float kTonePivotHz           = 960.0f;
    static constexpr float kSustainBrillianceHz   = 1750.0f;

    // Output coupling capacitor (C7=1uF + R10=147k)
    static constexpr float kOutputDcBlockHz       = 10.0f;

    // Hard safety clamp ceiling (+12 dBFS) to protect host & monitors
    static constexpr float kSafetyHardLimit       = 4.0f;
};

/**
 * Bit-exact IEEE-754 finite check immune to compiler fast-math flags.
 */
[[nodiscard]] inline bool isFiniteSample (float x) noexcept
{
    const auto bits = std::bit_cast<std::uint32_t> (x);
    return (bits & 0x7f800000u) != 0x7f800000u;
}

/**
 * Flushes denormals/NaN/Inf to 0.0f and applies a safety hard ceiling.
 */
[[nodiscard]] inline float sanitizeSample (float x, float limit = CircuitConstants::kSafetyHardLimit) noexcept
{
    const auto bits = std::bit_cast<std::uint32_t> (x);

    // NaN or +/-Inf check
    if ((bits & 0x7f800000u) == 0x7f800000u)
        return 0.0f;

    // Subnormal or ultra-tiny underflow check (< ~1.17e-38 or < 1e-20)
    if ((bits & 0x7f800000u) == 0u || std::abs (x) < 1.0e-20f)
        return 0.0f;

    return std::clamp (x, -limit, limit);
}

/**
 * Computes a stable 1-pole smoothing coefficient from a time constant in seconds.
 */
[[nodiscard]] inline float calcOnePoleCoeff (float timeSeconds, double sampleRate) noexcept
{
    if (timeSeconds <= 0.00001f || sampleRate <= 0.0)
        return 1.0f;

    const double denom = static_cast<double> (timeSeconds) * sampleRate;
    return static_cast<float> (1.0 - std::exp (-1.0 / denom));
}

/**
 * Pre-warped Topology-Preserving Transform (TPT) integrator gain g = tan(pi * fc / fs) / (1 + tan(...)).
 */
[[nodiscard]] inline float calcTptG (float cutoffHz, double sampleRate) noexcept
{
    if (sampleRate <= 0.0)
        return 0.0f;

    const double nyquistSafeHz = std::clamp (static_cast<double> (cutoffHz), 1.0, sampleRate * 0.45);
    const double wd = std::tan (std::numbers::pi * nyquistSafeHz / sampleRate);
    return static_cast<float> (wd / (1.0 + wd));
}

/**
 * Fast, smooth C2-continuous rational Padé approximation of tanh(x), bounded to [-1, 1].
 */
[[nodiscard]] inline float fastTanh (float x) noexcept
{
    const float xc = std::clamp (x, -4.5f, 4.5f);
    const float x2 = xc * xc;
    return xc * (27.0f + x2) / (27.0f + 9.0f * x2);
}

} // namespace fgc::dsp
