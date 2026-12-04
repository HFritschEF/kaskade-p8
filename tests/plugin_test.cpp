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
    for (size_t i = 0; i < kaskade::params().size(); ++i) if (kaskade::params()[i].index != (int) i) { std::printf("FEHLER: Parameter-Reihenfolge bei %s\n", kaskade::params()[i].id); return 1; }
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
    // Multi-Modus: Stimmen getrennt bearbeiten, Preset in eine Stimme laden, reihum spielen, Zustand
    {
        auto blocks = [&](int n, std::vector<int> on = {}) {
            for (int i = 0; i < n; ++i) { juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer m;
                if (i == 0) for (int k : on) m.addEvent(juce::MidiMessage::noteOn(1, k, (juce::uint8) 100), 0);
                p.processBlock(b, m); }
        };
        int fails = 0; auto check = [&](bool ok, const char* what) { std::printf("  %s %s\n", ok ? "ok  " : "FEHLER", what); if (!ok) ++fails; };
        std::printf("Multi-Modus:\n");
        p.setCurrentProgram(0); blocks(2);
        const double orig = p.engineValue(kaskade::cut);
        p.setEditTarget(0); blocks(1);
        check((int) p.engineValue(kaskade::mode) == 3, "Stimme waehlen schaltet auf Multi");
        p.setEngineValue(kaskade::cut, 300); blocks(1);
        p.setEditTarget(2); blocks(1);
        check(std::abs(p.engineValue(kaskade::cut) - orig) < 1, "Stimme 3 hat noch den Preset-Cutoff");
        p.setEngineValue(kaskade::cut, 5000); blocks(1);
        p.setEditTarget(0); blocks(1);
        check(std::abs(p.engineValue(kaskade::cut) - 300) < 1, "Stimme 1 behaelt 300 Hz");
        p.setEditTarget(2); blocks(1);
        check(std::abs(p.engineValue(kaskade::cut) - 5000) < 2, "Stimme 3 behaelt 5000 Hz");
        int padIdx = 0; for (int i = 0; i < kaskade::numPresets(); ++i) { int c = 0, sl = 0; kaskade::presetAt(i, &c, &sl); if (c == 2 && sl == 0) padIdx = i; }
        p.setEditTarget(3); p.loadEntry(padIdx); blocks(1);
        check(p.layerNames[3] == juce::String(kaskade::presetAt(padIdx).name) && p.progName != p.layerNames[3], "Preset nur in Stimme 4 geladen");
        p.setEditTarget(-1); blocks(1);
        check((int) p.engineValue(kaskade::mode) == 3, "Multi bleibt bei 'All'");
        blocks(6, { 60, 62, 64, 65, 67, 69 });
        std::printf("  Maske: %x  mode %g mvoices %g arp %g\n", p.activeMask.load(), p.engineValue(kaskade::mode), p.engineValue(kaskade::mvoices), p.engineValue(kaskade::arp));
        check(p.activeMask.load() == 0x3f, "6 Noten liegen auf 6 Stimmen");
        juce::MemoryBlock st; p.getStateInformation(st);
        p.setCurrentProgram(20); blocks(1);
        p.setStateInformation(st.getData(), (int) st.getSize()); p.prepareToPlay(48000, 512); blocks(1);
        p.setEditTarget(0); blocks(1); const double c0 = p.engineValue(kaskade::cut);
        p.setEditTarget(2); blocks(1); const double c2 = p.engineValue(kaskade::cut);
        check(std::abs(c0 - 300) < 1 && std::abs(c2 - 5000) < 2 && p.layerNames[3] == juce::String(kaskade::presetAt(padIdx).name), "Zustand speichert alle 6 Stimmen");
        p.storeUser("Test Multi"); const int ue = p.numEntries() - 1;
        p.setEditTarget(-1); p.setCurrentProgram(0); blocks(1); p.loadEntry(ue); blocks(1);
        p.setEditTarget(2); blocks(1);
        check(std::abs(p.engineValue(kaskade::cut) - 5000) < 2 && p.entryName(ue) == "Test Multi", "Eigenes Preset mit Stimmen gespeichert und geladen");
        p.deleteUser(p.numUser() - 1);
        p.setEditTarget(-1); p.setEngineValue(kaskade::mode, 0); blocks(1);
        std::printf("Multi-Modus: %s\n", fails ? "FEHLER" : "alles ok");
        if (fails) return 1;
    }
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
    for (float sc : { 1.0f, 1.5f, 1.01f }) {
        if (sc > 1.f && sc < 1.1f) { ke->getContent().openBrowser(false); sc = 1.f; }
        ed->setSize((int) (kaskade::layout::W * sc), (int) (kaskade::layout::H * sc));
        juce::Image im(juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        { juce::Graphics g(im); ed->paintEntireComponent(g, true); }
        juce::File f(outDir + "/editor_" + juce::String(sc, 1) + (ke->getContent().browserOpen() ? "_browser" : "") + ".png"); f.deleteFile();
        juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(im, os);
        std::printf("Editor gerendert: %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), ed->getWidth(), ed->getHeight());
    }
    ed.reset();
    return 0;
}
