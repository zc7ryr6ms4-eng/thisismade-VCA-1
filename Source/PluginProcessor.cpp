#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
    const float attackMs[]   = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 20.0f, 30.0f };
    const float releaseSec[] = { 0.1f, 0.3f, 0.4f, 0.6f, 0.8f, 1.2f, 0.0f };   // letzter Eintrag = auto
    const float ratios[]     = { 1.5f, 2.0f, 3.0f, 4.0f, 10.0f, 20.0f, 100.0f }; // X = 100:1
    // Weiches Knie, das mit steigender Ratio schmaler wird (typisch für die Feedback-Schaltung)
    const float kneeDb[]     = { 12.0f, 10.0f, 8.0f, 6.0f, 3.0f, 2.0f, 1.0f };
    const int autoIndex = 6;

    // Auto-Release: zwei Stufen. Kurze Spitzen erholen sich schnell,
    // anhaltende Kompression lädt die langsame Stufe und erholt sich träge.
    const float autoFastRelease = 0.15f;
    const float autoSlowCharge  = 0.40f;
    const float autoSlowRelease = 2.00f;

    inline float coef (float seconds, double sampleRate)
    {
        return 1.0f - std::exp (-1.0f / (juce::jmax (1.0e-5f, seconds) * (float) sampleRate));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Vca1Processor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idThreshold, 1 }, "Threshold",
                    NormalisableRange<float> (-20.0f, 20.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idMakeup, 1 }, "Makeup",
                    NormalisableRange<float> (0.0f, 20.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idAttack, 1 }, "Attack",
                    StringArray { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "20 ms", "30 ms" }, 4));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idRelease, 1 }, "Release",
                    StringArray { "0.1 s", "0.3 s", "0.4 s", "0.6 s", "0.8 s", "1.2 s", "Auto" }, 6));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idRatio, 1 }, "Ratio",
                    StringArray { "1.5:1", "2:1", "3:1", "4:1", "10:1", "20:1", "X" }, 3));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idScHpf, 1 }, "S/C HPF",
                    NormalisableRange<float> (0.0f, 185.0f, 1.0f), 0.0f,
                    AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("off") : String (roundToInt (v)) + " Hz"; })
                        .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idMix, 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                    AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { idOversampling, 1 }, "Oversampling",
                    StringArray { "Off", "2x", "4x" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idExtSc, 1 }, "External S/C", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idCompIn, 1 }, "Compressor In", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { idAutoFade, 1 }, "Auto Fade", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { idFadeRate, 1 }, "Fade Rate",
                    NormalisableRange<float> (1.0f, 60.0f, 0.1f, 0.5f), 10.0f,
                    AudioParameterFloatAttributes().withLabel ("s")));
    return layout;
}

Vca1Processor::Vca1Processor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "VCA1", createLayout())
{
    pThreshold    = apvts.getRawParameterValue (idThreshold);
    pMakeup       = apvts.getRawParameterValue (idMakeup);
    pAttack       = apvts.getRawParameterValue (idAttack);
    pRelease      = apvts.getRawParameterValue (idRelease);
    pRatio        = apvts.getRawParameterValue (idRatio);
    pScHpf        = apvts.getRawParameterValue (idScHpf);
    pMix          = apvts.getRawParameterValue (idMix);
    pOversampling = apvts.getRawParameterValue (idOversampling);
    pExtSc        = apvts.getRawParameterValue (idExtSc);
    pCompIn       = apvts.getRawParameterValue (idCompIn);
    pAutoFade     = apvts.getRawParameterValue (idAutoFade);
    pFadeRate     = apvts.getRawParameterValue (idFadeRate);
}

bool Vca1Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto main = layouts.getMainOutputChannelSet();
    if (main != juce::AudioChannelSet::mono() && main != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != main)
        return false;

    const auto sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void Vca1Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseSampleRate = sampleRate;
    maxBlock = juce::jmax (16, samplesPerBlock);
    const int numCh = juce::jmax (1, getMainBusNumOutputChannels());

    for (int i = 0; i < 2; ++i)
    {
        const size_t order = (size_t) (i + 1);
        osMain[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, order,
                                 juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        osSide[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, order,
                                 juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        osMain[(size_t) i]->initProcessing ((size_t) maxBlock);
        osSide[(size_t) i]->initProcessing ((size_t) maxBlock);
    }

    for (int i = 0; i < 3; ++i)
    {
        juce::dsp::ProcessSpec spec { sampleRate * (double) (1 << i), (juce::uint32) (maxBlock << i), (juce::uint32) numCh };
        scFilter[(size_t) i].prepare (spec);
        scFilter[(size_t) i].setType (juce::dsp::StateVariableTPTFilterType::highpass);
        scFilter[(size_t) i].setResonance (0.7071f);
    }

    scBuffer.setSize (numCh, maxBlock);
    makeupSm.reset (sampleRate, 0.03);
    mixSm.reset (sampleRate, 0.03);
    makeupSm.setCurrentAndTargetValue (pMakeup->load());
    mixSm.setCurrentAndTargetValue (pMix->load() * 0.01f);

    envFast = envSlow = 0.0f;
    fadePos = pAutoFade->load() > 0.5f ? 0.0f : 1.0f;
    activeOs = -1;
    updateOversampling (juce::roundToInt (pOversampling->load()));
}

void Vca1Processor::reset()
{
    envFast = envSlow = 0.0f;
    for (auto& f : scFilter)
        f.reset();
    for (size_t i = 0; i < 2; ++i)
    {
        if (osMain[i] != nullptr) osMain[i]->reset();
        if (osSide[i] != nullptr) osSide[i]->reset();
    }
    meterGr.store (0.0f, std::memory_order_relaxed);
}

void Vca1Processor::updateOversampling (int index)
{
    index = juce::jlimit (0, 2, index);
    if (index == activeOs)
        return;

    activeOs = index;
    if (index > 0)
    {
        osMain[(size_t) (index - 1)]->reset();
        osSide[(size_t) (index - 1)]->reset();
        setLatencySamples (juce::roundToInt (osMain[(size_t) (index - 1)]->getLatencyInSamples()));
    }
    else
    {
        setLatencySamples (0);
    }
    scFilter[(size_t) index].reset();
}

void Vca1Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainBuf = getBusBuffer (buffer, true, 0);
    auto sideBuf = getBusCount (true) > 1 ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();
    const int numCh = juce::jmin (mainBuf.getNumChannels(), scBuffer.getNumChannels());
    const int total = mainBuf.getNumSamples();
    if (numCh == 0 || total == 0)
        return;

    updateOversampling (juce::roundToInt (pOversampling->load()));
    const int os = activeOs;
    const int factor = 1 << os;
    const double fs = baseSampleRate * (double) factor;

    // Parameter für diesen Block
    const bool compIn = pCompIn->load() > 0.5f;
    const bool extSc = pExtSc->load() > 0.5f && sideBuf.getNumChannels() > 0;
    const int ratioIdx = juce::jlimit (0, 6, juce::roundToInt (pRatio->load()));
    const int attackIdx = juce::jlimit (0, 6, juce::roundToInt (pAttack->load()));
    const int releaseIdx = juce::jlimit (0, 6, juce::roundToInt (pRelease->load()));
    const bool autoRelease = releaseIdx == autoIndex;

    const float thresholdDb = pThreshold->load() + referenceLevelDb;
    const float slope = 1.0f / ratios[ratioIdx] - 1.0f;   // negativ
    const float knee = kneeDb[ratioIdx];

    const float aCoef = coef (attackMs[attackIdx] * 0.001f, fs);
    // Ist der Kompressor ausgeschaltet, klingt die Regelung zuegig (50 ms) auf 0 dB aus.
    const float rCoef = coef (! compIn ? 0.05f : (autoRelease ? autoFastRelease : releaseSec[releaseIdx]), fs);
    const float slowUp = coef (autoSlowCharge, fs);
    const float slowDown = coef (compIn ? autoSlowRelease : 0.05f, fs);

    const float hpfHz = pScHpf->load();
    const bool hpfOn = hpfHz >= 20.0f;
    auto& hpf = scFilter[(size_t) os];
    if (hpfOn)
        hpf.setCutoffFrequency (hpfHz);

    makeupSm.setTargetValue (compIn ? pMakeup->load() : 0.0f);
    mixSm.setTargetValue (compIn ? pMix->load() * 0.01f : 1.0f);

    const float fadeTarget = pAutoFade->load() > 0.5f ? 0.0f : 1.0f;
    const float fadeStep = 1.0f / (juce::jmax (0.1f, pFadeRate->load()) * (float) baseSampleRate);

    // Ungueltige Werte (NaN/Inf) vom Eingang entfernen: sie wuerden sonst die Filter
    // und die Regelung dauerhaft vergiften.
    auto sanitise = [] (juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto* d = b.getWritePointer (ch);
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (d[i]))
                    d[i] = 0.0f;
        }
    };
    sanitise (mainBuf);
    if (extSc)
        sanitise (sideBuf);

    float grPeak = 0.0f;

    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);

        // Sidechain-Quelle: externer Eingang oder das Signal selbst
        for (int ch = 0; ch < numCh; ++ch)
        {
            if (extSc)
                scBuffer.copyFrom (ch, 0, sideBuf, juce::jmin (ch, sideBuf.getNumChannels() - 1), start, n);
            else
                scBuffer.copyFrom (ch, 0, mainBuf, ch, start, n);
        }

        juce::dsp::AudioBlock<float> mainBlock (mainBuf.getArrayOfWritePointers(), (size_t) numCh, (size_t) start, (size_t) n);
        juce::dsp::AudioBlock<float> sideBlock (scBuffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) 0, (size_t) n);

        juce::dsp::AudioBlock<float> work = mainBlock;
        juce::dsp::AudioBlock<float> side = sideBlock;
        if (os > 0)
        {
            work = osMain[(size_t) (os - 1)]->processSamplesUp (mainBlock);
            side = osSide[(size_t) (os - 1)]->processSamplesUp (sideBlock);
        }

        const int len = (int) work.getNumSamples();
        for (int i = 0; i < len; ++i)
        {
            // Detektor: Spitzenwert des lauteren Kanals
            float peak = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
            {
                // Detektor-Eingang auf +36 dBFS begrenzen: ein einzelner Ausreisser (z. B. 1e30)
                // wuerde sonst die Regelung sekundenlang zuziehen. Das Audiosignal selbst bleibt unberuehrt.
                float s = juce::jlimit (-64.0f, 64.0f, side.getSample (ch, i));
                if (hpfOn)
                    s = hpf.processSample (ch, s);
                peak = juce::jmax (peak, std::abs (s));
            }

            // Kennlinie mit weichem Knie -> gewünschte Gain Reduction in dB (positiv)
            float target = 0.0f;
            if (compIn)
            {
                const float over = juce::Decibels::gainToDecibels (peak, -120.0f) - thresholdDb;
                if (2.0f * over >= knee)
                    target = -slope * over;
                else if (2.0f * over > -knee)
                    target = -slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            }

            target = juce::jmin (target, 60.0f);

            // Zeitverhalten
            envFast += (target > envFast ? aCoef : rCoef) * (target - envFast);
            if (! std::isfinite (envFast) || (target == 0.0f && envFast < 1.0e-5f))
                envFast = 0.0f;
            float gr = envFast;
            if (autoRelease)
            {
                envSlow += (target > envSlow ? slowUp : slowDown) * (target - envSlow);
                if (! std::isfinite (envSlow) || (target == 0.0f && envSlow < 1.0e-5f))
                    envSlow = 0.0f;
                gr = juce::jmax (envFast, envSlow);
            }
            else
            {
                envSlow = envFast;
            }
            grPeak = juce::jmax (grPeak, gr);

            // Makeup und Mix nur einmal pro Eingangs-Sample weiterschalten
            const bool tick = (i % factor) == 0;
            const float makeup = tick ? makeupSm.getNextValue() : makeupSm.getCurrentValue();
            const float mix = tick ? mixSm.getNextValue() : mixSm.getCurrentValue();
            const float gain = juce::Decibels::decibelsToGain (makeup - gr);

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float dry = work.getSample (ch, i);
                work.setSample (ch, i, dry + mix * (dry * gain - dry));
            }
        }

        if (os > 0)
            osMain[(size_t) (os - 1)]->processSamplesDown (mainBlock);

        // Auto Fade am Ausgang
        if (fadePos != fadeTarget || fadeTarget < 1.0f)
        {
            for (int i = 0; i < n; ++i)
            {
                if (fadePos < fadeTarget)
                    fadePos = juce::jmin (fadeTarget, fadePos + fadeStep);
                else if (fadePos > fadeTarget)
                    fadePos = juce::jmax (fadeTarget, fadePos - fadeStep);
                const float g = fadePos * fadePos;
                for (int ch = 0; ch < numCh; ++ch)
                    mainBuf.setSample (ch, start + i, mainBuf.getSample (ch, start + i) * g);
            }
        }
    }

    meterGr.store (grPeak, std::memory_order_relaxed);
}

// ------------------------------------------------------------------ Presets
int Vca1Processor::getNumPrograms() { return vca1NumPresets; }

const juce::String Vca1Processor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, vca1NumPresets) ? juce::String (vca1Presets[index].name) : juce::String();
}

void Vca1Processor::setCurrentProgram (int index)
{
    // Hosts melden beim Laden einer Sitzung oft das aktuelle Programm erneut.
    // Das darf die gespeicherten Einstellungen nicht mit Preset-Werten ueberschreiben.
    if (index != currentProgram)
        loadPreset (index);
}

void Vca1Processor::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, vca1NumPresets))
        return;

    currentProgram = index;
    const auto& p = vca1Presets[index];

    auto set = [this] (const char* id, float value)
    {
        if (auto* param = apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (value));
            param->endChangeGesture();
        }
    };

    undoManager.beginNewTransaction ("Preset");
    set (idThreshold, p.threshold);
    set (idMakeup, p.makeup);
    set (idAttack, (float) p.attack);
    set (idRelease, (float) p.release);
    set (idRatio, (float) p.ratio);
    set (idScHpf, p.scHpf);
    set (idMix, p.mix);
    set (idOversampling, (float) p.oversampling);
    set (idCompIn, 1.0f);
}

// ------------------------------------------------------------------ Zustand
void Vca1Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void Vca1Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid() && state.hasType (apvts.state.getType()))
        {
            currentProgram = juce::jlimit (0, vca1NumPresets - 1, (int) state.getProperty ("program", 0));
            apvts.replaceState (state);
            undoManager.clearUndoHistory();
        }
    }
}

void Vca1Processor::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot)
        return;

    auto current = apvts.copyState();
    current.setProperty ("program", currentProgram, nullptr);
    slots[(size_t) activeSlot] = current;

    if (slots[(size_t) slot].isValid())
    {
        currentProgram = juce::jlimit (0, vca1NumPresets - 1, (int) slots[(size_t) slot].getProperty ("program", 0));
        apvts.replaceState (slots[(size_t) slot].createCopy());
        undoManager.clearUndoHistory();
    }
    activeSlot = slot;
}

juce::AudioProcessorEditor* Vca1Processor::createEditor() { return new Vca1Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Vca1Processor(); }
