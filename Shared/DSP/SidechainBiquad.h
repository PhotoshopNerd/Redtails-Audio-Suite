#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace redtails::dsp
{

enum class FilterType
{
    LowPass = 0,
    BandPass,
    HighPass,
    Notch
};

/**
 * Standard Direct-Form II Transposed biquad for static or slowly modulated
 * sidechain filtering and band-splitting (e.g., Redtails De-Esser).
 */
class SidechainBiquad
{
public:
    SidechainBiquad() = default;

    void prepare(double newSampleRate) noexcept
    {
        sampleRate = std::max(8000.0, newSampleRate);
        reset();
        updateCoefficients();
    }

    void setSampleRate(double newSampleRate) noexcept
    {
        prepare(newSampleRate);
    }

    void reset() noexcept
    {
        z1 = 0.0;
        z2 = 0.0;
    }

    void setParameters(FilterType newType, double newFreqHz, double newQ) noexcept
    {
        type   = newType;
        freqHz = std::clamp(newFreqHz, 15.0, sampleRate * 0.48);
        q      = std::clamp(newQ, 0.1, 24.0);
        updateCoefficients();
    }

    void setLowPass(double newFreqHz, double newQ = 0.7071067811865475) noexcept
    {
        setParameters(FilterType::LowPass, newFreqHz, newQ);
    }

    void setBandPass(double newFreqHz, double newQ = 1.0) noexcept
    {
        setParameters(FilterType::BandPass, newFreqHz, newQ);
    }

    void setHighPass(double newFreqHz, double newQ = 0.7071067811865475) noexcept
    {
        setParameters(FilterType::HighPass, newFreqHz, newQ);
    }

    void setNotch(double newFreqHz, double newQ = 1.0) noexcept
    {
        setParameters(FilterType::Notch, newFreqHz, newQ);
    }

    inline float processSample(float input) noexcept
    {
        const double x = static_cast<double>(input);
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;

        // Denormal protection
        if (std::abs(z1) < 1.0e-24) z1 = 0.0;
        if (std::abs(z2) < 1.0e-24) z2 = 0.0;

        return static_cast<float>(y);
    }

    void processBlock(float* samples, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
            samples[i] = processSample(samples[i]);
    }

private:
    void updateCoefficients() noexcept
    {
        constexpr double twoPi = 6.28318530717958647692;
        const double w0    = twoPi * freqHz / sampleRate;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        const double alpha = sinW0 / (2.0 * q);

        double rawB0 = 1.0, rawB1 = 0.0, rawB2 = 0.0;
        const double rawA0 = 1.0 + alpha;
        const double rawA1 = -2.0 * cosW0;
        const double rawA2 = 1.0 - alpha;

        switch (type)
        {
            case FilterType::LowPass:
                rawB0 = (1.0 - cosW0) * 0.5;
                rawB1 = 1.0 - cosW0;
                rawB2 = (1.0 - cosW0) * 0.5;
                break;

            case FilterType::BandPass:
                rawB0 = alpha;
                rawB1 = 0.0;
                rawB2 = -alpha;
                break;

            case FilterType::HighPass:
                rawB0 = (1.0 + cosW0) * 0.5;
                rawB1 = -(1.0 + cosW0);
                rawB2 = (1.0 + cosW0) * 0.5;
                break;

            case FilterType::Notch:
                rawB0 = 1.0;
                rawB1 = -2.0 * cosW0;
                rawB2 = 1.0;
                break;
        }

        const double invA0 = 1.0 / rawA0;
        b0 = rawB0 * invA0;
        b1 = rawB1 * invA0;
        b2 = rawB2 * invA0;
        a1 = rawA1 * invA0;
        a2 = rawA2 * invA0;
    }

    double sampleRate = 44100.0;
    FilterType type   = FilterType::LowPass;
    double freqHz     = 1000.0;
    double q          = 0.7071067811865475;

    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;
};

/**
 * Cytomic Zero-Delay-Feedback State Variable Filter (SVF).
 * Remains unconditionally stable under rapid audio-rate envelope and LFO sweeps
 * at high Q values (up to Q = 12+) for Redtails Filter.
 */
class ResonantSVF
{
public:
    ResonantSVF() = default;

    void prepare(double newSampleRate) noexcept
    {
        sampleRate = std::max(8000.0, newSampleRate);
        reset();
        updateCoefficients();
    }

    void reset() noexcept
    {
        ic1eq = 0.0;
        ic2eq = 0.0;
    }

    void setType(FilterType newType) noexcept
    {
        type = newType;
    }

    void setCutoffAndResonance(double newCutoffHz, double newQ) noexcept
    {
        const double clampedFreq = std::clamp(newCutoffHz, 20.0, sampleRate * 0.475);
        const double clampedQ    = std::clamp(newQ, 0.5, 20.0);

        if (std::abs(clampedFreq - cutoffHz) > 1.0e-4 || std::abs(clampedQ - q) > 1.0e-5)
        {
            cutoffHz = clampedFreq;
            q        = clampedQ;
            updateCoefficients();
        }
    }

    inline float processSample(float input) noexcept
    {
        const double v0 = static_cast<double>(input);
        const double v3 = v0 - ic2eq;
        const double v1 = a1 * ic1eq + a2 * v3;
        const double v2 = ic2eq + a2 * ic1eq + a3 * v3;

        ic1eq = 2.0 * v1 - ic1eq;
        ic2eq = 2.0 * v2 - ic2eq;

        if (std::abs(ic1eq) < 1.0e-24) ic1eq = 0.0;
        if (std::abs(ic2eq) < 1.0e-24) ic2eq = 0.0;

        switch (type)
        {
            case FilterType::LowPass:  return static_cast<float>(v2);
            case FilterType::BandPass: return static_cast<float>(v1);
            case FilterType::HighPass: return static_cast<float>(v0 - k * v1 - v2);
            case FilterType::Notch:    return static_cast<float>(v0 - k * v1);
        }

        return static_cast<float>(v2);
    }

    double getCutoffHz() const noexcept { return cutoffHz; }
    double getResonanceQ() const noexcept { return q; }

private:
    void updateCoefficients() noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        g  = std::tan(pi * cutoffHz / sampleRate);
        k  = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    double sampleRate = 44100.0;
    FilterType type   = FilterType::LowPass;
    double cutoffHz   = 1000.0;
    double q          = 0.7071067811865475;

    double g  = 0.0;
    double k  = 1.4142135623730951;
    double a1 = 0.0;
    double a2 = 0.0;
    double a3 = 0.0;

    double ic1eq = 0.0;
    double ic2eq = 0.0;
};

/**
 * Convenience stereo wrapper sharing identical coefficients across L/R channels
 * while maintaining independent filter states.
 */
class StereoResonantSVF
{
public:
    void prepare(double newSampleRate) noexcept
    {
        for (auto& ch : channels)
            ch.prepare(newSampleRate);
    }

    void reset() noexcept
    {
        for (auto& ch : channels)
            ch.reset();
    }

    void setType(FilterType newType) noexcept
    {
        for (auto& ch : channels)
            ch.setType(newType);
    }

    void setCutoffAndResonance(double cutoffHz, double q) noexcept
    {
        for (auto& ch : channels)
            ch.setCutoffAndResonance(cutoffHz, q);
    }

    inline float processSample(int channel, float input) noexcept
    {
        const size_t idx = (channel <= 0) ? 0u : 1u;
        return channels[idx].processSample(input);
    }

private:
    std::array<ResonantSVF, 2> channels;
};

} // namespace redtails::dsp
