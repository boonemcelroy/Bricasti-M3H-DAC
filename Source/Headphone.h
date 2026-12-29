// The sound of the first-generation Audeze LCD-5, apart from its electrical load.
//
// The bands are fitted to the average of two independent measurements (oratory1990's, and crinacle's
// on a GRAS 43AG-7, reconstructed from AutoEq's correction profile for it), each taken relative to loudspeakers that measure flat in a treated room, as
// estimated by the Harman over-ear 2018 curve without its bass shelf. The rise that every headphone
// needs at 3 kHz to imitate the outer ear is therefore left out: the listener's own ears add it.
//
// The two measurements agree within 0.4 dB RMS from 30 Hz to 8 kHz and the fit follows their average
// within 0.6 dB. Above about 9 kHz test heads are not reliable, so the narrow notch and the final
// rise they show are replaced by a smooth shelf.
#pragma once

#include "Filters.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace esco
{
enum class Shape { LowShelf, Bell, HighShelf };

struct Band
{
    Shape shape;
    double hz, q, db;
};

inline constexpr Band lcd5Bands[] =
{
    { Shape::LowShelf,    46.8, 0.833, -1.72 },
    { Shape::Bell,       547.9, 1.019, -0.96 },
    { Shape::Bell,      1328.4, 1.687,  2.06 },
    { Shape::Bell,      2149.5, 2.268, -3.27 },
    { Shape::Bell,      3250.8, 1.643,  2.28 },
    { Shape::Bell,      7614.8, 1.495, -4.80 },
    { Shape::HighShelf, 7263.5, 0.300, -5.11 },
};

// Minimum phase, so it adds no latency. Trapezoidal state-variable sections keep their precision
// at low frequencies even at 768 kHz.
class HeadphoneSound
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        for (int i = 0; i < numBands; ++i)
        {
            const auto& b = lcd5Bands[i];
            auto& s = sections[i];
            const double a = std::pow (10.0, b.db / 40.0);
            s.g = std::tan (pi * b.hz / rate);
            s.k = 1.0 / b.q;
            if (b.shape == Shape::Bell)          { s.k /= a; s.m0 = 1.0; s.m1 = s.k * (a * a - 1.0); s.m2 = 0.0; }
            else if (b.shape == Shape::LowShelf) { s.g /= std::sqrt (a); s.m0 = 1.0; s.m1 = s.k * (a - 1.0); s.m2 = a * a - 1.0; }
            else                                 { s.g *= std::sqrt (a); s.m0 = a * a; s.m1 = s.k * (1.0 - a) * a; s.m2 = 1.0 - a * a; }
            s.a1 = 1.0 / (1.0 + s.g * (s.g + s.k));
            s.a2 = s.g * s.a1;
            s.a3 = s.g * s.a2;
        }

        // Equal loudness for pink noise with the K-weighting of ITU-R BS.1770, 20 Hz to 20 kHz
        double flat = 0.0, coloured = 0.0;
        for (double hz = 20.0; hz < 20000.0; hz *= 1.01)
        {
            const double w = std::norm (kWeighting (hz));
            flat += w;
            coloured += w * std::norm (sectionsResponse (hz));
        }
        gain = std::sqrt (flat / coloured);
        reset();
    }

    void reset() noexcept { for (auto& s : sections) s.ic1 = s.ic2 = 0.0; }

    double process (double v) noexcept
    {
        for (auto& s : sections)
        {
            const double v3 = v - s.ic2;
            const double v1 = s.a1 * s.ic1 + s.a2 * v3;
            const double v2 = s.ic2 + s.a2 * s.ic1 + s.a3 * v3;
            s.ic1 = 2.0 * v1 - s.ic1;
            s.ic2 = 2.0 * v2 - s.ic2;
            v = s.m0 * v + s.m1 * v1 + s.m2 * v2;
        }
        return v * gain;
    }

    std::complex<double> response (double hz) const { return gain * sectionsResponse (hz); }

private:
    struct Section { double g, k, a1, a2, a3, m0, m1, m2, ic1 = 0.0, ic2 = 0.0; };
    static constexpr int numBands = (int) (sizeof (lcd5Bands) / sizeof (lcd5Bands[0]));

    std::complex<double> sectionsResponse (double hz) const
    {
        std::complex<double> h (1.0, 0.0);
        for (const auto& s : sections)
        {
            const std::complex<double> p (0.0, std::tan (pi * hz / rate) / s.g);
            h *= s.m0 + (s.m1 * p + s.m2) / (p * p + s.k * p + 1.0);
        }
        return h;
    }

    // Analogue form of the two BS.1770 filters: a high-frequency shelf and a high-pass
    static std::complex<double> kWeighting (double hz)
    {
        const std::complex<double> p (0.0, hz / 1681.97), r (0.0, hz / 38.135);
        const double high = 1.58486, middle = 1.25872, q = 0.70718;
        return (high * p * p + middle / q * p + 1.0) / (p * p + p / q + 1.0)
             * (r * r) / (r * r + r / 0.50033 + 1.0);
    }

    Section sections[numBands] {};
    double rate = 768000.0, gain = 1.0;
};
}
