// Loads the built VST3 the way a DAW does, runs audio through it and saves a picture of its window.
//   hosttest <plugin.vst3> <screenshot.png> [gain]     gain scales the tone shown on the meters
#include <JuceHeader.h>
#include <iostream>

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager formats;
    formats.addDefaultFormats();
    juce::OwnedArray<juce::PluginDescription> found;
    juce::KnownPluginList list;
    list.scanAndAddDragAndDroppedFiles (formats, juce::StringArray (argv[1]), found);
    if (found.isEmpty()) { std::cout << "FAIL no plugin found\n"; return 1; }

    juce::String error;
    int failures = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl; failures += ok ? 0 : 1; };
    check (found[0]->manufacturerName == "wavRely", "developer name: " + found[0]->manufacturerName + ", plugin: " + found[0]->name + ", version " + found[0]->version);
    auto open = [&] (double rate, int block)
    {
        auto p = formats.createPluginInstance (*found[0], rate, block, error);
        if (p == nullptr) { std::cout << "FAIL " << error << "\n"; std::exit (1); }
        p->enableAllBuses();
        return p;
    };
    auto parameter = [] (juce::AudioPluginInstance& p, const juce::String& name) -> juce::AudioProcessorParameter*
    {
        for (auto* q : p.getParameters()) if (q->getName (50) == name) return q;
        std::cout << "FAIL missing parameter " << name << "\n";
        std::exit (1);
    };
    const double twoPi = juce::MathConstants<double>::twoPi;

    // Every rate and a spread of block sizes, compared with the input delayed by the reported latency
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 352800.0, 384000.0 })
        for (int block : { 1, 48, 333, 4096 })
        {
            auto p = open (rate, block);
            p->prepareToPlay (rate, block);
            const int latency = p->getLatencySamples();
            const int total = std::max ((int) (rate * 0.12), 4 * block);
            double worst = 0.0;
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> b (2, block);
            for (int n = 0; n + block <= total; n += block)
            {
                for (int i = 0; i < block; ++i)
                    for (int c = 0; c < 2; ++c)
                        b.setSample (c, i, 0.5f * (float) std::sin (twoPi * 1000.0 * (n + i) / rate));
                p->processBlock (b, midi);
                for (int i = 0; i < block; ++i)
                    if (n + i > latency + rate * 0.05)
                        for (int c = 0; c < 2; ++c)
                            worst = std::max (worst, std::abs (b.getSample (c, i) - 0.5 * std::sin (twoPi * 1000.0 * (n + i - latency) / rate)));
            }
            check (worst < 0.03 && worst > 0.0, "rate " + juce::String (rate) + " block " + juce::String (block)
                   + " latency " + juce::String (latency) + " worst difference from the delayed input " + juce::String (worst, 6));
            p->releaseResources();
        }

    // Bypass returns the input exactly, and every switch is free of clicks
    {
        auto p = open (48000.0, 480);
        p->prepareToPlay (48000.0, 480);
        check (p->supportsDoublePrecisionProcessing(), "accepts 64-bit samples");
        juce::AudioBuffer<float> b (2, 480);
        juce::MidiBuffer midi;
        const int latency = p->getLatencySamples();
        int n = 0;
        float last = 0.0f;
        auto play = [&] (int blocks, double& step, double& difference)
        {
            step = difference = 0.0;
            for (int k = 0; k < blocks; ++k, n += 480)
            {
                auto in = [&] (int i) { return 0.5f * (float) std::sin (twoPi * 100.0 * (n + i) / 48000.0); };
                for (int i = 0; i < 480; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, in (i));
                p->processBlock (b, midi);
                for (int i = 0; i < 480; ++i)
                {
                    step = std::max (step, (double) std::abs (b.getSample (0, i) - last));
                    last = b.getSample (0, i);
                    difference = std::max (difference, (double) std::abs (last - in (i - latency)));
                }
            }
        };
        double step, difference;
        play (20, step, difference);
        for (const char* name : { "Filter", "Output", "LCD-5", "Phase invert", "Bypass" })
            for (float value : { 1.0f, 0.0f })
            {
                parameter (*p, name)->setValueNotifyingHost (value);
                pump (5);
                play (30, step, difference);
                check (step < 0.012, juce::String (name) + " to " + juce::String (value) + ": largest step between samples " + juce::String (step, 5) + " (the tone's own is 0.0065 to 0.007)");
            }
        parameter (*p, "Bypass")->setValueNotifyingHost (1.0f);
        pump (5);
        play (10, step, difference);
        play (10, step, difference);
        check (difference == 0.0, "bypass is bit-exact with the delayed input");
    }

    auto p = open (48000.0, 512);
    p->prepareToPlay (48000.0, 512);
    parameter (*p, "Body")->setValueNotifyingHost (0.7f);
    parameter (*p, "Filter")->setValueNotifyingHost (1.0f);
    pump (100);
    juce::MemoryBlock saved;
    p->getStateInformation (saved);
    parameter (*p, "Body")->setValueNotifyingHost (0.35f);
    parameter (*p, "Filter")->setValueNotifyingHost (0.0f);
    pump (100);
    p->setStateInformation (saved.getData(), (int) saved.getSize());
    pump (100);
    check (std::abs (parameter (*p, "Body")->getValue() - 0.7f) < 0.001f && parameter (*p, "Filter")->getValue() > 0.5f, "settings are saved with the session");
    parameter (*p, "Body")->setValueNotifyingHost (0.35f);
    parameter (*p, "Filter")->setValueNotifyingHost (0.0f);

    parameter (*p, "LCD-5")->setValueNotifyingHost (1.0f);           // shown in the picture

    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditorIfNeeded());
    check (editor != nullptr, "editor opens");
    if (editor == nullptr) return 1;
    editor->setOpaque (true);
    editor->addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar | juce::ComponentPeer::windowHasTitleBar);
    editor->setTopLeftPosition (0, 0);
    editor->setVisible (true);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    const double gain = argc > 3 ? std::atof (argv[3]) : 1.0;
    auto play = [&] (int n)
    {
        for (int i = 0; i < 512; ++i)
        {
            const double t = (n * 512 + i) / 48000.0;
            b.setSample (0, i, (float) (gain * 0.40 * std::sin (2765.0 * t)));
            b.setSample (1, i, (float) (gain * 0.26 * std::sin (2765.0 * t)));
        }
        p->processBlock (b, midi);
        pump (10);
    };
    int n = 0;
    while (n < 150) play (n++);
    std::cout << "editor " << editor->getWidth() << " x " << editor->getHeight() << "\n";
    juce::ChildProcess shot;
    if (shot.start (juce::StringArray { "import", "-window", "root", argv[2] }))
        while (shot.isRunning()) play (n++);
    editor.reset();
    p.reset();
    std::cout << (failures == 0 ? "all passed\n" : "FAILURES\n");
    return failures == 0 ? 0 : 1;
}
