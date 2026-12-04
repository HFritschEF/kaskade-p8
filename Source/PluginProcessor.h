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
    void programValues(int i, double* out) const { kaskade::presetValues(i, out); }

    // ---- Multi-Modus: 6 Stimmen-Programme, Bearbeitungsziel ----
    static constexpr int NL = kaskade::Engine::NL;
    int getEditTarget() const { return editTarget.load(); }   // -1 = alle Stimmen
    void setEditTarget(int t);
    void copyLayer() { const juce::SpinLock::ScopedLockType l(layerLock); clip = layers[(size_t) juce::jmax(0, editTarget.load())]; hasClip = true; }
    bool pasteLayer();
    std::atomic<int> activeMask { 0 };

    // ---- Preset-Liste: Werk (0..numPresets-1), dahinter eigene ----
    int numEntries() const { return kaskade::numPresets() + (int) user.size(); }
    int entryCategory(int i) const;                 // Werk: 0..9, eigene: Anzahl Kategorien
    int entrySlot(int i) const;
    juce::String entryName(int i) const;
    void loadEntry(int i);                          // in das aktuelle Bearbeitungsziel
    void storeUser(const juce::String& name);
    void deleteUser(int userIndex);
    int numUser() const { return (int) user.size(); }
    int currentEntry = 0;
    juce::String progName, layerNames[6];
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
    using Vals = std::array<double, kaskade::NUM_PARAMS>;
    void applyGlobals(const double* vals);
    void loadLayers(int t, const double* vals);     // t = -1: alle Stimmen
    void syncViewLocked();                          // Host-Parameter zeigen das Bearbeitungsziel
    juce::File userFile() const;
    void saveUser();
    struct UserPreset { juce::String name; Vals g {}; std::array<Vals, 6> ly {}; std::array<juce::String, 6> names; };
    std::vector<UserPreset> user;
    std::array<Vals, 6> layers {};
    Vals clip {}; bool hasClip = false;
    juce::SpinLock layerLock;
    std::atomic<int> editTarget { -1 };
    std::atomic<bool> layersDirty { true };

    kaskade::Engine engine;
    std::array<juce::RangedAudioParameter*, kaskade::NUM_PARAMS> paramPtr {};
    std::array<double, kaskade::NUM_PARAMS> applied {};
    double sr = 48000;
    std::atomic<bool> panicRequest { false };
    float lastBend = 0, lastMod = 0;
    bool loadingProgram = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaskadeProcessor)
};
