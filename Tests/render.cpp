// Command-line harness for the engine.
//   render <rate> <in.f64> <out.f64> [key=value ...]    interleaved stereo doubles
//     keys: min=0|1  load=0|1|2  invert=0|1  body=0..1  trim=dB
//     load: 0 line, 1 headphone, 2 LCD-5
//   render ac      exact response of line, headphone, LCD-5 load alone, LCD-5 load and sound.
//                  The first line is the level at the output pin at 1 kHz with each load.
#include "../Source/Engine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

int main (int argc, char** argv)
{
    using namespace esco;
    if (argc == 2 && std::string (argv[1]) == "ac")
    {
        Circuit c[numOutputs];
        for (int o = 0; o < numOutputs; ++o) c[o].prepare (705600.0, (Output) o);
        HeadphoneSound sound;
        sound.prepare (705600.0);
        auto db = [] (std::complex<double> h) { return 20.0 * std::log10 (std::abs (h)); };
        double at1k[numOutputs];
        for (int o = 0; o < numOutputs; ++o) at1k[o] = db (c[o].response (1000.0));
        std::printf ("# %.6f %.6f %.6f\n", at1k[0], at1k[1], at1k[2]);
        for (double f = 10.0; f < 200001.0; f *= std::pow (10.0, 0.01))
        {
            const double load = db (c[2].response (f)) - at1k[2];
            std::printf ("%.4f %.6f %.6f %.6f %.6f\n", f, db (c[0].response (f)) - at1k[0], db (c[1].response (f)) - at1k[1], load, load + db (sound.response (f)));
        }
        return 0;
    }
    if (argc < 4) { std::fprintf (stderr, "see the top of render.cpp\n"); return 1; }

    FILE* f = std::fopen (argv[2], "rb");
    if (f == nullptr) return 1;
    std::fseek (f, 0, SEEK_END);
    std::vector<double> d ((size_t) std::ftell (f) / sizeof (double));
    std::rewind (f);
    if (std::fread (d.data(), sizeof (double), d.size(), f) != d.size()) return 1;
    std::fclose (f);

    Settings s;
    for (int i = 4; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto eq = a.find ('=');
        const std::string key = a.substr (0, eq);
        const double v = std::atof (a.c_str() + eq + 1);
        if (key == "min") s.minimumPhase = v > 0.5;
        else if (key == "load") s.output = (Output) (int) v;
        else if (key == "invert") s.invert = v > 0.5;
        else if (key == "body") s.body = v;
        else if (key == "trim") s.trimDb = v;
        else { std::fprintf (stderr, "unknown key %s\n", key.c_str()); return 1; }
    }

    Engine engine;
    const double rate = std::atof (argv[1]);
    engine.set (s);
    engine.prepare (rate);
    const auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i + 1 < d.size(); i += 2) engine.process (d[i], d[i + 1]);
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    std::printf ("latency %d cpu %.4f\n", engine.latencySamples(), took / ((double) d.size() / 2.0 / rate));

    f = std::fopen (argv[3], "wb");
    if (f == nullptr || std::fwrite (d.data(), sizeof (double), d.size(), f) != d.size()) return 1;
    std::fclose (f);
    return 0;
}
