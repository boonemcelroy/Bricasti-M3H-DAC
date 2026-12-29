// The complete signal path, in 64-bit floating point throughout:
// reconstruction filter, clock, converter, output circuit and load, and back to the host's rate.
#pragma once

#include "Circuit.h"
#include "Filters.h"
#include "Headphone.h"
#include <cstdint>

namespace esco
{
// Performance targets at 0 dBFS, 1 kHz
struct Voicing
{
    // Published for the M3H: 0.00025 % THD (-112 dB). Stereophile found the second harmonic the strongest
    // in the related M21's delta-sigma converter; the exact split is inferred from that.
    double secondDb = -113.4, thirdDb = -117.9, fifthDb = -128.9;
    // What Body at 100 % adds of each harmonic, and how fast it falls towards 0 %.
    // This is a voicing choice, not a hardware figure.
    double secondFull = -40.5, thirdFull = -50.0, fifthFull = -74.0;
    double secondRange = 63.0, thirdRange = 58.0, fifthRange = 45.0;
    // A-weighted noise. Line: measured by Hi-Fi News. Headphone: published, and measured the same.
    double lineNoiseDbA = -114.5, phonesNoiseDbA = -116.3;
    double jitterBase = 8.0e-12, jitterHigh = 6.0e-12;         // published, at 48 and 96 kHz
};

struct Settings
{
    bool minimumPhase = true;
    Output output = Output::Headphone;
    bool invert = false;
    double body = 0.35;                                        // 0 to 1
    double trimDb = 0.0;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        hostRate = sampleRate;
        stages = sampleRate < 64000.0 ? 4 : sampleRate < 128000.0 ? 3 : sampleRate < 256000.0 ? 2 : 1;
        rate = sampleRate * (1 << stages);

        const auto edges = filterEdges (sampleRate);
        int late = 1;                                          // the clock model looks one sample ahead
        for (auto& ch : channels)
        {
            ch.reconstruction.design (edges.pass, edges.stop, 110.0);
            for (int s = 0; s < stages; ++s)
            {
                const double edge = 0.5 / (1 << s);
                if (s > 0) ch.up[s].design (edge, 130.0);
                ch.down[s].design (s == 0 ? 0.488 : edge, 130.0);
            }
            for (int o = 0; o < numOutputs; ++o)
            {
                ch.circuit[o].prepare (rate, (Output) o);
                // Unity gain at 1 kHz with every load, so comparisons are made at equal loudness.
                // The LCD-5's sound carries its own loudness match on top.
                makeup[o] = 1.0 / std::abs (ch.circuit[o].response (1000.0));
            }
            ch.sound.prepare (rate);
        }
        const auto& c = channels[0];
        late += c.reconstruction.delayAtHigherRate() << (stages - 1);
        for (int s = 0; s < stages; ++s)
            late += ((s > 0 ? c.up[s].delayAtHigherRate() : 0) + c.down[s].delayAtHigherRate()) << (stages - 1 - s);
        latency = (late + (1 << stages) - 1) >> stages;
        padding = (latency << stages) - late;

        // White noise over 20 Hz - 20 kHz reads 2.05 dB lower through the A-weighting curve
        auto sigma = [&] (double dbA) { return std::sqrt (0.5 * std::pow (10.0, (dbA + 2.0) / 10.0) * 0.5 * rate / 19980.0); };
        noise[(int) Output::Line] = sigma (voicing.lineNoiseDbA);
        noise[(int) Output::Headphone] = noise[(int) Output::Lcd5] = sigma (voicing.phonesNoiseDbA);

        jitterPole = std::exp (-2.0 * pi * 10000.0 / rate);
        jitterDrive = (sampleRate < 64000.0 ? voicing.jitterBase : voicing.jitterHigh) * std::sqrt (1.0 - jitterPole * jitterPole);

        lowCoef  = 1.0 - std::exp (-2.0 * pi * 300.0 / rate);
        highCoef = 1.0 - std::exp (-2.0 * pi * 3500.0 / rate);
        dcCoef   = 1.0 - std::exp (-2.0 * pi * 1.0 / rate);
        {
            const std::complex<double> z = std::polar (1.0, -2.0 * pi * 1000.0 / rate);
            const auto lp = [&] (double k) { return k / (1.0 - (1.0 - k) * z); };
            weightScale = 1.0 / std::abs (1.0 + lowWeight * lp (lowCoef) - highWeight * (1.0 - lp (highCoef)));
        }
        fadeStep = 1.0 / (0.03 * sampleRate);
        settleSamples = (int) (0.04 * sampleRate);
        smooth = 1.0 - std::exp (-1.0 / (0.02 * sampleRate));
        snap();
        reset();
    }

    void reset()
    {
        for (auto& ch : channels)
        {
            ch.reconstruction.reset();
            for (int s = 0; s < stages; ++s) { if (s > 0) ch.up[s].reset(); ch.down[s].reset(); }
            for (auto& c : ch.circuit) c.reset();
            ch.sound.reset();
            ch.pad.fill (0.0);
            ch.z1 = ch.z2 = ch.low = ch.mid = ch.dc = 0.0;
        }
        jitter = 0.0;
        silent = 0;
        gate = 1.0;
        random = 0x9E3779B97F4A7C15ull;
    }

    void set (const Settings& s) noexcept { target = s; }
    void snap() noexcept                                       // jump straight to the target settings
    {
        filterBlend = target.minimumPhase ? 1.0 : 0.0;
        current = next = (int) target.output;
        fade = 0.0;
        polarity = target.invert ? -1.0 : 1.0;
        body = target.body;
        trim = std::pow (10.0, target.trimDb / 20.0);
        settle = 0;
        lastTrimDb = target.trimDb; trimTarget = trim;
        updateHarmonics();
    }

    int latencySamples() const { return latency; }
    double internalRate() const { return rate; }
    const Circuit& circuit (Output o) const { return channels[0].circuit[(int) o]; }
    Voicing voicing;

    void process (double& left, double& right) noexcept
    {
        advanceControls (left == 0.0 && right == 0.0);
        const int n = 1 << stages;
        const double in[2] = { left, right };
        double buf[2][16], scratch[16];

        for (int c = 0; c < 2; ++c)
        {
            // No clipping at 0 dBFS. The bound is far outside programme level and only guards the maths.
            const double x = polarity * std::min (8.0, std::max (-8.0, in[c]));
            channels[c].reconstruction.process (x, filterBlend, buf[c][0], buf[c][1]);
            for (int s = 1; s < stages; ++s)
            {
                const int m = 1 << s;
                std::copy_n (buf[c], m, scratch);
                for (int i = 0; i < m; ++i) channels[c].up[s].up (scratch[i], buf[c][2 * i], buf[c][2 * i + 1]);
            }
        }

        const double hiss = noise[current] + fade * (noise[next] - noise[current]);
        for (int i = 0; i < n; ++i)
        {
            jitter = jitter * jitterPole + jitterDrive * gaussian();
            for (int c = 0; c < 2; ++c)
            {
                auto& ch = channels[c];
                ch.pad[(size_t) (padIndex & 15)] = buf[c][i];
                const double x = ch.pad[(size_t) ((padIndex - (unsigned) padding) & 15)];
                // An early or late clock edge moves the sample along the signal's slope
                double y = ch.z1 + jitter * 0.5 * rate * (x - ch.z2);
                ch.z2 = ch.z1; ch.z1 = x;

                // The converter's residue. The harmonics are made from a version of the signal that
                // leans towards the bass and away from the treble, so the top stays clean.
                ch.low += lowCoef * (y - ch.low);
                ch.mid += highCoef * (y - ch.mid);
                const double w = weightScale * (y + lowWeight * ch.low - highWeight * (y - ch.mid));
                const double u = w / std::sqrt (1.0 + 0.04 * w * w), u2 = u * u;
                const double residue = u2 * (h2 + u * (h5 * u2 - h3));
                ch.dc += dcCoef * (residue - ch.dc);
                y += residue - ch.dc;

                const double drive = -y;                       // the current-to-voltage stage inverts
                double out = (1.0 - fade) * throughLoad (ch, current, drive);
                if (next != current) out += fade * throughLoad (ch, next, drive);
                buf[c][i] = out + hiss * gaussian();
            }
            ++padIndex;
        }

        for (int c = 0; c < 2; ++c)
            for (int s = stages - 1; s >= 0; --s)
                for (int i = 0; i < (1 << s); ++i)
                    buf[c][i] = channels[c].down[s].down (buf[c][2 * i], buf[c][2 * i + 1]);

        left = buf[0][0] * trim * gate;
        right = buf[1][0] * trim * gate;
    }

private:
    static constexpr double lowWeight = 0.45, highWeight = 0.65;

    struct Channel
    {
        Reconstruction reconstruction;
        HalfBand up[4], down[4];
        Circuit circuit[numOutputs];                           // one for each load, in the order of Output
        HeadphoneSound sound;                                  // heard with the LCD-5 only
        std::array<double, 16> pad {};
        double z1 = 0.0, z2 = 0.0, low = 0.0, mid = 0.0, dc = 0.0;
    };

    double throughLoad (Channel& ch, int load, double drive) noexcept
    {
        const double v = makeup[load] * ch.circuit[load].process (drive * fullScaleDrive) / fullScaleDrive;
        return load == (int) Output::Lcd5 ? ch.sound.process (v) : v;
    }

    // Band edges of the converter's filter, as fractions of the session's rate
    struct Edges { double pass, stop; };
    static Edges filterEdges (double sampleRate) noexcept
    {
        if (sampleRate < 46000.0)  return { 20.0 / 44.1, 0.5 };     // the M3 manual's Filter 0: 20 and 22.05 kHz, 110 dB
        if (sampleRate < 64000.0)  return { 20.0 / 48.0, 0.5 };     // the same filter in the M1 manual's 48 kHz table
        if (sampleRate < 128000.0) return { 0.305, 0.48 };          // measured: -3 dB at 36 kHz and -16 at 40, at 96 kHz
        if (sampleRate < 256000.0) return { 0.197, 0.512 };         // measured: -3 dB at 60 kHz and -24 at 80, at 192 kHz
        return { 0.4535, 0.5 };                                     // no figure is available for DXD
    }

    void updateHarmonics() noexcept
    {
        const double lift = std::sqrt (std::max (0.0, body));
        auto gain = [] (double db) { return std::pow (10.0, db / 20.0); };
        auto level = [&] (double base, double full, double range) { return gain (base) + gain (full + range * (lift - 1.0)) - gain (full - range); };
        h2 = 2.0  * level (voicing.secondDb, voicing.secondFull, voicing.secondRange);
        h3 = 4.0  * level (voicing.thirdDb,  voicing.thirdFull,  voicing.thirdRange);
        h5 = 16.0 * level (voicing.fifthDb,  voicing.fifthFull,  voicing.fifthRange);
        h3 += 1.25 * h5;                                       // cancels the third harmonic that the fifth-order term makes
    }

    static double towards (double value, double goal, double step) noexcept
    {
        return value < goal ? std::min (goal, value + step) : std::max (goal, value - step);
    }

    // Every control glides, so all of them can be moved or automated while audio is running
    void advanceControls (bool digitalSilence) noexcept
    {
        filterBlend = towards (filterBlend, target.minimumPhase ? 1.0 : 0.0, fadeStep);
        polarity = towards (polarity, target.invert ? -1.0 : 1.0, 2.0 * fadeStep);

        // A change of load lets the new circuit settle on the programme, then fades to it.
        // A fade that has begun is completed before the next one starts.
        const int wanted = (int) target.output;
        if (fade == 0.0 && next != wanted)
        {
            next = wanted;
            settle = settleSamples;
            for (auto& ch : channels)
                if (next != current)
                {
                    ch.circuit[next].reset();
                    if (next == (int) Output::Lcd5) ch.sound.reset();
                }
        }
        if (next != current)
        {
            if (settle > 0) --settle;
            else fade = std::min (1.0, fade + fadeStep);
            if (fade == 1.0) { current = next; fade = 0.0; }
        }

        if (std::abs (body - target.body) > 1.0e-6)
        {
            body += smooth * (target.body - body);
            updateHarmonics();
        }
        if (target.trimDb != lastTrimDb)
        {
            lastTrimDb = target.trimDb;
            trimTarget = std::pow (10.0, target.trimDb / 20.0);
        }
        trim += smooth * (trimTarget - trim);

        // After two seconds of exact digital zero the output mutes, so black stays black.
        // The latency gives it time to open again before the first sound arrives.
        silent = digitalSilence ? std::min (silent + 1, 1 << 30) : 0;
        gate = towards (gate, silent > 2.0 * hostRate ? 0.0 : 1.0, silent == 0 ? 1.0 / (0.001 * hostRate) : 1.0 / (0.1 * hostRate));
    }

    std::uint64_t randomBits() noexcept
    {
        random ^= random << 13; random ^= random >> 7; random ^= random << 17;
        return random;
    }

    // Unit variance, close to normal
    double gaussian() noexcept
    {
        const std::uint64_t a = randomBits();
        const double sum = (double) (a & 0xffff) + (double) ((a >> 16) & 0xffff) + (double) ((a >> 32) & 0xffff) + (double) (a >> 48);
        return (sum - 131070.0) * (1.0 / 37837.2);             // sqrt (4 / 12) * 65536
    }

    Channel channels[2];
    Settings target;
    double makeup[numOutputs] {}, noise[numOutputs] {};
    double hostRate = 48000.0, rate = 768000.0, fadeStep = 0.0, smooth = 0.0;
    double jitter = 0.0, jitterPole = 0.0, jitterDrive = 0.0;
    double lowCoef = 0.0, highCoef = 0.0, dcCoef = 0.0, weightScale = 1.0;
    double filterBlend = 1.0, fade = 0.0, polarity = 1.0, body = 0.0, gate = 1.0;
    double trim = 1.0, trimTarget = 1.0, lastTrimDb = 0.0;
    double h2 = 0.0, h3 = 0.0, h5 = 0.0;
    std::uint64_t random = 0x9E3779B97F4A7C15ull;
    int current = 0, next = 0;                                 // the load in use, and the one being faded to
    int stages = 4, latency = 0, padding = 0, settle = 0, settleSamples = 0, silent = 0;
    unsigned padIndex = 0;
};
}
