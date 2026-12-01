#include "PluginEditor.h"

namespace
{
    // Aufteilung des Fensters (700 x 700)
    const juce::Rectangle<int> leftPanel  { 14, 70, 320, 572 };
    const juce::Rectangle<int> meterArea  { 348, 70, 338, 182 };
    const juce::Rectangle<int> sidePanel  { 348, 264, 338, 378 };
    const juce::Rectangle<int> bottomBar  { 14, 654, 672, 30 };

    const int knobSize = 60;
    const int knobCentreY = 78;      // Abstand der Knopfmitte von der Zellen-Oberkante
    const float tickInner = 33.0f, tickOuter = 41.0f, markRadius = 51.0f;

    juce::Rectangle<int> gridCell (juce::Rectangle<int> panel, int cols, int rows, int col, int row)
    {
        const int w = panel.getWidth() / cols, h = panel.getHeight() / rows;
        return { panel.getX() + col * w, panel.getY() + row * h, w, h };
    }

    juce::Point<float> polar (juce::Point<float> centre, float radius, float degFromTop)
    {
        const float a = juce::degreesToRadians (degFromTop);
        return { centre.x + radius * std::sin (a), centre.y - radius * std::cos (a) };
    }
}

juce::Font vcaSans (float height, bool bold)
{
    return juce::Font (juce::FontOptions().withHeight (height).withStyle (bold ? "Bold" : "Regular"));
}

juce::Font vcaMono (float height)
{
    return juce::Font (juce::FontOptions().withName (juce::Font::getDefaultMonospacedFontName()).withHeight (height));
}

// ------------------------------------------------------------- LookAndFeel
void Vca1LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                        float rotaryStartAngle, float rotaryEndAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (1.0f);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    g.setColour (juce::Colours::black.withAlpha (0.08f));
    g.fillEllipse (bounds.translated (0.0f, 2.0f));
    g.setColour (pal::button);
    g.fillEllipse (bounds);
    g.setColour (pal::border);
    g.drawEllipse (bounds, 1.0f);
    g.setColour (pal::panelEdge.withAlpha (0.6f));
    g.drawEllipse (bounds.reduced (radius * 0.2f), 1.0f);

    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float deg = juce::radiansToDegrees (angle);
    g.setColour (pal::orange);
    g.drawLine ({ polar (centre, radius * 0.42f, deg), polar (centre, radius * 0.9f, deg) }, 3.0f);
}

void Vca1LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    const auto bounds = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool accent = (bool) b.getProperties().getWithDefault ("accent", false);
    const bool pill = (bool) b.getProperties().getWithDefault ("pill", false);
    const bool lit = accent && b.getToggleState();
    const float corner = pill ? bounds.getHeight() * 0.5f : 10.0f;

    g.setColour (lit ? pal::orange : (down ? pal::buttonDown : (highlighted ? pal::button.brighter (0.2f) : pal::button)));
    g.fillRoundedRectangle (bounds, corner);
    g.setColour (lit ? pal::orange : pal::border);
    g.drawRoundedRectangle (bounds, corner, 1.0f);

    if ((bool) b.getProperties().getWithDefault ("led", false))
    {
        g.setColour (b.getToggleState() ? pal::orange : pal::ledOff);
        g.fillRect (bounds.getRight() - 16.0f, bounds.getY() + 9.0f, 7.0f, 7.0f);
    }
}

void Vca1LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool accent = (bool) b.getProperties().getWithDefault ("accent", false);
    const bool big = (bool) b.getProperties().getWithDefault ("big", false);
    g.setFont (vcaMono (big ? 15.0f : 11.0f));
    g.setColour (accent && b.getToggleState() ? pal::panel : pal::ink.withAlpha (b.isEnabled() ? 1.0f : 0.35f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

// ---------------------------------------------------------------- VU-Meter
void VuMeter::setValue (float gainReductionDb)
{
    const float v = juce::jlimit (0.0f, 22.0f, gainReductionDb);
    if (std::abs (v - value) > 0.01f)
    {
        value = v;
        repaint();
    }
}

void VuMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (pal::display);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colour (0xff8c8c8f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    // Skala: 0 bis 20 dB über -48 bis +48 Grad
    const juce::Point<float> pivot { b.getCentreX(), b.getBottom() - 12.0f };
    const float radius = b.getHeight() * 0.65f;
    auto degFor = [] (float db) { return -48.0f + db / 20.0f * 96.0f; };

    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f,
                       juce::degreesToRadians (-48.0f), juce::degreesToRadians (48.0f), true);
    g.setColour (pal::red);
    g.strokePath (arc, juce::PathStrokeType (1.5f));

    g.setFont (vcaMono (13.0f));
    for (int db = 0; db <= 20; ++db)
    {
        const bool major = db % 4 == 0;
        const float deg = degFor ((float) db);
        g.drawLine ({ polar (pivot, radius, deg), polar (pivot, radius + (major ? 11.0f : 5.0f), deg) }, 1.5f);
        if (major)
        {
            const auto p = polar (pivot, radius + 25.0f, deg);
            g.drawText (juce::String (db), juce::Rectangle<float> (40.0f, 16.0f).withCentre (p), juce::Justification::centred, false);
        }
    }

    g.setColour (pal::redDim);
    g.setFont (vcaSans (10.0f));
    g.drawText ("dB COMPRESSION", b.withTop (pivot.y - radius + 44.0f).withHeight (14.0f), juce::Justification::centred, false);

    g.setColour (pal::red);
    g.setFont (vcaMono (11.0f));
    g.drawText ("GR " + juce::String (value, 1) + " dB", b.reduced (12.0f, 8.0f), juce::Justification::bottomRight, false);

    // Zeiger
    const float deg = degFor (juce::jmin (value, 21.0f));
    g.setColour (juce::Colour (0xffff5a4a));
    g.drawLine ({ pivot, polar (pivot, radius + 6.0f, deg) }, 2.0f);
    g.setColour (pal::redDim);
    g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre (pivot));
}

// ------------------------------------------------------------------ Editor
Vca1Editor::Vca1Editor (Vca1Processor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    // Linkes Feld: zwei Spalten, vier Reihen
    addKnob (Vca1Processor::idThreshold, "01  THRESHOLD",
             { { -20, "-20" }, { -16, "" }, { -12, "" }, { -8, "" }, { -4, "" }, { 0, "0" }, { 4, "" }, { 8, "" }, { 12, "" }, { 16, "" }, { 20, "+20" } },
             gridCell (leftPanel, 2, 4, 0, 0));
    addKnob (Vca1Processor::idMakeup, "02  MAKEUP",
             { { 0, "0" }, { 2, "" }, { 4, "" }, { 6, "" }, { 8, "" }, { 10, "10" }, { 12, "" }, { 14, "" }, { 16, "" }, { 18, "" }, { 20, "+20" } },
             gridCell (leftPanel, 2, 4, 1, 0));
    addKnob (Vca1Processor::idAttack, "03  ATTACK ms",
             { { 0, ".1" }, { 1, ".3" }, { 2, "1" }, { 3, "3" }, { 4, "10" }, { 5, "20" }, { 6, "30" } },
             gridCell (leftPanel, 2, 4, 0, 1));
    addKnob (Vca1Processor::idRelease, "04  RELEASE s",
             { { 0, ".1" }, { 1, ".3" }, { 2, ".4" }, { 3, ".6" }, { 4, ".8" }, { 5, "1.2" }, { 6, "auto" } },
             gridCell (leftPanel, 2, 4, 1, 1));
    addKnob (Vca1Processor::idRatio, "05  RATIO",
             { { 0, "1.5" }, { 1, "2" }, { 2, "3" }, { 3, "4" }, { 4, "10" }, { 5, "20" }, { 6, "x" } },
             gridCell (leftPanel, 2, 4, 0, 2));
    addKnob (Vca1Processor::idScHpf, "07  S/C HPF Hz",
             { { 0, "off" }, { 18.5f, "" }, { 37, "" }, { 55.5f, "" }, { 74, "" }, { 92.5f, "" }, { 111, "" }, { 129.5f, "" }, { 148, "" }, { 166.5f, "" }, { 185, "185" } },
             gridCell (leftPanel, 2, 4, 0, 3));
    addKnob (Vca1Processor::idMix, "08  MIX",
             { { 0, "dry" }, { 10, "" }, { 20, "" }, { 30, "" }, { 40, "" }, { 50, "" }, { 60, "" }, { 70, "" }, { 80, "" }, { 90, "" }, { 100, "wet" } },
             gridCell (leftPanel, 2, 4, 1, 3));

    // Rechtes Feld: zwei Spalten, zwei Reihen
    addKnob (Vca1Processor::idOversampling, "09  OVERSAMPLING",
             { { 0, "off" }, { 1, "2x" }, { 2, "4x" } },
             gridCell (sidePanel, 2, 2, 0, 0), 50.0f);
    addKnob (Vca1Processor::idFadeRate, "11  FADE RATE s",
             { { 1, "1" }, { 3, "3" }, { 5, "5" }, { 10, "10" }, { 20, "20" }, { 40, "40" }, { 60, "60" } },
             gridCell (sidePanel, 2, 2, 0, 1));

    addAndMakeVisible (meter);

    auto setupToggle = [this] (juce::TextButton& b, const char* paramId, std::unique_ptr<ButtonAttachment>& att)
    {
        b.setClickingTogglesState (true);
        b.onStateChange = [this, &b] { if (b.isDown()) proc.undoManager.beginNewTransaction(); };
        addAndMakeVisible (b);
        att = std::make_unique<ButtonAttachment> (proc.apvts, paramId, b);
    };

    inButton.getProperties().set ("accent", true);
    inButton.getProperties().set ("big", true);
    setupToggle (inButton, Vca1Processor::idCompIn, inAttachment);
    extScButton.getProperties().set ("led", true);
    setupToggle (extScButton, Vca1Processor::idExtSc, extScAttachment);
    fadeButton.getProperties().set ("led", true);
    setupToggle (fadeButton, Vca1Processor::idAutoFade, fadeAttachment);

    for (auto* b : { &undoButton, &redoButton, &aButton, &bButton, &prevButton, &nextButton, &presetButton })
    {
        b->getProperties().set ("pill", true);
        addAndMakeVisible (*b);
    }
    aButton.getProperties().set ("accent", true);
    bButton.getProperties().set ("accent", true);

    undoButton.onClick = [this] { proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    aButton.onClick = [this] { proc.switchAB (0); };
    bButton.onClick = [this] { proc.switchAB (1); };
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.setTitle ("Voriges Preset");
    nextButton.setTitle ("Naechstes Preset");

    setResizable (false, false);
    setSize (editorWidth, editorHeight);
    startTimerHz (30);
}

Vca1Editor::~Vca1Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Vca1Editor::addKnob (const juce::String& paramId, const juce::String& label, std::vector<Tick> ticks,
                          juce::Rectangle<int> cell, float sweepDeg)
{
    auto k = std::make_unique<Knob>();
    k->paramId = paramId;
    k->label = label;
    k->ticks = std::move (ticks);
    k->cell = cell;
    k->sweepDeg = sweepDeg;

    k->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
    const float sweep = juce::degreesToRadians (sweepDeg);
    k->slider->setRotaryParameters (juce::MathConstants<float>::twoPi - sweep, juce::MathConstants<float>::twoPi + sweep, true);
    k->slider->setPopupDisplayEnabled (true, true, this);
    k->slider->setTitle (label.substring (4));
    k->slider->onValueChange = [this, cell] { repaint (cell); };
    k->slider->onDragStart = [this] { proc.undoManager.beginNewTransaction(); };
    addAndMakeVisible (*k->slider);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, *k->slider);

    knobs.push_back (std::move (k));
}

void Vca1Editor::resized()
{
    for (auto& k : knobs)
        k->slider->setBounds (juce::Rectangle<int> (knobSize, knobSize)
                                  .withCentre ({ k->cell.getCentreX(), k->cell.getY() + knobCentreY }));

    meter.setBounds (meterArea);

    // 06 COMPRESSOR: Taste in der Zelle rechts neben RATIO
    const auto inCell = gridCell (leftPanel, 2, 4, 1, 2);
    inButton.setBounds (juce::Rectangle<int> (76, 76).withCentre ({ inCell.getCentreX(), inCell.getY() + knobCentreY }));

    const auto scCell = gridCell (sidePanel, 2, 2, 1, 0);
    extScButton.setBounds (juce::Rectangle<int> (scCell.getWidth() - 24, 52).withCentre ({ scCell.getCentreX(), scCell.getY() + knobCentreY }));
    const auto fadeCell = gridCell (sidePanel, 2, 2, 1, 1);
    fadeButton.setBounds (juce::Rectangle<int> (fadeCell.getWidth() - 24, 52).withCentre ({ fadeCell.getCentreX(), fadeCell.getY() + knobCentreY }));

    auto bar = bottomBar.reduced (2, 3);
    undoButton.setBounds (bar.removeFromLeft (54));  bar.removeFromLeft (6);
    redoButton.setBounds (bar.removeFromLeft (54));  bar.removeFromLeft (6);
    aButton.setBounds (bar.removeFromLeft (36));     bar.removeFromLeft (6);
    bButton.setBounds (bar.removeFromLeft (36));     bar.removeFromLeft (14);
    prevButton.setBounds (bar.removeFromLeft (36));  bar.removeFromLeft (6);
    nextButton.setBounds (bar.removeFromRight (36)); bar.removeFromRight (6);
    presetButton.setBounds (bar);
}

void Vca1Editor::paintKnobScale (juce::Graphics& g, const Knob& k)
{
    g.setFont (vcaSans (10.5f));
    g.setColour (pal::label);
    g.drawText (k.label, k.cell.getX() + 10, k.cell.getY() + 8, k.cell.getWidth() - 12, 14, juce::Justification::centredLeft, false);

    const juce::Point<float> centre { (float) k.cell.getCentreX(), (float) (k.cell.getY() + knobCentreY) };
    const double current = k.slider->valueToProportionOfLength (k.slider->getValue());

    g.setFont (vcaMono (10.5f));
    for (const auto& t : k.ticks)
    {
        const double prop = k.slider->valueToProportionOfLength ((double) t.value);
        const float deg = -k.sweepDeg + (float) prop * 2.0f * k.sweepDeg;
        g.setColour (prop <= current + 1.0e-4 ? pal::orange : pal::tickOff);
        g.drawLine ({ polar (centre, tickInner, deg), polar (centre, tickOuter, deg) }, 1.5f);

        if (t.text[0] != 0)
        {
            g.setColour (pal::ink);
            g.drawText (t.text, juce::Rectangle<float> (40.0f, 14.0f).withCentre (polar (centre, markRadius, deg)),
                        juce::Justification::centred, false);
        }
    }
}

void Vca1Editor::paint (juce::Graphics& g)
{
    g.fillAll (pal::frame);

    // Gehäuse mit Punktraster
    const auto plate = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (plate, 14.0f);
    g.setColour (pal::dot);
    for (int y = 13; y < getHeight() - 8; y += 16)
        for (int x = 13; x < getWidth() - 8; x += 16)
            g.fillEllipse ((float) x - 1.1f, (float) y - 1.1f, 2.2f, 2.2f);
    g.setColour (pal::panelEdge);
    g.drawRoundedRectangle (plate, 14.0f, 1.2f);

    // Name und Modell
    g.setColour (pal::ink);
    g.setFont (vcaSans (30.0f));
    g.drawText ("thisismade", 26, 12, 260, 34, juce::Justification::centredLeft, false);
    g.setColour (pal::label);
    g.setFont (vcaSans (10.5f));
    g.drawText ("VCA-1 / STEREO BUS COMPRESSOR", 27, 46, 300, 14, juce::Justification::centredLeft, false);

    const juce::Rectangle<float> badge (620.0f, 22.0f, 58.0f, 18.0f);
    g.setColour (pal::orange);
    g.drawRoundedRectangle (badge, 9.0f, 1.2f);
    g.setFont (vcaSans (10.5f));
    g.drawText ("VCA", badge, juce::Justification::centred, false);

    // Bedienfelder
    for (const auto& r : { leftPanel, sidePanel })
    {
        g.setColour (pal::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (pal::line);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }

    for (const auto& k : knobs)
        paintKnobScale (g, *k);

    g.setFont (vcaSans (10.5f));
    g.setColour (pal::label);
    auto cellLabel = [&g] (juce::Rectangle<int> cell, const char* text)
    {
        g.drawText (text, cell.getX() + 10, cell.getY() + 8, cell.getWidth() - 12, 14, juce::Justification::centredLeft, false);
    };
    cellLabel (gridCell (leftPanel, 2, 4, 1, 2), "06  COMPRESSOR");
    cellLabel (gridCell (sidePanel, 2, 2, 1, 0), "10  SIDECHAIN");
    cellLabel (gridCell (sidePanel, 2, 2, 1, 1), "12  AUTO FADE");
}

void Vca1Editor::timerCallback()
{
    // Zeigerträgheit: schnell hoch, langsamer zurück
    const float target = proc.getGainReductionDb();
    meterSmoothed += (target > meterSmoothed ? 0.5f : 0.15f) * (target - meterSmoothed);
    meter.setValue (meterSmoothed);

    const auto name = proc.getProgramName (proc.getCurrentProgram());
    if (presetButton.getButtonText() != name)
        presetButton.setButtonText (name);

    aButton.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
    bButton.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);
    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
}

void Vca1Editor::showPresetMenu()
{
    juce::PopupMenu menu;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        menu.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram());

    juce::Component::SafePointer<Vca1Editor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                safe->proc.loadPreset (result - 1);
                        });
}

void Vca1Editor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.loadPreset ((proc.getCurrentProgram() + delta + n) % n);
}
