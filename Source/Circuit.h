// The analogue output stage, solved as a circuit.
//
// One leg of the balanced output is modelled. The other leg is its exact mirror image, so the
// voltage between the two XLR pins is twice what is calculated here and the load appears halved.
//
// Method: modified nodal analysis with trapezoidal integration. The op-amps are integrators with a
// tanh input stage, so finite bandwidth and slew limiting belong to the circuit.
//
// Where the values come from:
//   Published - printed in Bricasti's documents or a chip's datasheet
//   Measured  - from Hi-Fi News' lab report on the M3
//   Sibling   - reported for the related M1, and assumed for the M3
//   Inferred  - no schematic is public; a typical value chosen so that the whole meets the published figures
//   Load      - what is plugged into the output
#pragma once

#include "Filters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace esco
{

enum class Kind { Resistor, Capacitor, Inductor };
enum class Origin { Published, Measured, Sibling, Inferred, Load };
enum class Output { Line, Headphone, Lcd5 };
inline constexpr int numOutputs = 3;

enum Node : int
{
    GND = 0,
    DAC,                       // converter output, as a voltage behind RS
    SUM, IV,                   // current-to-voltage stage
    MID, FLT, DRV,             // second-order filter and output driver
    OUT,                       // inside the output impedance
    PIN,                       // output connector
    COIL1, COIL2,              // inside the headphone
    numNodes
};

struct Part
{
    const char* ref;
    Kind kind;
    int a, b;
    double line, phones, lcd5; // value with a line input, a 300 ohm headphone or an LCD-5 connected
    Origin origin;
    const char* role;
};

struct OpAmp
{
    const char* ref;
    int plus, minus, out;
    double gbw, slew, dcGain;  // Hz, V/s, V/V
    const char* role;
};

inline constexpr Part parts[] =
{
    { "RS", Kind::Resistor,  DAC,   SUM,   2000.0,    2000.0,    2000.0,    Origin::Inferred,  "Turns the converter's output into a current" },
    { "RF", Kind::Resistor,  SUM,   IV,    649.0,     649.0,     649.0,     Origin::Inferred,  "I/V feedback: 2.8 V peak per leg, 4 V RMS balanced, at 0 dBFS" },
    { "CF", Kind::Capacitor, SUM,   IV,    1.8e-9,    1.8e-9,    1.8e-9,    Origin::Inferred,  "I/V roll-off at 136 kHz: the whole is 0.14 dB down at 20 kHz, as measured" },
    { "R1", Kind::Resistor,  IV,    MID,   1000.0,    1000.0,    1000.0,    Origin::Inferred,  "Output filter" },
    { "R2", Kind::Resistor,  MID,   FLT,   1000.0,    1000.0,    1000.0,    Origin::Inferred,  "Output filter" },
    { "C1", Kind::Capacitor, MID,   DRV,   1.2e-9,    1.2e-9,    1.2e-9,    Origin::Inferred,  "Output filter: 160 kHz, Q 0.6" },
    { "C2", Kind::Capacitor, FLT,   GND,   820.0e-12, 820.0e-12, 820.0e-12, Origin::Inferred,  "Output filter: 160 kHz, Q 0.6" },
    // Line: half of the published 40 ohms. Headphone: Bricasti gives "< 500 mohm", and Hi-Fi News
    // measured 315 milliohms at 20 Hz rising to 650 at 20 kHz, which is a resistor and an inductor.
    { "RO", Kind::Resistor,  DRV,   OUT,   20.0,      0.1575,    0.1575,    Origin::Measured,  "Half of the output resistance" },
    { "LO", Kind::Inductor,  OUT,   PIN,   1.0e-9,    2.26e-6,   2.26e-6,   Origin::Measured,  "Half of the output inductance" },
    { "CC", Kind::Capacitor, PIN,   GND,   1.0e-9,    0.6e-9,    0.6e-9,    Origin::Load,      "Cable" },
    // A line input is a plain 10 kilohm. The headphone is a 300 ohm open dynamic type whose
    // impedance rises to about 620 ohms at its 100 Hz resonance and again towards 20 kHz.
    // The LCD-5 is published as 14 ohms. Its voice coil is a flat trace on the film with next to no
    // inductance, and Audeze's planar drivers measure as a plain resistance, so it is one here.
    { "RE", Kind::Resistor,  PIN,   COIL1, 5000.0,    150.0,     7.0,       Origin::Load,      "Input resistance, or voice coil resistance" },
    { "LE", Kind::Inductor,  COIL1, COIL2, 1.0e-6,    0.6e-3,    1.0e-6,    Origin::Load,      "Voice coil inductance" },
    { "RM", Kind::Resistor,  COIL2, GND,   1.0e-3,    160.0,     1.0e-3,    Origin::Load,      "Diaphragm damping" },
    { "LM", Kind::Inductor,  COIL2, GND,   1.0,       0.170,     1.0,       Origin::Load,      "Diaphragm suspension" },
    { "CM", Kind::Capacitor, COIL2, GND,   1.0e-12,   14.9e-6,   1.0e-12,   Origin::Load,      "Diaphragm mass" },
};

inline constexpr OpAmp opAmps[] =
{
    // Bricasti's M1 uses Analog Devices AD843s to turn the AD1955's current into a voltage: 34 MHz,
    // 250 V/us, 25 V/mV. The M3's parts are described only as fast, with a high slew rate.
    { "U1", GND, SUM, IV,  34.0e6, 250.0e6, 2.5e4, "Current-to-voltage converter" },
    { "U2", FLT, DRV, DRV, 34.0e6, 250.0e6, 2.5e4, "Filter and output driver" },
};

inline constexpr int numParts  = (int) (sizeof (parts) / sizeof (parts[0]));
inline constexpr int numOpAmps = (int) (sizeof (opAmps) / sizeof (opAmps[0]));
inline constexpr double fullScaleDrive = 8.64;     // volts behind RS at 0 dBFS: 4.32 mA peak per leg, an AD1955 in mono

constexpr int countReactive()
{
    int n = 0;
    for (const auto& p : parts) n += p.kind == Kind::Resistor ? 0 : 1;
    return n;
}

class Circuit
{
public:
    void prepare (double sampleRate, Output connected)
    {
        output = connected;
        const double halfT = 0.5 / sampleRate;
        std::vector<double> m ((size_t) (size * size), 0.0);
        auto at = [&] (int r, int c) -> double& { return m[(size_t) (r * size + c)]; };

        int k = 0;
        for (const auto& p : parts)
        {
            const double v = value (p);
            const double g = p.kind == Kind::Resistor ? 1.0 / v : p.kind == Kind::Capacitor ? v / halfT : halfT / v;
            stamp (at, p.a, p.b, g);
            if (p.kind != Kind::Resistor) reactive[(size_t) k++] = { p.a, p.b, g, p.kind == Kind::Capacitor ? 1.0 : -1.0 };
        }
        stampSources (at);
        for (int u = 0; u < numOpAmps; ++u)
        {
            const auto& o = opAmps[u];
            const double w = 2.0 * pi * o.gbw;
            at (opRow (u), o.out - 1) += 1.0 + halfT * w / o.dcGain;
            if (o.plus  != GND) at (opRow (u), o.plus  - 1) -= halfT * w;
            if (o.minus != GND) at (opRow (u), o.minus - 1) += halfT * w;
        }

        std::vector<double> inverse ((size_t) (size * size), 0.0);
        for (int i = 0; i < size; ++i) inverse[(size_t) (i * size + i)] = 1.0;
        eliminate (m, inverse, size);
        auto iv = [&] (int node, int column) { return node == GND ? 0.0 : inverse[(size_t) ((node - 1) * size + column)]; };

        // What each unknown contributes to the voltage at a node
        auto effect = [&] (int node, int column) -> double
        {
            if (column < numReactive)
            {
                const auto& r = reactive[(size_t) column];
                return (r.a == GND ? 0.0 : iv (node, r.a - 1)) - (r.b == GND ? 0.0 : iv (node, r.b - 1));
            }
            if (column < numStates) return iv (node, opRow (column - numReactive));
            if (column == inputColumn) return iv (node, inputRow);
            return halfT * iv (node, opRow (column - driveColumn));
        };

        for (int c = 0; c < numColumns; ++c)
        {
            auto& col = matrix[(size_t) c];
            col.fill (0.0);
            for (int i = 0; i < numReactive; ++i)
            {
                const auto& r = reactive[(size_t) i];
                col[(size_t) i] = r.sign * 2.0 * r.g * (effect (r.a, c) - effect (r.b, c));
                if (c == i) col[(size_t) i] -= r.sign;
            }
            for (int u = 0; u < numOpAmps; ++u)
            {
                const auto& o = opAmps[u];
                col[(size_t) (numReactive + u)] = 2.0 * effect (o.out, c) - (c == numReactive + u ? 1.0 : 0.0);
                col[(size_t) (senseRow + u)] = effect (o.plus, c) - effect (o.minus, c);
            }
            col[outRow] = effect (PIN, c);
        }
        reset();
    }

    void reset() noexcept { x.fill (0.0); }

    // Takes the converter's drive voltage, returns the voltage of one output pin
    double process (double drive) noexcept
    {
        x[inputColumn] = drive;
        std::array<double, numRows> y {};
        multiply (y, 0, driveColumn);

        // Each amplifier's departure from linear, solved together with its own feedback
        for (int pass = 0; pass < 20; ++pass)
        {
            double change = 0.0;
            for (int u = 0; u < numOpAmps; ++u)
            {
                const double w = 2.0 * pi * opAmps[u].gbw, limit = opAmps[u].slew;
                double v = y[(size_t) (senseRow + u)];
                for (int j = 0; j < numOpAmps; ++j)
                    v += matrix[(size_t) (driveColumn + j)][(size_t) (senseRow + u)] * x[(size_t) (driveColumn + j)];
                double excess, slope;
                limiter (v * w / limit, excess, slope);
                const double own = matrix[(size_t) (driveColumn + u)][(size_t) (senseRow + u)];
                const double step = (limit * excess - x[(size_t) (driveColumn + u)]) / (1.0 - w * slope * own);
                x[(size_t) (driveColumn + u)] += step;
                change = std::max (change, std::abs (step * own));
            }
            if (change < 1.0e-12) break;
        }
        multiply (y, driveColumn, numColumns);
        std::copy_n (y.begin(), numStates, x.begin());
        return y[outRow];
    }

    // Exact small-signal response of the continuous-time circuit, in volts at the pin per volt of drive
    std::complex<double> response (double hz) const
    {
        using C = std::complex<double>;
        std::vector<C> rhs ((size_t) size);
        rhs[(size_t) inputRow] = 1.0;
        solveAc (hz, rhs);
        return rhs[PIN - 1];
    }

    static constexpr int numReactive = countReactive();

private:
    struct Reactive { int a, b; double g, sign; };

    static constexpr int size = (numNodes - 1) + 1 + numOpAmps;
    static constexpr int inputRow = numNodes - 1;
    static constexpr int opRow (int u) { return numNodes + u; }
    static constexpr int numStates = numReactive + numOpAmps;
    static constexpr int inputColumn = numStates;
    static constexpr int driveColumn = numStates + 1;
    static constexpr int numColumns = driveColumn + numOpAmps;
    static constexpr int senseRow = numStates;
    static constexpr int outRow = senseRow + numOpAmps;
    static constexpr int numRows = (outRow + 4) / 4 * 4;

    double value (const Part& p) const { return output == Output::Line ? p.line : output == Output::Headphone ? p.phones : p.lcd5; }

    void multiply (std::array<double, numRows>& y, int first, int last) const noexcept
    {
        for (int row = 0; row < numRows; row += 4)
        {
            double a = y[(size_t) row], b = y[(size_t) row + 1], c = y[(size_t) row + 2], d = y[(size_t) row + 3];
            for (int j = first; j < last; ++j)
            {
                const double* m = matrix[(size_t) j].data() + row;
                const double v = x[(size_t) j];
                a += m[0] * v; b += m[1] * v; c += m[2] * v; d += m[3] * v;
            }
            y[(size_t) row] = a; y[(size_t) row + 1] = b; y[(size_t) row + 2] = c; y[(size_t) row + 3] = d;
        }
    }

    // tanh(v) - v and its slope. The series keeps full precision at ordinary signal levels.
    static void limiter (double v, double& excess, double& slope) noexcept
    {
        const double s = v * v;
        if (s < 0.01)
        {
            excess = v * s * (-1.0 / 3.0 + s * (2.0 / 15.0 - s * 17.0 / 315.0));
            slope  = s * (-1.0 + s * (2.0 / 3.0 - s * 17.0 / 45.0));
            return;
        }
        const double t = std::tanh (v);
        excess = t - v;
        slope = -t * t;
    }

    template <typename At, typename G>
    static void stamp (At& at, int a, int b, G g)
    {
        if (a != GND) at (a - 1, a - 1) += g;
        if (b != GND) at (b - 1, b - 1) += g;
        if (a != GND && b != GND) { at (a - 1, b - 1) -= g; at (b - 1, a - 1) -= g; }
    }

    template <typename At>
    static void stampSources (At& at)
    {
        at (DAC - 1, inputRow) += 1.0;
        at (inputRow, DAC - 1) += 1.0;
        for (int u = 0; u < numOpAmps; ++u) at (opAmps[u].out - 1, opRow (u)) += 1.0;
    }

    void solveAc (double hz, std::vector<std::complex<double>>& rhs) const
    {
        using C = std::complex<double>;
        const C jw (0.0, 2.0 * pi * hz);
        std::vector<C> m ((size_t) (size * size));
        auto at = [&] (int r, int c) -> C& { return m[(size_t) (r * size + c)]; };
        for (const auto& p : parts)
        {
            const double v = value (p);
            stamp (at, p.a, p.b, p.kind == Kind::Resistor ? C (1.0 / v) : p.kind == Kind::Capacitor ? jw * v : 1.0 / (jw * v));
        }
        stampSources (at);
        for (int u = 0; u < numOpAmps; ++u)
        {
            const auto& o = opAmps[u];
            const double w = 2.0 * pi * o.gbw;
            at (opRow (u), o.out - 1) += jw + w / o.dcGain;
            if (o.plus  != GND) at (opRow (u), o.plus  - 1) -= w;
            if (o.minus != GND) at (opRow (u), o.minus - 1) += w;
        }
        eliminate (m, rhs, 1);
    }

    // Gauss-Jordan with partial pivoting
    template <typename T>
    static void eliminate (std::vector<T>& m, std::vector<T>& rhs, int columns)
    {
        for (int c = 0; c < size; ++c)
        {
            int p = c;
            for (int r = c + 1; r < size; ++r)
                if (std::abs (m[(size_t) (r * size + c)]) > std::abs (m[(size_t) (p * size + c)])) p = r;
            for (int k = 0; k < size; ++k)    std::swap (m[(size_t) (p * size + k)], m[(size_t) (c * size + k)]);
            for (int k = 0; k < columns; ++k) std::swap (rhs[(size_t) (p * columns + k)], rhs[(size_t) (c * columns + k)]);
            const T d = T (1.0) / m[(size_t) (c * size + c)];
            for (int k = 0; k < size; ++k)    m[(size_t) (c * size + k)] *= d;
            for (int k = 0; k < columns; ++k) rhs[(size_t) (c * columns + k)] *= d;
            for (int r = 0; r < size; ++r)
            {
                const T f = m[(size_t) (r * size + c)];
                if (r == c || std::abs (f) == 0.0) continue;
                for (int k = 0; k < size; ++k)    m[(size_t) (r * size + k)] -= f * m[(size_t) (c * size + k)];
                for (int k = 0; k < columns; ++k) rhs[(size_t) (r * columns + k)] -= f * rhs[(size_t) (c * columns + k)];
            }
        }
    }

    Output output = Output::Line;
    std::array<Reactive, numReactive> reactive {};
    std::array<double, numColumns> x {};
    alignas (32) std::array<std::array<double, numRows>, numColumns> matrix {};
};
}
