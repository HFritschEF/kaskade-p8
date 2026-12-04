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
    if (auto xml = juce::XmlDocument::parse(slotFile())) { auto t = juce::ValueTree::fromXml(*xml); if (t.isValid()) slots = t; }
}

void KaskadeProcessor::programValues(int index, double* vals) const {
    presetValues(index, vals);
    auto slot = slots.getChildWithProperty("index", index);
    if (slot.isValid())
        for (auto& d : params()) if (slot.hasProperty(d.id)) vals[d.index] = (double) slot[d.id];
}
void KaskadeProcessor::saveSlots() {
    slotFile().getParentDirectory().createDirectory();
    if (auto xml = slots.createXml()) xml->writeTo(slotFile());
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

void KaskadeProcessor::applyValues(const double* vals, bool includeGlobals) {
    for (auto& d : params())
        if (includeGlobals || !isGlobal(d.index)) setEngineValue(d.index, vals[d.index]);
}

void KaskadeProcessor::prepareToPlay(double sampleRate, int) {
    sr = sampleRate;
    engine.setSampleRate(sampleRate);
    double vals[NUM_PARAMS];
    for (int i = 0; i < NUM_PARAMS; ++i) vals[i] = applied[(size_t) i] = engineValue(i);
    engine.setAll(vals);
    keyboardState.reset();
}

void KaskadeProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (panicRequest.exchange(false)) { engine.panic(); keyboardState.allNotesOff(0); }

    for (int i = 0; i < NUM_PARAMS; ++i) {
        const double v = engineValue(i);
        if (v != applied[(size_t) i]) { applied[(size_t) i] = v; engine.set(i, v); }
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
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);

    int sp = scopePos.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) { scope[(size_t) sp] = L[i]; sp = (sp + 1) & (SCOPE - 1); }
    scopePos.store(sp, std::memory_order_release);
}

void KaskadeProcessor::setCurrentProgram(int index) {
    index = juce::jlimit(0, getNumPrograms() - 1, index);
    currentProgram = index;
    double vals[NUM_PARAMS];
    programValues(index, vals);
    applyValues(vals, false);
}

const juce::String KaskadeProcessor::getProgramName(int index) {
    if (!juce::isPositiveAndBelow(index, getNumPrograms())) return {};
    int c = 0; const auto& pr = presetAt(index, &c);
    return juce::String(library()[(size_t) c].name) + ": " + pr.name;
}

juce::File KaskadeProcessor::slotFile() const {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Kontakte").getChildFile("Kaskade P8").getChildFile("UserSlots.xml");
}
bool KaskadeProcessor::hasUserSlot(int i) const { return slots.getChildWithProperty("index", i).isValid(); }

void KaskadeProcessor::storeUserSlot() {
    auto old = slots.getChildWithProperty("index", currentProgram.load());
    if (old.isValid()) slots.removeChild(old, nullptr);
    juce::ValueTree s("Slot"); s.setProperty("index", currentProgram.load(), nullptr);
    for (auto& d : params()) if (!isGlobal(d.index)) s.setProperty(d.id, engineValue(d.index), nullptr);
    slots.appendChild(s, nullptr);
    saveSlots();
}
void KaskadeProcessor::restoreFactorySlot() {
    auto old = slots.getChildWithProperty("index", currentProgram.load());
    if (old.isValid()) { slots.removeChild(old, nullptr); saveSlots(); }
    setCurrentProgram(currentProgram.load());
}

void KaskadeProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentProgram.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}
void KaskadeProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            currentProgram = (int) tree.getProperty("program", 0);
            apvts.replaceState(tree);
        }
}

juce::AudioProcessorEditor* KaskadeProcessor::createEditor() { return new KaskadeEditor(*this); }

#ifndef KASKADE_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KaskadeProcessor(); }
#endif
