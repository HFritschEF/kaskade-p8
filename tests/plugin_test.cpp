// Offline-Test des Plugins ohne Host: Presets spielen, Zustand speichern/laden, Oberfläche als PNG rendern.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static double renderRms(KaskadeProcessor& p, std::vector<int> notes, double secs, int block = 512) {
    const double sr = p.getSampleRate();
    juce::AudioBuffer<float> buf(2, block);
    double sum = 0; long cnt = 0; bool finite = true; float peak = 0;
    const int blocks = (int) (secs * sr / block);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer midi;
        if (b == 0) for (int n : notes) midi.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) 110), 17);
        if (b == blocks - 1) for (int n : notes) midi.addEvent(juce::MidiMessage::noteOff(1, n), 0);
        buf.clear();
        p.processBlock(buf, midi);
        for (int i = 0; i < block; ++i) { float x = buf.getSample(0, i); if (!std::isfinite(x)) finite = false; peak = std::max(peak, std::abs(x)); if (b * block > sr * .5) { sum += x * x; ++cnt; } }
        for (int i = 0; i < block; ++i) if (!std::isfinite(buf.getSample(1, i))) finite = false;
    }
    if (!finite) std::printf("  !! nicht endliche Werte\n");
    return 10 * std::log10(sum / std::max(1L, cnt) + 1e-30);
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String outDir = argc > 1 ? argv[1] : "/tmp";
    KaskadeProcessor p;
    p.setPlayConfigDetails(0, 2, 48000, 512);
    p.prepareToPlay(48000, 512);
    std::printf("Parameter: %d, Programme: %d\n", (int) p.getParameters().size(), p.getNumPrograms());
    for (int i = 0; i < p.getNumPrograms(); ++i) {
        p.setCurrentProgram(i);
        const bool mono = p.engineValue(kaskade::mode) > 0;
        const double db = renderRms(p, mono ? std::vector<int>{ 48 } : std::vector<int>{ 48, 52, 55, 59 }, 1.5);
        std::printf("Preset %2d %-15s %7.2f dB\n", i + 1, p.getProgramName(i).toRawUTF8(), db);
    }
    // Zustand: speichern -> ändern -> laden
    p.setCurrentProgram(4);
    p.setEngineValue(kaskade::cut, 777.0);
    juce::MemoryBlock state; p.getStateInformation(state);
    p.setCurrentProgram(0);
    p.setStateInformation(state.getData(), (int) state.getSize());
    std::printf("State: Programm %d, Cutoff %.1f Hz (erwartet 5 / 777.0)\n", p.getCurrentProgram() + 1, p.engineValue(kaskade::cut));
    std::printf("Textanzeige Cutoff: %s, Wave: %s\n", p.param(kaskade::cut)->getCurrentValueAsText().toRawUTF8(), p.param(kaskade::o1wave)->getCurrentValueAsText().toRawUTF8());
    // Samplerate-Wechsel und kleine Blöcke
    p.prepareToPlay(96000, 64); p.setPlayConfigDetails(0, 2, 96000, 64);
    std::printf("96 kHz / 64er Blöcke: %.2f dB\n", renderRms(p, { 60, 64, 67 }, 1.0, 64));
    p.prepareToPlay(44100, 1024); p.setPlayConfigDetails(0, 2, 44100, 1024);
    std::printf("44.1 kHz / 1024er Blöcke: %.2f dB\n", renderRms(p, { 60, 64, 67 }, 1.0, 1024));

    // Oberfläche rendern
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    p.setCurrentProgram(3);
    for (int i = 0; i < 12; ++i) { juce::AudioBuffer<float> b(2, 1024); juce::MidiBuffer m; if (i == 0) { m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0); m.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8) 100), 0); } p.processBlock(b, m); }
    auto* ke = dynamic_cast<KaskadeEditor*>(ed.get());
    ke->getContent().tick();
    for (float sc : { 1.0f, 1.5f }) {
        ed->setSize((int) (kaskade::layout::W * sc), (int) (kaskade::layout::H * sc));
        juce::Image im(juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        { juce::Graphics g(im); ed->paintEntireComponent(g, true); }
        juce::File f(outDir + "/editor_" + juce::String(sc, 1) + ".png"); f.deleteFile();
        juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(im, os);
        std::printf("Editor gerendert: %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), ed->getWidth(), ed->getHeight());
    }
    ed.reset();
    return 0;
}
