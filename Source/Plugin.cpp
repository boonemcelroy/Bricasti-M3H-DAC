#include "Plugin.h"
#include "Editor.h"

juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout p;
    p.add (std::make_unique<AudioParameterChoice> (ParameterID { "filter", 1 }, "Filter", StringArray { "Minimum phase", "Linear phase" }, 0));
    p.add (std::make_unique<AudioParameterChoice> (ParameterID { "output", 1 }, "Output", StringArray { "Headphone", "Line" }, 0));
    p.add (std::make_unique<AudioParameterBool> (ParameterID { "invert", 1 }, "Phase invert", false));
    p.add (std::make_unique<AudioParameterFloat> (ParameterID { "body", 1 }, "Body", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%")));
    p.add (std::make_unique<AudioParameterFloat> (ParameterID { "level", 1 }, "Level", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    p.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    // Separate from Output, so that automation written for Output before 1.3.0 keeps its meaning
    p.add (std::make_unique<AudioParameterBool> (ParameterID { "lcd5", 2 }, "LCD-5", false));
    return p;
}

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "TAMARACK", layout())          // the first name, kept so that older sessions load
{
    filter = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("filter"));
    output = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("output"));
    lcd5   = dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("lcd5"));
    invert = dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("invert"));
    bypass = dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("bypass"));
    body   = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter ("body"));
    level  = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter ("level"));
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (const auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, data);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml != nullptr && xml->hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (*xml));
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& buses) const
{
    const auto in = buses.getMainInputChannelSet();
    return in == buses.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

esco::Output PluginProcessor::connected() const
{
    if (lcd5->get()) return esco::Output::Lcd5;
    return output->getIndex() == 0 ? esco::Output::Headphone : esco::Output::Line;
}

esco::Settings PluginProcessor::settings() const
{
    esco::Settings s;
    s.minimumPhase = filter->getIndex() == 0;
    s.output = connected();
    s.invert = invert->get();
    s.body = body->get() * 0.01;
    s.trimDb = level->get();
    return s;
}

void PluginProcessor::prepareToPlay (double sampleRate, int)
{
    engine.set (settings());
    engine.prepare (sampleRate);
    dry.assign ((size_t) std::max (1, engine.latencySamples()), { 0.0, 0.0 });
    dryIndex = 0;
    dryMix = bypass->get() ? 1.0 : 0.0;
    dryStep = 1.0 / (0.01 * sampleRate);
    currentRate = sampleRate;
    setLatencySamples (engine.latencySamples());
}

void PluginProcessor::reset()
{
    engine.reset();
    std::fill (dry.begin(), dry.end(), std::array<double, 2> { 0.0, 0.0 });
}

template <typename Sample>
void PluginProcessor::run (juce::AudioBuffer<Sample>& buffer, bool hostBypass)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = buffer.getNumChannels();
    if (channels == 0 || dry.empty()) return;

    engine.set (settings());
    const double dryGoal = hostBypass || bypass->get() ? 1.0 : 0.0;
    auto* left = buffer.getWritePointer (0);
    auto* right = channels > 1 ? buffer.getWritePointer (1) : left;
    double high[2] = { 0.0, 0.0 };

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        double l = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        double r = std::isfinite (right[i]) ? (double) right[i] : 0.0;

        // The model keeps running while bypassed and the dry path carries the same delay,
        // so comparing is instant, in time and free of clicks
        const auto delayed = dry[dryIndex];
        dry[dryIndex] = { l, r };
        dryIndex = dryIndex + 1 == dry.size() ? 0 : dryIndex + 1;
        engine.process (l, r);

        dryMix = dryMix < dryGoal ? std::min (dryGoal, dryMix + dryStep) : std::max (dryGoal, dryMix - dryStep);
        if (dryMix >= 1.0)      { l = delayed[0]; r = delayed[1]; }
        else if (dryMix > 0.0)  { l += dryMix * (delayed[0] - l); r += dryMix * (delayed[1] - r); }

        left[i] = (Sample) l;
        if (channels > 1) right[i] = (Sample) r;
        high[0] = std::max (high[0], std::abs (l));
        high[1] = std::max (high[1], std::abs (r));
    }

    for (int c = 0; c < 2; ++c)
        if (high[c] > peak[c].load (std::memory_order_relaxed)) peak[c].store ((float) high[c], std::memory_order_relaxed);
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PluginProcessor(); }
