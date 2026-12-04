// Lädt das gebaute VST3 wie eine DAW und prüft Grundfunktionen.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf("Pfad zum .vst3 fehlt\n"); return 2; }
    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> found;
    fmt.findAllTypesForFile(found, argv[1]);
    if (found.isEmpty()) { std::printf("FEHLER: kein Plugin gefunden\n"); return 1; }
    auto& d = *found[0];
    std::printf("Gefunden: %s | %s | Instrument=%d | Ein %d / Aus %d\n", d.name.toRawUTF8(), d.manufacturerName.toRawUTF8(), (int) d.isInstrument, d.numInputChannels, d.numOutputChannels);
    juce::String err;
    auto inst = fmt.createInstanceFromDescription(d, 48000, 512, err);
    if (!inst) { std::printf("FEHLER beim Laden: %s\n", err.toRawUTF8()); return 1; }
    inst->setPlayConfigDetails(0, 2, 48000, 512);
    inst->prepareToPlay(48000, 512);
    std::printf("Parameter: %d, Programme: %d, Latenz: %d\n", (int) inst->getParameters().size(), inst->getNumPrograms(), inst->getLatencySamples());
    int fails = 0;
    for (int prog = 0; prog < inst->getNumPrograms(); ++prog) {
        inst->setCurrentProgram(prog);
        juce::AudioBuffer<float> buf(2, 512); double sum = 0, best = 0; long c = 0; bool fin = true;
        for (int b = 0; b < 150; ++b) {
            juce::MidiBuffer m;
            if (b == 0) { m.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8) 100), 3); m.addEvent(juce::MidiMessage::noteOn(1, 55, (juce::uint8) 100), 3); }
            if (b == 120) { m.addEvent(juce::MidiMessage::noteOff(1, 48), 0); m.addEvent(juce::MidiMessage::noteOff(1, 55), 0); }
            buf.clear(); inst->processBlock(buf, m);
            double bs = 0;
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i) { float x = buf.getSample(ch, i); if (!std::isfinite(x) || std::abs(x) > 1.01f) fin = false; bs += x * x; }
            sum += bs; c += 1024; if (b % 8 == 7) { best = std::max(best, sum / c); sum = 0; c = 0; }   // lautestes 85-ms-Fenster
        }
        const double db = 10 * std::log10(best + 1e-30);
        const bool ok = fin && db > -60;
        fails += !ok;
        std::printf("  Programm %2d %-15s %7.2f dB %s\n", prog + 1, inst->getProgramName(prog).toRawUTF8(), db, ok ? "ok" : "FEHLER");
    }
    // Automation: Parameter vom Host setzen und als Text lesen
    auto params = inst->getParameters();
    for (auto* p : params) if (p->getName(64).contains("Cutoff")) { p->setValueNotifyingHost(.5f); std::printf("Cutoff bei 0.5: %s\n", p->getCurrentValueAsText().toRawUTF8()); }
    juce::MemoryBlock st; inst->getStateInformation(st);
    inst->setCurrentProgram(0); inst->setStateInformation(st.getData(), (int) st.getSize());
    for (auto* p : params) if (p->getName(64).contains("Cutoff")) std::printf("Cutoff nach State-Restore: %s\n", p->getCurrentValueAsText().toRawUTF8());
    std::printf("State-Größe: %d Bytes\n", (int) st.getSize());
    { // wie pluginval „Plugin state restoration“: Zufallswerte setzen, speichern, verstellen, laden, vergleichen
        juce::Random r(42); int bad = 0; std::vector<float> orig;
        for (auto* p : params) { p->setValue(r.nextFloat()); }
        for (auto* p : params) { float v = p->getValue(); const int n = p->getNumSteps();
            if (p->isDiscrete() && n > 1 && n < 1000) v = std::round(v * (n - 1)) / (float) (n - 1);   // so speichert das Plugin stufige Werte
            orig.push_back(v); }
        juce::MemoryBlock s2; inst->getStateInformation(s2);
        for (auto* p : params) p->setValue(r.nextFloat());
        inst->setStateInformation(s2.getData(), (int) s2.getSize());
        for (size_t i = 0; i < params.size(); ++i) {
            auto* p = params[(int) i];
            if (!p->isAutomatable() || p->getName(64).startsWith("MIDI CC")) continue;
            if (std::abs(p->getValue() - orig[i]) > .1f) { ++bad; if (bad <= 5) std::printf("  nicht wiederhergestellt: %s (%.3f statt %.3f, Stufen %d)\n", p->getName(64).toRawUTF8(), p->getValue(), orig[i], p->getNumSteps()); }
        }
        std::printf("State-Wiederherstellung (pluginval-Methode): %d Fehler\n", bad); fails += bad;
    }
    inst->releaseResources();
    inst.reset();
    std::printf(fails ? "ERGEBNIS: %d Fehler\n" : "ERGEBNIS: alles ok\n", fails);
    return fails ? 1 : 0;
}
