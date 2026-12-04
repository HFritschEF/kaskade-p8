#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace kaskade;

static juce::String fullName(const ParamDef& d) { return juce::String(d.section) + " " + d.name; }

juce::AudioProcessorValueTreeState::ParameterLayout KaskadeProcessor::makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& d : params()) {
        const juce::ParameterID pid { d.id, 1 };
        if (d.kind == Kind::Knob) {
            juce::NormalisableRange<float> range;
            if (d.log) {
                const float lo = (float) d.min, hi = (float) d.max;
                range = juce::NormalisableRange<float>(lo, hi,
                    [](float a, float b, float x) { return a * std::pow(b / a, x); },
                    [](float a, float b, float v) { return std::log(v / a) / std::log(b / a); });
            } else {
                range = juce::NormalisableRange<float>((float) d.min, (float) d.max);
            }
            const ParamDef* dp = &d;
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, fullName(d), range, (float) d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([dp](float v, int) { return juce::String(format(*dp, v)); })));
        } else if (d.kind == Kind::Choice) {
            juce::StringArray opts; for (auto& o : d.opts) opts.add(o);
            double def = d.index == os ? 8.0 : d.def;   // im Plugin: höchste Qualität als Standard
            int di = 0; for (size_t i = 0; i < d.vals.size(); ++i) if (std::abs(d.vals[i] - def) < 1e-6) di = (int) i;
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, fullName(d), opts, di));
        } else {
            // Schalter als zweistufige Auswahl: stellt jeden Normwert exakt wieder her (pluginval „state restoration“)
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, fullName(d), juce::StringArray { "Off", "On" }, d.def > .5 ? 1 : 0));
        }
    }
    return layout;
}

KaskadeProcessor::KaskadeProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "KaskadeP8", makeLayout()) {
    for (auto& d : params()) paramPtr[(size_t) d.index] = apvts.getParameter(d.id);
    applied.fill(std::numeric_limits<double>::quiet_NaN());
    for (auto& L : layers) for (int i = 0; i < NUM_PARAMS; ++i) L[(size_t) i] = engineValue(i);
    progName = juce::String(presetAt(0).name); for (auto& n : layerNames) n = progName;
    // eigene Presets laden
    if (auto xml = juce::XmlDocument::parse(userFile())) {
        auto t = juce::ValueTree::fromXml(*xml);
        for (auto c : t) {
            UserPreset u; u.name = c["name"].toString(); double def[NUM_PARAMS]; defaultValues(def);
            for (auto& d : params()) u.g[(size_t) d.index] = c.getProperty(d.id, def[d.index]);
            for (int l = 0; l < 6; ++l) {
                auto lt = c.getChild(l); u.ly[(size_t) l] = u.g;
                if (lt.isValid()) { for (auto& d : params()) if (lt.hasProperty(d.id)) u.ly[(size_t) l][(size_t) d.index] = lt[d.id]; u.names[(size_t) l] = lt["name"].toString(); }
                if (u.names[(size_t) l].isEmpty()) u.names[(size_t) l] = u.name;
            }
            if (u.name.isNotEmpty()) user.push_back(u);
        }
    }
}

juce::File KaskadeProcessor::userFile() const {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Kontakte").getChildFile("Kaskade P8").getChildFile("UserPresets.xml");
}
void KaskadeProcessor::saveUser() {
    juce::ValueTree t("UserPresets");
    for (auto& u : user) {
        juce::ValueTree c("Preset"); c.setProperty("name", u.name, nullptr);
        for (auto& d : params()) if (Engine::isGlobal(d.index)) c.setProperty(d.id, u.g[(size_t) d.index], nullptr);
        for (int l = 0; l < 6; ++l) {
            juce::ValueTree lt("Voice"); lt.setProperty("name", u.names[(size_t) l], nullptr);
            for (auto& d : params()) if (!Engine::isGlobal(d.index)) lt.setProperty(d.id, u.ly[(size_t) l][(size_t) d.index], nullptr);
            c.appendChild(lt, nullptr);
        }
        t.appendChild(c, nullptr);
    }
    userFile().getParentDirectory().createDirectory();
    if (auto xml = t.createXml()) xml->writeTo(userFile());
}

int KaskadeProcessor::entryCategory(int i) const { if (i < numPresets()) { int c = 0; presetAt(i, &c); return c; } return (int) library().size(); }
int KaskadeProcessor::entrySlot(int i) const { if (i < numPresets()) { int c = 0, sl = 0; presetAt(i, &c, &sl); return sl; } return i - numPresets(); }
juce::String KaskadeProcessor::entryName(int i) const {
    if (i < numPresets()) return presetAt(i).name;
    const int u = i - numPresets(); return juce::isPositiveAndBelow(u, (int) user.size()) ? user[(size_t) u].name : juce::String();
}

// Host-Parameter der Stimmen-Ebene zeigen das Bearbeitungsziel; applied wird mitgezogen, damit der
// Audio-Thread darin keine Änderung sieht (sonst würde die Ansicht in alle Stimmen geschrieben).
void KaskadeProcessor::syncViewLocked() {
    auto& L = layers[(size_t) juce::jmax(0, editTarget.load())];
    for (auto& d : params()) {
        if (Engine::isGlobal(d.index)) continue;
        setEngineValue(d.index, L[(size_t) d.index]);
        applied[(size_t) d.index] = engineValue(d.index);
    }
    layersDirty = true;
}

void KaskadeProcessor::setEditTarget(int t) {
    t = juce::jlimit(-1, NL - 1, t);
    if (t >= 0 && (int) engineValue(mode) != 3) setEngineValue(mode, 3);
    const juce::SpinLock::ScopedLockType l(layerLock);
    editTarget = t;
    syncViewLocked();
}

void KaskadeProcessor::loadLayers(int t, const double* vals) {
    const juce::SpinLock::ScopedLockType l(layerLock);
    for (int k = (t < 0 ? 0 : t); k < (t < 0 ? NL : t + 1); ++k)
        for (auto& d : params()) if (!Engine::isGlobal(d.index)) layers[(size_t) k][(size_t) d.index] = vals[d.index];
    syncViewLocked();
}

bool KaskadeProcessor::pasteLayer() {
    if (!hasClip) return false;
    const Vals c = clip;
    loadLayers(editTarget.load(), c.data());
    edited = true;
    return true;
}

void KaskadeProcessor::applyGlobals(const double* vals) {
    // Patch-Werte für das ganze Instrument (ohne Lautstärke, Qualität, Bend); Multi-Modus bleibt erhalten
    const bool multi = (int) engineValue(mode) == 3; const double mv = engineValue(mvoices);
    for (auto& d : params())
        if (Engine::isGlobal(d.index) && !isGlobal(d.index)) setEngineValue(d.index, vals[d.index]);
    if (multi) { setEngineValue(mode, 3); setEngineValue(mvoices, mv); }
}

void KaskadeProcessor::loadEntry(int i) {
    i = juce::jlimit(0, numEntries() - 1, i);
    currentEntry = i;
    const int t = editTarget.load();
    if (i < numPresets()) {
        double v[NUM_PARAMS]; presetValues(i, v);
        const juce::String nm = presetAt(i).name;
        if (t < 0) { applyGlobals(v); loadLayers(-1, v); progName = nm; for (auto& n : layerNames) n = nm; currentProgram = i; }
        else { loadLayers(t, v); layerNames[t] = nm; }
    } else {
        const auto& u = user[(size_t) (i - numPresets())];
        if (t < 0) {
            for (auto& d : params()) if (Engine::isGlobal(d.index) && !isGlobal(d.index)) setEngineValue(d.index, u.g[(size_t) d.index]);
            {
                const juce::SpinLock::ScopedLockType l(layerLock);
                for (int k = 0; k < NL; ++k) layers[(size_t) k] = u.ly[(size_t) k];
                syncViewLocked();
            }
            progName = u.name; for (int k = 0; k < 6; ++k) layerNames[k] = u.names[(size_t) k];
        } else { loadLayers(t, u.ly[0].data()); layerNames[t] = u.name; }
    }
    edited = false;
}

void KaskadeProcessor::storeUser(const juce::String& name) {
    UserPreset u; u.name = name.trim().substring(0, 24); if (u.name.isEmpty()) u.name = "Mein Klang";
    for (int i = 0; i < NUM_PARAMS; ++i) u.g[(size_t) i] = engineValue(i);
    { const juce::SpinLock::ScopedLockType l(layerLock); for (int k = 0; k < NL; ++k) u.ly[(size_t) k] = layers[(size_t) k]; }
    for (int k = 0; k < 6; ++k) u.names[(size_t) k] = layerNames[k];
    int at = -1; for (size_t k = 0; k < user.size(); ++k) if (user[k].name == u.name) at = (int) k;
    if (at >= 0) user[(size_t) at] = u; else { user.push_back(u); at = (int) user.size() - 1; }
    saveUser();
    progName = u.name; currentEntry = numPresets() + at; edited = false;
}
void KaskadeProcessor::deleteUser(int k) {
    if (!juce::isPositiveAndBelow(k, (int) user.size())) return;
    user.erase(user.begin() + k); saveUser();
    if (currentEntry >= numPresets()) currentEntry = 0;
}

bool KaskadeProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

double KaskadeProcessor::engineValue(int i) const {
    const auto& d = params()[(size_t) i];
    auto* p = paramPtr[(size_t) i];
    if (d.kind == Kind::Knob) return p->convertFrom0to1(p->getValue());
    if (d.kind == Kind::Choice) return d.vals[(size_t) juce::jlimit(0, (int) d.vals.size() - 1, juce::roundToInt(p->convertFrom0to1(p->getValue())))];
    return p->getValue() > .5f ? 1.0 : 0.0;
}

void KaskadeProcessor::setEngineValue(int i, double v) {
    const auto& d = params()[(size_t) i];
    auto* p = paramPtr[(size_t) i];
    float norm;
    if (d.kind == Kind::Knob) norm = p->convertTo0to1((float) v);
    else if (d.kind == Kind::Choice) {
        int idx = 0; for (size_t k = 0; k < d.vals.size(); ++k) if (std::abs(d.vals[k] - v) < 1e-6) idx = (int) k;
        norm = p->convertTo0to1((float) idx);
    } else norm = v > .5 ? 1.f : 0.f;
    p->beginChangeGesture(); p->setValueNotifyingHost(norm); p->endChangeGesture();
}

void KaskadeProcessor::prepareToPlay(double sampleRate, int) {
    sr = sampleRate;
    engine.setSampleRate(sampleRate);
    double vals[NUM_PARAMS];
    for (int i = 0; i < NUM_PARAMS; ++i) vals[i] = applied[(size_t) i] = engineValue(i);
    engine.setAll(vals);
    { const juce::SpinLock::ScopedLockType l(layerLock); for (int k = 0; k < NL; ++k) engine.setLayer(k, layers[(size_t) k].data()); }
    layersDirty = false;
    keyboardState.reset();
}

void KaskadeProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (panicRequest.exchange(false)) { engine.panic(); keyboardState.allNotesOff(0); }

    {   // Parameter: global direkt, Stimmen-Ebene ins Bearbeitungsziel (oder alle Stimmen)
        const juce::SpinLock::ScopedTryLockType lock(layerLock);
        if (lock.isLocked()) {
            const int t = editTarget.load();
            for (int i = 0; i < NUM_PARAMS; ++i) {
                const double v = engineValue(i);
                if (v == applied[(size_t) i]) continue;
                applied[(size_t) i] = v;
                if (Engine::isGlobal(i)) { engine.set(i, v); continue; }
                if (t < 0) for (auto& L : layers) L[(size_t) i] = v; else layers[(size_t) t][(size_t) i] = v;
                engine.set(i, v, t);
            }
            if (layersDirty.exchange(false)) for (int k = 0; k < NL; ++k) engine.setLayer(k, layers[(size_t) k].data());
        }
    }
    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    double bpm = 0;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) bpm = *b;
    engine.setHostTempo(bpm); hostBpm = bpm;

    const float b = uiBend.load(), m = uiMod.load();
    if (uiBendActive.load() || b != lastBend) { if (b != lastBend) { engine.setBend(b); shownBend = b; } lastBend = b; }
    if (uiModActive.load() || m != lastMod) { if (m != lastMod) { engine.setMod(m); shownMod = m; } lastMod = m; }

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { engine.render(L + pos, R ? R + pos : nullptr, at - pos); pos = at; }
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) engine.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff(msg.getNoteNumber());
        else if (msg.isPitchWheel()) { const float v = (msg.getPitchWheelValue() - 8192) / 8192.f; engine.setBend(v); shownBend = v; }
        else if (msg.isControllerOfType(1)) { const float v = msg.getControllerValue() / 127.f; engine.setMod(v); shownMod = v; }
        else if (msg.isSustainPedalOn()) engine.setSustain(true);
        else if (msg.isSustainPedalOff()) engine.setSustain(false);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.panic();
    }
    if (pos < n) engine.render(L + pos, R ? R + pos : nullptr, n - pos);
    activeMask = (int) engine.get(mode) == 3 ? engine.activeMask() : 0;
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);

    int sp = scopePos.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) { scope[(size_t) sp] = L[i]; sp = (sp + 1) & (SCOPE - 1); }
    scopePos.store(sp, std::memory_order_release);
}

void KaskadeProcessor::setCurrentProgram(int index) {
    // Host-Programmwechsel lädt immer das ganze Instrument
    index = juce::jlimit(0, getNumPrograms() - 1, index);
    const int t = editTarget.load();
    { const juce::SpinLock::ScopedLockType l(layerLock); editTarget = -1; }
    loadEntry(index);
    if (t >= 0) setEditTarget(t);
}

const juce::String KaskadeProcessor::getProgramName(int index) {
    if (!juce::isPositiveAndBelow(index, getNumPrograms())) return {};
    int c = 0; const auto& pr = presetAt(index, &c);
    return juce::String(library()[(size_t) c].name) + ": " + pr.name;
}

void KaskadeProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentProgram.load(), nullptr);
    state.setProperty("entry", currentEntry, nullptr);
    state.setProperty("target", editTarget.load(), nullptr);
    state.setProperty("progName", progName, nullptr);
    juce::ValueTree ly("Voices");
    {
        const juce::SpinLock::ScopedLockType l(layerLock);
        for (int k = 0; k < NL; ++k) {
            juce::ValueTree v("Voice"); v.setProperty("name", layerNames[k], nullptr);
            for (auto& d : params()) if (!Engine::isGlobal(d.index)) v.setProperty(d.id, layers[(size_t) k][(size_t) d.index], nullptr);
            ly.appendChild(v, nullptr);
        }
    }
    auto old = state.getChildWithName("Voices"); if (old.isValid()) state.removeChild(old, nullptr);
    state.appendChild(ly, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}
void KaskadeProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);
    currentProgram = (int) tree.getProperty("program", 0);
    currentEntry = (int) tree.getProperty("entry", currentProgram.load());
    progName = tree.getProperty("progName", juce::String(presetAt(juce::jlimit(0, numPresets() - 1, currentProgram.load())).name)).toString();
    auto ly = tree.getChildWithName("Voices");
    const int t = ly.isValid() ? juce::jlimit(-1, NL - 1, (int) tree.getProperty("target", -1)) : -1;
    apvts.replaceState(tree);
    const juce::SpinLock::ScopedLockType l(layerLock);
    editTarget = t;
    for (int k = 0; k < NL; ++k) {
        auto& L = layers[(size_t) k];
        for (int i = 0; i < NUM_PARAMS; ++i) L[(size_t) i] = engineValue(i);   // ältere Zustände: alle Stimmen = Ansicht
        auto v = ly.isValid() ? ly.getChild(k) : juce::ValueTree();
        if (v.isValid()) { for (auto& d : params()) if (v.hasProperty(d.id)) L[(size_t) d.index] = v[d.id]; layerNames[k] = v["name"].toString(); }
        else layerNames[k] = progName;
    }
    // Ansicht = gespeicherte Host-Werte (exakt wie gespeichert); nur applied angleichen, Stimmen neu laden
    for (auto& d : params()) if (!Engine::isGlobal(d.index)) applied[(size_t) d.index] = engineValue(d.index);
    layersDirty = true;
}

juce::AudioProcessorEditor* KaskadeProcessor::createEditor() { return new KaskadeEditor(*this); }

#ifndef KASKADE_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KaskadeProcessor(); }
#endif
