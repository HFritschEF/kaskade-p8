#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine.h"
#include "Params.h"
#include <atomic>
#include <array>

class KaskadeProcessor : public juce::AudioProcessor {
public:
    KaskadeProcessor();
    ~KaskadeProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Kaskade P8"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return kaskade::numPresets(); }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Für die Oberfläche
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    juce::RangedAudioParameter* param(int index) const { return paramPtr[(size_t) index]; }
    double engineValue(int index) const;                 // physikalischer Wert (z. B. Hz)
    void setEngineValue(int index, double v);           // aus der Oberfläche, mit Host-Benachrichtigung
    void storeUserSlot();
    void restoreFactorySlot();
    bool hasUserSlot(int i) const;
    void programValues(int i, double* out) const;
    void requestPanic() { panicRequest = true; }
    std::atomic<float> uiBend { 0 }, uiMod { 0 };      // von den Rädern in der Oberfläche
    std::atomic<float> shownBend { 0 }, shownMod { 0 }; // was die Räder anzeigen (inkl. MIDI vom Host)
    std::atomic<bool> uiBendActive { false }, uiModActive { false };
    std::atomic<int> currentProgram { 0 };
    std::atomic<bool> edited { false };
    double getEngineSampleRate() const { return sr; }
    std::atomic<double> hostBpm { 0 };
    // Oszilloskop: Ringpuffer der Ausgabe
    static constexpr int SCOPE = 4096;
    std::array<float, SCOPE> scope {};
    std::atomic<int> scopePos { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    void applyValues(const double* vals, bool includeGlobals);
    juce::File slotFile() const;
    juce::ValueTree loadSlots() const { return slots; }
    void saveSlots();
    juce::ValueTree slots { "Slots" };

    kaskade::Engine engine;
    std::array<juce::RangedAudioParameter*, kaskade::NUM_PARAMS> paramPtr {};
    std::array<double, kaskade::NUM_PARAMS> applied {};
    double sr = 48000;
    std::atomic<bool> panicRequest { false };
    float lastBend = 0, lastMod = 0;
    bool loadingProgram = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaskadeProcessor)
};
