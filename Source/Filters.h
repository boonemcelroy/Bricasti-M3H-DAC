// The digital filters.
//
// Reconstruction: the converter's own filter, as a doubling interpolator with a linear-phase and a
// minimum-phase setting. Both have the same frequency response, as reported for the hardware.
// HalfBand: the remaining doublings up to the circuit's rate, and the way back down to the host's.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace esco
{
inline constexpr double pi = 3.14159265358979323846;

inline double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 200 && term > sum * 1.0e-18; ++k) { term *= (0.5 * x / k) * (0.5 * x / k); sum += term; }
    return sum;
}

inline double dot (const double* a, const double* b, int n) noexcept
{
    double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
    int i = 0;
    for (; i + 4 <= n; i += 4)
    {
        s0 += a[i] * b[i];         s1 += a[i + 1] * b[i + 1];
        s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3];
    }
    for (; i < n; ++i) s0 += a[i] * b[i];
    return (s0 + s1) + (s2 + s3);
}

// The newest sample comes first in the block that push() returns
class History
{
public:
    void resize (int n) { length = n; data.assign ((size_t) (2 * n), 0.0); pos = 0; }
    void clear() { std::fill (data.begin(), data.end(), 0.0); pos = 0; }
    const double* push (double v) noexcept
    {
        pos = pos == 0 ? length - 1 : pos - 1;
        data[(size_t) pos] = data[(size_t) (pos + length)] = v;
        return data.data() + pos;
    }
private:
    std::vector<double> data;
    int length = 1, pos = 0;
};

class Reconstruction
{
public:
    // Band edges are fractions of the host's sample rate
    void design (double passEdge, double stopEdge, double stopDb)
    {
        const double width = pi * (stopEdge - passEdge);                 // radians at the doubled rate
        const double beta = 0.1102 * (stopDb - 8.7);
        int n = (int) std::ceil ((stopDb - 7.95) / (2.285 * width)) + 1;
        n |= 1;
        const int centre = (n - 1) / 2;
        const double cutoff = 0.5 * (passEdge + stopEdge);               // cycles per host sample

        std::vector<double> linear ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double t = i - centre, r = t / (centre + 1.0);
            const double s = t == 0.0 ? cutoff : std::sin (pi * cutoff * t) / (pi * t);
            linear[(size_t) i] = s * besselI0 (beta * std::sqrt (1.0 - r * r)) / besselI0 (beta);
        }
        balance (linear);

        auto minimum = minimumPhase (linear);
        balance (minimum);
        // Line the bass of the two settings up in time, so that switching neither jumps nor changes latency
        double lag = 0.0, sum = 0.0;
        for (int i = 0; i < n; ++i) { lag += i * minimum[(size_t) i]; sum += minimum[(size_t) i]; }
        const int pad = std::max (0, (int) std::lround (centre - lag / sum));

        taps = (n + pad + 1) / 2 + 1;
        for (auto& set : phase) for (auto& p : set) p.assign ((size_t) taps, 0.0);
        for (int i = 0; i < n; ++i)
        {
            phase[0][i & 1][(size_t) (i / 2)] = 2.0 * linear[(size_t) i];
            phase[1][(i + pad) & 1][(size_t) ((i + pad) / 2)] = 2.0 * minimum[(size_t) i];
        }
        delay = centre;
        history.resize (taps);
    }

    void reset() { history.clear(); }
    int delayAtHigherRate() const { return delay; }

    // blend 0 is linear phase, 1 is minimum phase
    void process (double in, double blend, double& first, double& second) noexcept
    {
        const double* h = history.push (in);
        first = second = 0.0;
        if (blend < 1.0) { first += (1.0 - blend) * dot (phase[0][0].data(), h, taps); second += (1.0 - blend) * dot (phase[0][1].data(), h, taps); }
        if (blend > 0.0) { first += blend * dot (phase[1][0].data(), h, taps);         second += blend * dot (phase[1][1].data(), h, taps); }
    }

private:
    using C = std::complex<double>;

    // Both halves of the interpolator must have identical gain at DC
    static void balance (std::vector<double>& t)
    {
        double sum[2] = { 0.0, 0.0 };
        for (size_t i = 0; i < t.size(); ++i) sum[i & 1] += t[i];
        for (size_t i = 0; i < t.size(); ++i) t[i] *= 0.5 / sum[i & 1];
    }

    static void fft (std::vector<C>& a, bool inverse)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double angle = (inverse ? 2.0 : -2.0) * pi / (double) len;
            std::vector<C> w (len / 2);
            for (size_t k = 0; k < len / 2; ++k) w[k] = std::polar (1.0, angle * (double) k);
            for (size_t i = 0; i < n; i += len)
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const C u = a[i + k], v = a[i + k + len / 2] * w[k];
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                }
        }
        if (inverse) for (auto& v : a) v /= (double) n;
    }

    // Same magnitude response with all the ringing moved after the peak, by the cepstral method
    static std::vector<double> minimumPhase (const std::vector<double>& t)
    {
        const size_t n = 32768;
        std::vector<C> a (n);
        for (size_t i = 0; i < t.size(); ++i) a[i] = t[i];
        fft (a, false);
        for (auto& v : a) v = std::log (std::max (std::abs (v), 1.0e-8));
        fft (a, true);
        for (size_t i = 1; i < n / 2; ++i) { a[i] *= 2.0; a[n - i] = 0.0; }
        fft (a, false);
        for (auto& v : a) v = std::exp (v);
        fft (a, true);
        std::vector<double> out (t.size());
        for (size_t i = 0; i < out.size(); ++i) out[i] = a[i].real();
        return out;
    }

    std::vector<double> phase[2][2];
    History history;
    int taps = 0, delay = 0;
};

class HalfBand
{
public:
    // passEdge is a fraction of the lower of the two rates. The stopband starts at 1 - passEdge.
    void design (double passEdge, double stopDb)
    {
        const double width = pi * (1.0 - 2.0 * passEdge);
        const double beta = 0.1102 * (stopDb - 8.7);
        const int order = (int) std::ceil ((stopDb - 7.95) / (2.285 * width));
        half = std::max (2, (order / 2 + 2) / 2);
        const int centre = 2 * half - 1;
        taps.assign ((size_t) (2 * half), 0.0);
        double sum = 0.0;
        for (int i = 0; i < 2 * half; ++i)
        {
            const double t = 2.0 * i - centre, r = t / (centre + 1.0);
            taps[(size_t) i] = std::sin (0.5 * pi * t) / (pi * t) * besselI0 (beta * std::sqrt (1.0 - r * r)) / besselI0 (beta);
            sum += taps[(size_t) i];
        }
        for (auto& t : taps) t *= 0.5 / sum;
        main.resize (2 * half);
        held.resize (half + 1);
    }

    void reset() { main.clear(); held.clear(); }
    int delayAtHigherRate() const { return 2 * half - 1; }

    void up (double in, double& first, double& second) noexcept
    {
        const double* h = main.push (in);
        first = 2.0 * dot (taps.data(), h, 2 * half);
        second = h[half - 1];
    }

    double down (double first, double second) noexcept
    {
        const double* h = main.push (first);
        const double* c = held.push (second);
        return dot (taps.data(), h, 2 * half) + 0.5 * c[half];
    }

private:
    std::vector<double> taps;
    History main, held;
    int half = 2;
};
}
