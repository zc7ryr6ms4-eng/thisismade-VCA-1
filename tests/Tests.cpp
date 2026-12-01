// Signaltests für thisismade VCA-1. Läuft ohne Host: erzeugt Testsignale, schickt sie durch
// den Processor und vergleicht mit den rechnerisch erwarteten Werten.
// Rückgabewert 0 = alle Prüfungen bestanden.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include "../Source/PluginProcessor.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok)
            ++failures;
        std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    }

    void setParam (Vca1Processor& p, const char* id, float value)
    {
        auto* param = p.apvts.getParameter (id);
        jassert (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    float db (float gain) { return juce::Decibels::gainToDecibels (gain, -200.0f); }
    float amp (float decibels) { return juce::Decibels::decibelsToGain (decibels); }

    juce::AudioBuffer<float> sine (int channels, int samples, double sampleRate, double freq, float peak)
    {
        juce::AudioBuffer<float> b (channels, samples);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < samples; ++i)
                b.setSample (ch, i, peak * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / sampleRate));
        return b;
    }

    juce::AudioBuffer<float> constant (int channels, int samples, float value)
    {
        juce::AudioBuffer<float> b (channels, samples);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < samples; ++i)
                b.setSample (ch, i, value);
        return b;
    }

    /** Verarbeitet den Puffer blockweise an Ort und Stelle. grTrace bekommt je Block die gemeldete Gain Reduction. */
    void run (Vca1Processor& p, juce::AudioBuffer<float>& buffer, int blockSize, std::vector<float>* grTrace = nullptr)
    {
        juce::MidiBuffer midi;
        for (int start = 0; start < buffer.getNumSamples(); start += blockSize)
        {
            const int n = juce::jmin (blockSize, buffer.getNumSamples() - start);
            juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, n);
            p.processBlock (view, midi);
            if (grTrace != nullptr)
                grTrace->push_back (p.getGainReductionDb());
        }
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i)))
                    return false;
        return true;
    }

    float peakOf (const juce::AudioBuffer<float>& b, int from, int to)
    {
        float m = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            m = juce::jmax (m, b.getMagnitude (ch, from, to - from));
        return m;
    }

    float maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int from, int to)
    {
        float m = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = from; i < to; ++i)
                m = juce::jmax (m, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return m;
    }

    std::unique_ptr<Vca1Processor> make (double sampleRate, int block, int channels = 2)
    {
        auto p = std::make_unique<Vca1Processor>();
        juce::AudioProcessor::BusesLayout layout;
        const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        layout.inputBuses.add (set);
        layout.inputBuses.add (juce::AudioChannelSet::disabled());
        layout.outputBuses.add (set);
        const bool ok = p->setBusesLayout (layout);
        jassertquiet (ok);
        p->setRateAndBufferSizeDetails (sampleRate, block);
        p->prepareToPlay (sampleRate, block);
        return p;
    }

    const char* osName[] = { "off", "2x", "4x" };

    // ------------------------------------------------------------------ Tests
    void testSilence()
    {
        for (int os = 0; os < 3; ++os)
        {
            auto p = make (48000.0, 512);
            setParam (*p, Vca1Processor::idOversampling, (float) os);
            setParam (*p, Vca1Processor::idMakeup, 20.0f);
            auto b = constant (2, 48000, 0.0f);
            run (*p, b, 512);
            check (peakOf (b, 0, b.getNumSamples()) == 0.0f, juce::String ("Stille bleibt exakt Stille, Oversampling ") + osName[os]);
        }
    }

    void testBypassExact()
    {
        auto p = make (48000.0, 512);
        setParam (*p, Vca1Processor::idThreshold, -20.0f);
        setParam (*p, Vca1Processor::idRatio, 4.0f);
        setParam (*p, Vca1Processor::idMakeup, 6.0f);
        auto warm = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        run (*p, warm, 512);                               // erst komprimieren
        setParam (*p, Vca1Processor::idCompIn, 0.0f);       // dann ausschalten
        auto settle = sine (2, 96000, 48000.0, 1000.0, 0.5f);
        run (*p, settle, 512);
        const auto ref = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        auto b = ref;
        run (*p, b, 512);
        check (maxDiff (b, ref, 0, b.getNumSamples()) == 0.0f, "IN aus (Oversampling off): Ausgang bitgenau gleich Eingang");
    }

    void testBelowThreshold()
    {
        auto p = make (48000.0, 512);
        setParam (*p, Vca1Processor::idThreshold, 10.0f);   // -8 dBFS
        setParam (*p, Vca1Processor::idRatio, 3.0f);        // 4:1, Knie 6 dB -> Einsatz ab -11 dBFS
        const auto ref = sine (2, 48000, 48000.0, 1000.0, amp (-20.0f));
        auto b = ref;
        run (*p, b, 512);
        check (maxDiff (b, ref, 0, b.getNumSamples()) == 0.0f, "Signal unter dem Einsatzpunkt bleibt bitgenau unverändert");
    }

    void testStaticCurve()
    {
        // Threshold -2 dB am Regler = -20 dBFS; Sinus mit Spitze -8 dBFS liegt 12 dB darüber.
        const float ratioValue[] = { 1.5f, 2.0f, 3.0f, 4.0f, 10.0f, 20.0f, 100.0f };
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            for (int ratioIdx : { 1, 3, 4 })
            {
                auto p = make (sr, 512);
                setParam (*p, Vca1Processor::idThreshold, -2.0f);
                setParam (*p, Vca1Processor::idRatio, (float) ratioIdx);
                setParam (*p, Vca1Processor::idAttack, 2.0f);    // 1 ms
                setParam (*p, Vca1Processor::idRelease, 5.0f);   // 1.2 s
                const int len = (int) (sr * 3.0);
                auto b = sine (2, len, sr, 1000.0, amp (-8.0f));
                run (*p, b, 512);
                const float expectedGr = 12.0f * (1.0f - 1.0f / ratioValue[ratioIdx]);
                const float measuredGr = -8.0f - db (peakOf (b, len - (int) (sr * 0.5), len));
                check (std::abs (measuredGr - expectedGr) < 0.5f && allFinite (b),
                       juce::String::formatted ("Kennlinie %g:1 bei %g Hz: erwartet %.2f dB, gemessen %.2f dB",
                                                (double) ratioValue[ratioIdx], sr, (double) expectedGr, (double) measuredGr));
            }
        }
    }

    void testAttackRelease()
    {
        const double sr = 48000.0;
        const int block = 16;
        // Gleichspannung als Testsignal, damit die Regelung einen konstanten Zielwert sieht.
        struct Case { int index; float seconds; };
        for (Case c : { Case { 4, 0.010f }, Case { 6, 0.030f } })
        {
            auto p = make (sr, block);
            setParam (*p, Vca1Processor::idThreshold, -2.0f);
            setParam (*p, Vca1Processor::idRatio, 3.0f);
            setParam (*p, Vca1Processor::idAttack, (float) c.index);
            auto b = constant (2, (int) sr, amp (-8.0f));
            std::vector<float> gr;
            run (*p, b, block, &gr);
            const float target = 9.0f * (1.0f - std::exp (-1.0f));
            int i = 0;
            while (i < (int) gr.size() && gr[(size_t) i] < target) ++i;
            const float measured = (float) ((i + 1) * block) / (float) sr;
            check (std::abs (measured - c.seconds) < c.seconds * 0.1f + 0.0005f,
                   juce::String::formatted ("Attack %.0f ms: 63 %% der Regelung nach %.1f ms", (double) c.seconds * 1000.0, (double) measured * 1000.0));
        }

        for (Case c : { Case { 0, 0.1f }, Case { 3, 0.6f }, Case { 5, 1.2f } })
        {
            auto p = make (sr, block);
            setParam (*p, Vca1Processor::idThreshold, -2.0f);
            setParam (*p, Vca1Processor::idRatio, 3.0f);
            setParam (*p, Vca1Processor::idAttack, 0.0f);
            setParam (*p, Vca1Processor::idRelease, (float) c.index);
            auto on = constant (2, (int) sr, amp (-8.0f));
            run (*p, on, block);
            const float start = p->getGainReductionDb();
            auto off = constant (2, (int) (sr * 4.0), 0.0f);
            std::vector<float> gr;
            run (*p, off, block, &gr);
            const float target = start * std::exp (-1.0f);
            int i = 0;
            while (i < (int) gr.size() && gr[(size_t) i] > target) ++i;
            const float measured = (float) (i * block) / (float) sr;
            check (std::abs (measured - c.seconds) < c.seconds * 0.1f,
                   juce::String::formatted ("Release %.1f s: Rückgang auf 37 %% nach %.3f s", (double) c.seconds, (double) measured));
        }
    }

    void testBlockSizeIndependence()
    {
        const auto ref = sine (2, 48000, 48000.0, 220.0, 0.7f);
        juce::AudioBuffer<float> results[4];
        const int sizes[] = { 512, 1, 37, 4096 };   // 4096 ist größer als der angemeldete Block
        for (int k = 0; k < 4; ++k)
        {
            auto p = make (48000.0, 512);
            setParam (*p, Vca1Processor::idThreshold, -10.0f);
            setParam (*p, Vca1Processor::idRatio, 3.0f);
            setParam (*p, Vca1Processor::idMakeup, 4.0f);
            setParam (*p, Vca1Processor::idMix, 70.0f);
            results[k] = ref;
            run (*p, results[k], sizes[k]);
        }
        for (int k = 1; k < 4; ++k)
            check (maxDiff (results[0], results[k], 0, 48000) < 1.0e-6f,
                   juce::String::formatted ("Ergebnis unabhängig von der Blockgröße (512 gegen %d)", sizes[k]));
    }

    void testInvalidInput()
    {
        for (int os = 0; os < 3; ++os)
        {
            auto p = make (48000.0, 512);
            setParam (*p, Vca1Processor::idOversampling, (float) os);
            setParam (*p, Vca1Processor::idThreshold, -10.0f);
            setParam (*p, Vca1Processor::idScHpf, 100.0f);
            auto bad = sine (2, 4096, 48000.0, 1000.0, 0.5f);
            bad.setSample (0, 100, std::numeric_limits<float>::quiet_NaN());
            bad.setSample (1, 200, std::numeric_limits<float>::infinity());
            bad.setSample (0, 300, -std::numeric_limits<float>::infinity());
            bad.setSample (1, 400, 1.0e30f);
            bad.setSample (0, 500, 1.0e-40f);
            run (*p, bad, 512);
            const bool finiteNow = allFinite (bad);

            auto settle = constant (2, 48000 * 6, 0.0f);     // sehr lauter Wert muss wieder ausklingen
            run (*p, settle, 512);
            auto after = sine (2, 48000, 48000.0, 1000.0, amp (-40.0f));
            run (*p, after, 512);
            const float level = db (peakOf (after, 24000, 48000));
            check (finiteNow && allFinite (after) && std::abs (level + 40.0f) < 0.2f,
                   juce::String::formatted ("NaN/Inf/Extremwerte am Eingang, Oversampling %s: Ausgang bleibt gültig, danach wieder %.2f dBFS (soll -40)",
                                            osName[os], (double) level));
        }
    }

    void testOversamplingLevelAndLatency()
    {
        for (int os = 1; os < 3; ++os)
        {
            auto p = make (48000.0, 512);
            setParam (*p, Vca1Processor::idOversampling, (float) os);
            setParam (*p, Vca1Processor::idCompIn, 0.0f);
            auto warm = constant (2, 4096, 0.0f);
            run (*p, warm, 512);

            auto impulse = constant (2, 4096, 0.0f);
            impulse.setSample (0, 1000, 1.0f);
            impulse.setSample (1, 1000, 1.0f);
            run (*p, impulse, 512);
            int pos = 0;
            float best = 0.0f;
            for (int i = 0; i < impulse.getNumSamples(); ++i)
                if (std::abs (impulse.getSample (0, i)) > best) { best = std::abs (impulse.getSample (0, i)); pos = i; }
            const int reported = p->getLatencySamples();
            check (std::abs ((pos - 1000) - reported) <= 2,
                   juce::String::formatted ("Oversampling %s: gemeldete Latenz %d Samples, gemessen %d", osName[os], reported, pos - 1000));

            auto b = sine (2, 48000, 48000.0, 1000.0, 0.5f);
            run (*p, b, 512);
            const float level = db (peakOf (b, 24000, 48000)) - db (0.5f);
            check (std::abs (level) < 0.05f && allFinite (b),
                   juce::String::formatted ("Oversampling %s: Pegel bei 1 kHz unverändert (Abweichung %.3f dB)", osName[os], (double) level));

            auto hi = sine (2, 48000, 48000.0, 15000.0, 0.5f);
            run (*p, hi, 512);
            float rms = 0.0f;
            for (int i = 24000; i < 48000; ++i) rms += hi.getSample (0, i) * hi.getSample (0, i);
            const float hiLevel = db (std::sqrt (rms / 24000.0f) * std::sqrt (2.0f)) - db (0.5f);
            check (std::abs (hiLevel) < 0.3f,
                   juce::String::formatted ("Oversampling %s: Pegel bei 15 kHz (Abweichung %.3f dB)", osName[os], (double) hiLevel));
        }
    }

    void testMix()
    {
        auto p = make (48000.0, 512);
        setParam (*p, Vca1Processor::idThreshold, -20.0f);
        setParam (*p, Vca1Processor::idRatio, 5.0f);
        setParam (*p, Vca1Processor::idMakeup, 10.0f);
        setParam (*p, Vca1Processor::idMix, 0.0f);
        const auto ref = sine (2, 48000, 48000.0, 1000.0, 0.5f);
        auto b = ref;
        run (*p, b, 512);
        check (maxDiff (b, ref, 4800, 48000) < 1.0e-6f, "Mix 0 % (dry): Ausgang gleich Eingang, obwohl geregelt wird");
    }

    void testStereoLink()
    {
        auto p = make (48000.0, 512);
        setParam (*p, Vca1Processor::idThreshold, -10.0f);
        setParam (*p, Vca1Processor::idRatio, 3.0f);
        setParam (*p, Vca1Processor::idRelease, 5.0f);
        // links laut, rechts leise: beide Kanäle müssen um denselben Betrag geregelt werden
        juce::AudioBuffer<float> b (2, 96000);
        const auto loud = sine (1, 96000, 48000.0, 1000.0, 0.8f);
        const auto quiet = sine (1, 96000, 48000.0, 1000.0, 0.08f);
        b.copyFrom (0, 0, loud, 0, 0, 96000);
        b.copyFrom (1, 0, quiet, 0, 0, 96000);
        run (*p, b, 512);
        const float gl = db (b.getMagnitude (0, 72000, 24000)) - db (0.8f);
        const float gr = db (b.getMagnitude (1, 72000, 24000)) - db (0.08f);
        check (std::abs (gl - gr) < 0.05f && gl < -3.0f,
               juce::String::formatted ("Stereo-Kopplung: links %.2f dB, rechts %.2f dB (Stereobild bleibt stehen)", (double) gl, (double) gr));
    }

    void testAutoFade()
    {
        auto p = make (48000.0, 512);
        setParam (*p, Vca1Processor::idCompIn, 0.0f);       // nur die Blende messen, nicht die Regelung
        setParam (*p, Vca1Processor::idFadeRate, 1.0f);
        setParam (*p, Vca1Processor::idAutoFade, 1.0f);
        auto b = sine (2, 96000, 48000.0, 1000.0, 0.5f);
        run (*p, b, 512);
        check (peakOf (b, 50000, 96000) == 0.0f, "Auto Fade: nach 1 s vollständig stumm");
        // monoton fallend (keine Sprünge): Spitzen je 10-ms-Fenster dürfen nicht ansteigen
        bool monotone = true;
        float last = 1.0f;
        for (int w = 0; w + 480 <= 48000; w += 480)
        {
            const float pk = b.getMagnitude (0, w, 480);
            if (pk > last + 1.0e-4f) monotone = false;
            last = pk;
        }
        check (monotone, "Auto Fade: Pegel fällt gleichmäßig ohne Sprung");

        setParam (*p, Vca1Processor::idAutoFade, 0.0f);
        const auto ref = sine (2, 96000, 48000.0, 1000.0, 0.5f);
        auto c = ref;
        run (*p, c, 512);
        check (maxDiff (c, ref, 60000, 96000) == 0.0f, "Auto Fade: nach dem Einblenden wieder bitgenau voller Pegel");
    }

    void testMono()
    {
        auto p = make (48000.0, 512, 1);
        setParam (*p, Vca1Processor::idThreshold, -2.0f);
        setParam (*p, Vca1Processor::idRatio, 3.0f);
        setParam (*p, Vca1Processor::idAttack, 2.0f);
        setParam (*p, Vca1Processor::idRelease, 5.0f);
        auto b = sine (1, 144000, 48000.0, 1000.0, amp (-8.0f));
        run (*p, b, 512);
        const float gr = -8.0f - db (peakOf (b, 120000, 144000));
        check (std::abs (gr - 9.0f) < 0.5f && allFinite (b), juce::String::formatted ("Mono-Betrieb: Regelung %.2f dB (soll 9.00)", (double) gr));
    }

    void testExternalSidechain()
    {
        Vca1Processor p;
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        const bool ok = p.setBusesLayout (layout);
        p.setRateAndBufferSizeDetails (48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        setParam (p, Vca1Processor::idThreshold, -2.0f);
        setParam (p, Vca1Processor::idRatio, 3.0f);
        setParam (p, Vca1Processor::idAttack, 2.0f);
        setParam (p, Vca1Processor::idRelease, 5.0f);
        setParam (p, Vca1Processor::idExtSc, 1.0f);

        // Hauptsignal leise (-40 dBFS), Sidechain laut (-8 dBFS): geregelt wird nach dem Sidechain
        juce::AudioBuffer<float> b (4, 144000);
        const auto quiet = sine (1, 144000, 48000.0, 1000.0, amp (-40.0f));
        const auto loud = sine (1, 144000, 48000.0, 300.0, amp (-8.0f));
        for (int ch = 0; ch < 2; ++ch) b.copyFrom (ch, 0, quiet, 0, 0, 144000);
        for (int ch = 2; ch < 4; ++ch) b.copyFrom (ch, 0, loud, 0, 0, 144000);
        run (p, b, 512);
        const float gr = -40.0f - db (b.getMagnitude (0, 120000, 24000));
        check (ok && std::abs (gr - 9.0f) < 0.5f,
               juce::String::formatted ("Externer Sidechain: leises Signal wird um %.2f dB geregelt (soll 9.00)", (double) gr));
    }

    void testSidechainHpf()
    {
        // 40-Hz-Ton, Hochpass bei 185 Hz: die Regelung muss deutlich schwächer ausfallen als ohne Filter
        float grWith = 0.0f, grWithout = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            auto p = make (48000.0, 512);
            setParam (*p, Vca1Processor::idThreshold, -2.0f);
            setParam (*p, Vca1Processor::idRatio, 3.0f);
            setParam (*p, Vca1Processor::idRelease, 5.0f);
            setParam (*p, Vca1Processor::idScHpf, k == 0 ? 0.0f : 185.0f);
            auto b = sine (2, 144000, 48000.0, 40.0, amp (-8.0f));
            run (*p, b, 512);
            (k == 0 ? grWithout : grWith) = -8.0f - db (peakOf (b, 96000, 144000));
        }
        check (grWithout > 8.0f && grWith < 0.5f,
               juce::String::formatted ("S/C HPF 185 Hz: 40-Hz-Ton regelt %.2f dB statt %.2f dB ohne Filter", (double) grWith, (double) grWithout));
    }

    void testStateRoundTrip()
    {
        Vca1Processor a;
        setParam (a, Vca1Processor::idThreshold, -7.5f);
        setParam (a, Vca1Processor::idMakeup, 3.3f);
        setParam (a, Vca1Processor::idAttack, 5.0f);
        setParam (a, Vca1Processor::idRelease, 2.0f);
        setParam (a, Vca1Processor::idRatio, 6.0f);
        setParam (a, Vca1Processor::idScHpf, 120.0f);
        setParam (a, Vca1Processor::idMix, 42.0f);
        setParam (a, Vca1Processor::idOversampling, 2.0f);
        setParam (a, Vca1Processor::idExtSc, 1.0f);
        setParam (a, Vca1Processor::idFadeRate, 17.0f);
        juce::MemoryBlock state;
        a.getStateInformation (state);

        Vca1Processor b;
        b.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* param : a.getParameters())
        {
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param);
            if (withId == nullptr) continue;
            if (std::abs (param->getValue() - b.apvts.getParameter (withId->paramID)->getValue()) > 1.0e-6f)
                same = false;
        }
        check (same, "Zustand speichern und laden: alle Parameter identisch");

        // Beschädigte oder fremde Daten dürfen nichts verändern und nicht abstürzen
        const char garbage[] = "\x01\x02 das ist kein gueltiger Zustand <xml";
        b.setStateInformation (garbage, (int) sizeof (garbage));
        b.setStateInformation (nullptr, 0);
        check (std::abs (*b.apvts.getRawParameterValue (Vca1Processor::idMix) - 42.0f) < 1.0e-4f,
               "Beschädigte Zustandsdaten werden ignoriert");

        // Host meldet dasselbe Programm erneut: eigene Einstellungen bleiben erhalten
        b.setCurrentProgram (b.getCurrentProgram());
        check (std::abs (*b.apvts.getRawParameterValue (Vca1Processor::idMix) - 42.0f) < 1.0e-4f,
               "Erneute Programm-Meldung des Hosts überschreibt keine Einstellungen");
    }

    void testParameterSweepWhileRunning()
    {
        // Alle Parameter während der Verarbeitung quer durch den Wertebereich fahren, lautes Signal, +20 dB Makeup
        juce::Random rng (1234);
        auto p = make (48000.0, 256);
        bool finite = true;
        float peak = 0.0f;
        for (int block = 0; block < 2000; ++block)
        {
            for (auto* param : p->getParameters())
                if (rng.nextFloat() < 0.2f)
                    param->setValueNotifyingHost (rng.nextFloat());
            juce::AudioBuffer<float> b (2, 256);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    b.setSample (ch, i, rng.nextFloat() * 2.0f - 1.0f);
            juce::MidiBuffer midi;
            p->processBlock (b, midi);
            finite = finite && allFinite (b);
            peak = juce::jmax (peak, peakOf (b, 0, 256));
        }
        check (finite && peak < 20.0f,
               juce::String::formatted ("Zufällige Parameterwechsel im Betrieb (2000 Blöcke): Ausgang gültig, Spitze %.1f dBFS", (double) db (peak)));
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    testSilence();
    testBypassExact();
    testBelowThreshold();
    testStaticCurve();
    testAttackRelease();
    testBlockSizeIndependence();
    testInvalidInput();
    testOversamplingLevelAndLatency();
    testMix();
    testStereoLink();
    testAutoFade();
    testMono();
    testExternalSidechain();
    testSidechainHpf();
    testStateRoundTrip();
    testParameterSweepWhileRunning();

    std::printf ("\n%d Pruefungen, %d fehlgeschlagen\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
