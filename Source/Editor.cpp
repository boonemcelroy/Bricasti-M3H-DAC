#include "Editor.h"
#include <BinaryData.h>

// Dimensions in millimetres. They match Panel/panel.py.
static constexpr float plateWidth = 360.0f, plateHeight = 74.0f;
static constexpr float canvasWidth = 400.0f, canvasHeight = 132.0f;
static constexpr float plateX = 20.0f, plateY = 38.0f, eyeY = 190.0f, eyeZ = 900.0f;
static constexpr float screenX = 84.0f, screenY = 9.0f, screenWidth = 180.0f, screenHeight = 38.0f;
static constexpr float keyX = 84.0f, keyPitch = 30.6f, keyWidth = 27.0f, keyY0 = 59.5f, keyY1 = 66.5f, keyHeight = 2.4f;
static constexpr float lampDx = 1.6f, lampY = 54.6f;
static constexpr float knobX = 314.0f, knobY = 37.0f, knobRadius = 23.0f, knobHeight = 20.0f;
static constexpr float meterFloor = -60.0f;

// One colour for everything that is lit, a little under full brightness, in three strengths
static const juce::Colour green (0xff36d970), soft (0xff2dba5f), faint (0xff12291b);

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (p), processorRef (p),
      bodyLink (*p.body, body), levelLink (*p.level, level),
      filterLink (*p.filter, keys[filterKey]),
      phaseLink (*p.invert, keys[phaseKey]), compareLink (*p.bypass, keys[compareKey])
{
    picture = juce::ImageFileFormat::loadFrom (Assets::unit_jpg, (size_t) Assets::unit_jpgSize);
    small = juce::Typeface::createSystemTypefaceFor (Assets::JuraMedium_ttf, (size_t) Assets::JuraMedium_ttfSize);
    lettering = juce::Typeface::createSystemTypefaceFor (Assets::JuraLight_ttf, (size_t) Assets::JuraLight_ttfSize);

    addAndMakeVisible (lights);
    const float turn = juce::MathConstants<float>::pi * 0.75f;
    for (auto* k : { &body, &level })
    {
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        k->setRotaryParameters ({ juce::MathConstants<float>::twoPi - turn, juce::MathConstants<float>::twoPi + turn, true });
        k->setMouseDragSensitivity (260);
        k->setLookAndFeel (&knobLook);
        addChildComponent (*k);
    }
    body.setTitle ("Body");
    level.setTitle ("Level");
    body.setDoubleClickReturnValue (true, 35.0);
    level.setDoubleClickReturnValue (true, 0.0);

    for (int i = 0; i < numKeys; ++i)
    {
        // The space bar must stay with the DAW's transport
        keys[i].setWantsKeyboardFocus (false);
        keys[i].setClickingTogglesState (i >= filterKey && i != outputKey);
        addAndMakeVisible (keys[i]);
    }
    keys[levelKey].onClick = [this] { assignKnob (false); };
    keys[bodyKey].onClick  = [this] { assignKnob (true); };
    keys[outputKey].onClick = [this] { nextOutput(); };
    assignKnob (processorRef.knobIsBody);

    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (700, juce::roundToInt (700.0f * canvasHeight / canvasWidth), 2800, juce::roundToInt (2800.0f * canvasHeight / canvasWidth));
    getConstrainer()->setFixedAspectRatio (canvasWidth / canvasHeight);
    setSize (1200, 396);
    startTimerHz (30);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    body.setLookAndFeel (nullptr);
    level.setLookAndFeel (nullptr);
}

void PluginEditor::assignKnob (bool toBody)
{
    processorRef.knobIsBody = toBody;
    body.setVisible (toBody);
    level.setVisible (! toBody);
    lights.repaint();
}

// Headphone, LCD-5, Line, and round again
void PluginEditor::nextOutput()
{
    auto set = [] (juce::RangedAudioParameter& q, float value)
    {
        if (q.getValue() == value) return;
        q.beginChangeGesture();
        q.setValueNotifyingHost (value);
        q.endChangeGesture();
    };
    const auto now = processorRef.connected();
    set (*processorRef.output, now == esco::Output::Lcd5 ? 1.0f : 0.0f);
    set (*processorRef.lcd5, now == esco::Output::Headphone ? 1.0f : 0.0f);
}

float PluginEditor::unit() const { return (float) getWidth() / canvasWidth; }

// The same raised camera as in the render. Parts that stand proud of the plate appear a little larger and lower.
juce::Point<float> PluginEditor::project (float x, float y, float height) const
{
    const float zoom = eyeZ / (eyeZ - height);
    const float right = (x - plateWidth * 0.5f) * zoom;
    const float up = eyeY + (plateHeight * 0.5f - y - eyeY) * zoom;
    return juce::Point<float> (plateX + plateWidth * 0.5f + right, plateY + plateHeight * 0.5f - up) * unit();
}

juce::Rectangle<float> PluginEditor::area (float x0, float y0, float x1, float y1, float height) const
{
    return { project (x0, y0, height), project (x1, y1, height) };
}

juce::Font PluginEditor::font (float millimetres) const
{
    // Small figures need the slightly firmer cut, or their decimal points vanish
    return juce::Font (millimetres > 10.0f ? lettering : small).withHeight (millimetres * unit());
}

void PluginEditor::resized()
{
    lights.setBounds (area (screenX - 6.0f, screenY, screenX + screenWidth, keyY0 - 0.4f, 0.0f).getSmallestIntegerContainer());
    for (int i = 0; i < numKeys; ++i)
    {
        const float x = keyX + keyPitch * (float) i;
        keys[i].setBounds (area (x, keyY0, x + keyWidth, keyY1, keyHeight).getSmallestIntegerContainer());
    }
    const auto knob = area (knobX - knobRadius, knobY - knobRadius, knobX + knobRadius, knobY + knobRadius, knobHeight).toNearestInt();
    body.setBounds (knob);
    level.setBounds (knob);
}

void PluginEditor::paint (juce::Graphics& g)
{
    // Work in physical pixels, so that the picture is sharp on high-density displays
    const int width = juce::jlimit (1, picture.getWidth(), juce::roundToInt ((float) getWidth() * g.getInternalContext().getPhysicalPixelScaleFactor()));
    if (scaled.getWidth() != width)
        scaled = picture.rescaled (width, juce::jmax (1, juce::roundToInt ((float) width * canvasHeight / canvasWidth)), juce::Graphics::highResamplingQuality);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (scaled, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

void PluginEditor::timerCallback()
{
    for (int c = 0; c < 2; ++c)
    {
        const float db = juce::Decibels::gainToDecibels (processorRef.peak[c].exchange (0.0f), -100.0f);
        shownDb[c] = juce::jmax (db, shownDb[c] - 0.9f, -100.0f);
        if (db >= heldDb[c]) { heldDb[c] = db; holdFrames[c] = 60; }
        else if (holdFrames[c] > 0) --holdFrames[c];
        else heldDb[c] = juce::jmax (-100.0f, heldDb[c] - 0.9f);
    }

    // Redraw only when something that is lit has changed
    juce::String now;
    for (auto* q : processorRef.getParameters()) now << q->getValue() << ' ';
    now << processorRef.currentRate.load();
    for (int c = 0; c < 2; ++c) now << ' ' << juce::roundToInt (shownDb[c] * 8.0f) << ' ' << juce::roundToInt (heldDb[c] * 8.0f);
    if (now != lastShown)
    {
        lastShown = now;
        lights.repaint();
    }
}

void PluginEditor::KnobLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float position, float start, float end, juce::Slider& s)
{
    const auto centre = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
    const float radius = 0.5f * (float) juce::jmin (w, h);
    const float angle = start + position * (end - start);

    // A fine milled line near the rim, with a lit lower edge
    const float inner = radius * 0.64f, outer = radius * 0.86f, thick = radius * 0.028f;
    juce::Path line;
    line.addRoundedRectangle (-thick, -outer, 2.0f * thick, outer - inner, thick);
    const auto turn = juce::AffineTransform::rotation (angle).translated (centre);
    g.setColour (juce::Colours::white.withAlpha (0.70f));
    g.fillPath (line, turn.translated (0.0f, radius * 0.016f));
    g.setColour (juce::Colour (s.isMouseOverOrDragging() ? 0xff000000 : 0xff24272a));
    g.fillPath (line, turn);
}

void PluginEditor::Key::paintButton (juce::Graphics& g, bool isOver, bool down)
{
    if (! down && ! isOver) return;
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? juce::Colours::black.withAlpha (0.30f) : juce::Colours::white.withAlpha (0.28f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.18f);
}

void PluginEditor::Lights::paint (juce::Graphics& g)
{
    auto& e = editor;
    auto& p = e.processorRef;
    const float u = e.unit();
    const auto origin = e.project (screenX, screenY, 0.0f) - getPosition().toFloat();
    auto at = [&] (float x0, float y0, float x1, float y1)
    {
        return juce::Rectangle<float> (origin.x + x0 * u, origin.y + y0 * u, (x1 - x0) * u, (y1 - y0) * u);
    };
    auto write = [&] (const juce::String& s, juce::Rectangle<float> r, float size, juce::Colour c, juce::Justification j)
    {
        g.setFont (e.font (size));
        g.setColour (c);
        g.drawText (s, r, j, false);
    };
    const bool bypassed = p.bypass->get();
    const float left = 7.0f, right = screenWidth - 7.0f;

    // The value that the knob is set to
    juce::String value;
    if (p.knobIsBody) value = juce::String (p.body->get(), 1) + " %";
    else
    {
        const float db = p.level->get();
        value = (db > 0.04f ? "+" : db < -0.04f ? juce::String::fromUTF8 ("\xe2\x88\x92") : juce::String()) + juce::String (std::abs (db), 1) + " dB";
    }
    write (value, at (left, 1.4f, 128.0f, 23.4f), 23.5f, bypassed ? soft : green, juce::Justification::centredLeft);

    // The other readings
    const double rate = p.currentRate.load();
    const float held = juce::jmax (e.heldDb[0], e.heldDb[1]);
    const juce::String peak = held <= meterFloor ? juce::String ("--") : (held > 0.0f ? "+" : "") + juce::String (held, 1).replaceCharacter ('-', (juce::juce_wchar) 0x2212);
    write (p.knobIsBody ? "BODY" : "LEVEL", at (120.0f, 3.6f, right, 9.2f), 5.0f, green, juce::Justification::centredRight);
    // Over 0 dBFS the peak reading turns into a solid block with dark figures
    const bool over = held > 0.0f;
    if (over)
    {
        g.setColour (green);
        g.fillRoundedRectangle (at (right - 25.0f, 10.8f, right + 1.6f, 16.0f), 0.8f * u);
    }
    write ("PEAK  " + peak, at (120.0f, 10.8f, right, 16.0f), 5.2f, over ? juce::Colour (0xff04140a) : soft, juce::Justification::centredRight);
    write (p.knobIsBody ? "LEVEL  " + juce::String (p.level->get(), 1) : "BODY  " + juce::String (p.body->get(), 1),
           at (120.0f, 16.6f, right, 21.8f), 5.2f, soft, juce::Justification::centredRight);

    // Peak meter, -60 to 0 dBFS. The lines sit on whole pixels, so their edges are clean.
    const float pixel = 1.0f / g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto snap = [pixel] (float v) { return pixel * std::round (v / pixel); };
    auto bar = [&] (float x0, float y, float x1)
    {
        const auto area = at (x0, y, x1, y + 0.6f);
        return juce::Rectangle<float> (area.getX(), snap (area.getY()), area.getWidth(), juce::jmax (pixel, snap (area.getHeight())));
    };
    for (int c = 0; c < 2; ++c)
    {
        const float y = 25.4f + 1.5f * (float) c;
        auto place = [&] (float v) { return left + (right - left) * juce::jlimit (0.0f, 1.0f, (v - meterFloor) / -meterFloor); };
        g.setColour (faint);
        g.fillRect (bar (left, y, right));
        g.setColour (green);
        g.fillRect (bar (left, y, place (e.shownDb[c])));
        if (e.heldDb[c] > meterFloor)
        {
            g.setColour (green);
            g.fillRect (bar (place (e.heldDb[c]) - 0.7f, y, place (e.heldDb[c])));
        }
    }

    // Status line
    const juce::String gap = "     ";
    const auto connected = p.connected();
    const juce::String outputName = connected == esco::Output::Lcd5 ? "LCD-5" : connected == esco::Output::Line ? "LINE" : "HEADPHONE";
    const juce::String status = bypassed ? juce::String ("BYPASSED")
        : (p.filter->getIndex() == 0 ? "MINIMUM" : "LINEAR") + gap + outputName
          + (p.invert->get() ? gap + "INVERTED" : juce::String());
    write (status, at (left, 29.4f, 130.0f, 36.0f), 5.4f, green, juce::Justification::centredLeft);
    if (rate > 0.0)
        write (juce::String (rate / 1000.0, std::fmod (rate, 1000.0) < 0.5 ? 0 : 1) + " kHz", at (120.0f, 29.4f, right, 36.0f), 5.4f, green, juce::Justification::centredRight);

    // Lamps
    const bool lit[] = { ! p.knobIsBody, p.knobIsBody, p.filter->getIndex() == 1, connected == esco::Output::Lcd5, p.invert->get(), bypassed };
    for (int i = 0; i < numKeys; ++i)
    {
        if (! lit[i]) continue;
        const auto centre = e.project (keyX + keyPitch * (float) i + lampDx, lampY, 0.0f) - getPosition().toFloat();
        const float size = 0.72f * u;
        g.setColour (green);
        g.fillEllipse (juce::Rectangle<float> (2.0f * size, 2.0f * size).withCentre (centre));
    }
}
