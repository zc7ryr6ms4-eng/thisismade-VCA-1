#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

/** thisismade VCA-1 – Stereo-Bus-Kompressor im VCA-Stil. */
class Vca1Processor : public juce::AudioProcessor
{
public:
    Vca1Processor();
    ~Vca1Processor() override = default;

    // Parameter-IDs
    static constexpr const char* idThreshold = "threshold";
    static constexpr const char* idMakeup = "makeup";
    static constexpr const char* idAttack = "attack";
    static constexpr const char* idRelease = "release";
    static constexpr const char* idRatio = "ratio";
    static constexpr const char* idScHpf = "scHpf";
    static constexpr const char* idMix = "mix";
    static constexpr const char* idOversampling = "oversampling";
    static constexpr const char* idExtSc = "extSc";
    static constexpr const char* idCompIn = "compIn";
    static constexpr const char* idAutoFade = "autoFade";
    static constexpr const char* idFadeRate = "fadeRate";

    /** 0 dB am Threshold-Regler entspricht diesem Pegel in dBFS. */
    static constexpr float referenceLevelDb = -18.0f;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "thisismade VCA-1"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    /** Laedt ein Werkspreset, auch wenn es schon gewaehlt ist (setzt Aenderungen zurueck). */
    void loadPreset (int index);
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** A/B-Vergleich: 0 = A, 1 = B. */
    void switchAB (int slot);
    int getActiveSlot() const { return activeSlot; }

    /** Aktuelle Gain Reduction in dB (positiv), für die Anzeige. */
    float getGainReductionDb() const { return meterGr.load (std::memory_order_relaxed); }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateOversampling (int index);

    std::atomic<float>* pThreshold = nullptr;
    std::atomic<float>* pMakeup = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pRatio = nullptr;
    std::atomic<float>* pScHpf = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOversampling = nullptr;
    std::atomic<float>* pExtSc = nullptr;
    std::atomic<float>* pCompIn = nullptr;
    std::atomic<float>* pAutoFade = nullptr;
    std::atomic<float>* pFadeRate = nullptr;

    double baseSampleRate = 44100.0;
    int maxBlock = 512;
    int activeOs = -1;

    // Index 0 = 2x, 1 = 4x; je ein Satz für Signal und Sidechain (gleiche Laufzeit)
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> osMain, osSide;
    // Sidechain-Hochpass je Oversampling-Stufe (off, 2x, 4x)
    std::array<juce::dsp::StateVariableTPTFilter<float>, 3> scFilter;

    juce::AudioBuffer<float> scBuffer;
    juce::SmoothedValue<float> makeupSm, mixSm;

    float envFast = 0.0f;   // Gain Reduction in dB
    float envSlow = 0.0f;   // langsame Stufe für Auto-Release
    float fadePos = 1.0f;   // 1 = offen, 0 = ausgeblendet

    std::atomic<float> meterGr { 0.0f };

    int currentProgram = 0;
    int activeSlot = 0;
    std::array<juce::ValueTree, 2> slots;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Vca1Processor)
};
