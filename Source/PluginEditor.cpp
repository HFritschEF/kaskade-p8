#include "PluginEditor.h"
#include "BinaryData.h"

using namespace kaskade;
using namespace kaskade::ui;
namespace LY = kaskade::layout;

// ---------------------------------------------------------------- Assets
static juce::Image img(const void* d, int n) { return juce::ImageCache::getFromMemory(d, n); }
#define IMG(x) img(BinaryData::x, BinaryData::x##Size)

Assets& Assets::get() { static Assets a; return a; }
Assets::Assets() {
    panel = IMG(panel_sq_jpg); led = IMG(led_on_png); lcdGlass = IMG(lcd_glass_png);
    ridges = IMG(wheel_ridges_png); wheelShade = IMG(wheel_shade_png);
    knobRot[0] = IMG(knob_L_rot_png); knobLight[0] = IMG(knob_L_light_png);
    knobRot[1] = IMG(knob_M_rot_png); knobLight[1] = IMG(knob_M_light_png);
    knobRot[2] = IMG(knob_S_rot_png); knobLight[2] = IMG(knob_S_light_png);
    knobRot[3] = IMG(knob_X_rot_png); knobLight[3] = IMG(knob_X_light_png);
    white = IMG(key_white_png); whiteDn = IMG(key_white_dn_png); black = IMG(key_black_png); blackDn = IMG(key_black_dn_png);
    btn[BPreset] = IMG(btn_preset_png); btnDn[BPreset] = IMG(btn_preset_dn_png);
    btn[BSel] = IMG(btn_sel_png); btnDn[BSel] = IMG(btn_sel_dn_png);
    btn[BTog] = IMG(btn_tog_png); btnDn[BTog] = IMG(btn_tog_dn_png);
    btn[BWide] = IMG(btn_wide_png); btnDn[BWide] = IMG(btn_wide_dn_png);
    btn[BOct] = IMG(btn_oct_png); btnDn[BOct] = IMG(btn_oct_dn_png);
    btn[BTop] = IMG(btn_top_png); btnDn[BTop] = IMG(btn_top_dn_png);
    btn[BTgt] = IMG(btn_tgt_png); btnDn[BTgt] = IMG(btn_tgt_dn_png);
    btn[BSmall] = IMG(btn_small_png); btnDn[BSmall] = IMG(btn_small_dn_png);
    label = juce::Typeface::createSystemTypefaceFor(BinaryData::RobotoCondensedSemiBold_ttf, BinaryData::RobotoCondensedSemiBold_ttfSize);
    mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProRegular_ttf, BinaryData::AnonymousProRegular_ttfSize);
}

static juce::Font labelFont(float h) { return juce::Font(juce::FontOptions(Assets::get().label).withHeight(h)); }
static juce::Font monoFont(float h) { return juce::Font(juce::FontOptions(Assets::get().mono).withHeight(h)); }
static void drawLed(juce::Graphics& g, float cx, float cy, float size = 32) {
    g.drawImage(Assets::get().led, juce::Rectangle<float>(cx - size / 2, cy - size / 2, size, size));
}

// ---------------------------------------------------------------- Knopf
void KnobLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int, float pos, float a0, float a1, juce::Slider& s) {
    auto& A = Assets::get();
    const int si = (int) s.getProperties()["size"];
    const float D = (float) w, ang = a0 + pos * (a1 - a0);
    const auto& rot = A.knobRot[si];
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImageTransformed(rot, juce::AffineTransform::scale(D / rot.getWidth()).rotated(ang, D / 2, D / 2).translated((float) x, (float) y));
    g.drawImage(A.knobLight[si], juce::Rectangle<float>((float) x, (float) y, D, D));
}

// ---------------------------------------------------------------- Taster
void PadButton::paintButton(juce::Graphics& g, bool, bool down) {
    auto& A = Assets::get();
    down = down || sticky;
    const auto r = getLocalBounds().toFloat();
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(down ? A.btnDn[kind] : A.btn[kind], r);
    if (kind == BTog) { if (led) drawLed(g, r.getCentreX(), r.getCentreY()); }
    if (txt.isNotEmpty()) {
        g.setFont(labelFont(kind == BPreset ? 16.f : kind == BTgt ? 13.f : 15.f));
        auto tr = r.translated(0, down ? 1.f : 0);
        g.setColour(juce::Colours::black.withAlpha(.8f)); g.drawText(txt, tr.translated(0, 1), juce::Justification::centred);
        g.setColour(sticky ? juce::Colour(0xffff8a66) : juce::Colour(down ? 0xffbdb8ae : 0xffd8d3c9)); g.drawText(txt, tr, juce::Justification::centred);
    }
    if (kind == BPreset && led) drawLed(g, r.getRight() - 7, r.getY() + 6, 22);
}

// ---------------------------------------------------------------- LCD
void Lcd::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3463ea), 0, 0, juce::Colour(0xff1c3aab), 0, r.getHeight(), false));
    g.fillRect(r);
    const juce::Colour ink(0xfff2f5ff);
    auto text = [&](const juce::String& s, float y, float hgt, float alpha) {
        g.setFont(monoFont(hgt));
        g.setColour(ink.withAlpha(alpha * .25f)); g.drawText(s, juce::Rectangle<float>(12, y - 1, r.getWidth() - 20, hgt + 4), juce::Justification::centredLeft, true);
        g.setColour(ink.withAlpha(alpha)); g.drawText(s, juce::Rectangle<float>(12, y, r.getWidth() - 20, hgt + 2), juce::Justification::centredLeft, true);
    };
    text(line1, 8, 19, 1.f); text(line2, 32, 13, .8f); text(line3, 50, 22, 1.f);
    // Oszilloskop
    const float sy = 80, sh = 38;
    juce::Path p;
    const int pos = proc.scopePos.load(std::memory_order_acquire);
    const int N = 2048; int start = (pos - N + KaskadeProcessor::SCOPE) & (KaskadeProcessor::SCOPE - 1);
    int s0 = 0;
    for (int i = 1; i < 1024; ++i) {
        const float a = proc.scope[(size_t) ((start + i - 1) & (KaskadeProcessor::SCOPE - 1))], b = proc.scope[(size_t) ((start + i) & (KaskadeProcessor::SCOPE - 1))];
        if (a < 0 && b >= 0) { s0 = i; break; }
    }
    const int M = 900; const float w = r.getWidth() - 24;
    for (int i = 0; i < M; ++i) {
        const float v = proc.scope[(size_t) ((start + s0 + i) & (KaskadeProcessor::SCOPE - 1))];
        const float x = 12 + w * i / (M - 1), y = sy + sh / 2 - juce::jlimit(-1.f, 1.f, v) * sh * .46f;
        if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    g.setColour(ink.withAlpha(.25f)); g.strokePath(p, juce::PathStrokeType(3.f));
    g.setColour(ink.withAlpha(.92f)); g.strokePath(p, juce::PathStrokeType(1.3f));
    text(status, 120, 12, .72f);
    g.drawImage(Assets::get().lcdGlass, r);
}

// ---------------------------------------------------------------- Räder
void Wheel::paint(juce::Graphics& g) {
    auto& A = Assets::get();
    const float w = (float) getWidth(), h = (float) getHeight();
    const float off = -(h * .5f) - (value - .5f) * h * .9f;           // wie in der Web-Version
    const float sc = A.ridges.getWidth() / w;
    g.drawImage(A.ridges, 0, 0, (int) w, (int) h, 0, juce::roundToInt(-off * sc), A.ridges.getWidth(), juce::roundToInt(h * sc));
    const float my = h * .5f - 1.5f + (.5f - value) * h * .9f;
    g.setColour(juce::Colour(0xffe9e4da)); g.fillRoundedRectangle(3, my, w - 6, 3, 1);
    g.drawImage(A.wheelShade, getLocalBounds().toFloat());
}
void Wheel::mouseDown(const juce::MouseEvent& e) { dragging = true; v0 = value; y0 = e.getPosition().y; }
void Wheel::mouseDrag(const juce::MouseEvent& e) {
    value = juce::jlimit(0.f, 1.f, v0 + (y0 - e.getPosition().y) / (getHeight() * .9f));
    onChange(value); repaint();
}
void Wheel::mouseUp(const juce::MouseEvent&) { dragging = false; if (spring) { value = .5f; onChange(value); repaint(); } }

// ---------------------------------------------------------------- Tastatur
static bool isBlack(int n) { const int c = n % 12; return c == 1 || c == 3 || c == 6 || c == 8 || c == 10; }
juce::Rectangle<float> Keys::keyRect(int i, bool& black) const {
    const float ww = LY::keys.w / LY::WHITES, kh = LY::keys.h;
    int wi = 0; for (int k = 0; k < i; ++k) if (!isBlack(LY::LOW_NOTE + k)) ++wi;
    black = isBlack(LY::LOW_NOTE + i);
    if (black) return { wi * ww - ww * .3f, 0, ww * .6f, kh * .61f };
    return { wi * ww, 0, ww, kh };
}
int Keys::noteAt(juce::Point<float> pt) const {
    bool b;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < LY::NUM_KEYS; ++i) {
            auto r = keyRect(i, b);
            if (b == (pass == 0) && r.contains(pt)) return LY::LOW_NOTE + i + octave * 12;
        }
    return -1;
}
void Keys::paint(juce::Graphics& g) {
    auto& A = Assets::get();
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    bool b;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < LY::NUM_KEYS; ++i) {
            auto r = keyRect(i, b);
            if (b != (pass == 1)) continue;
            const int n = LY::LOW_NOTE + i + octave * 12;
            const bool on = n >= 0 && n < 128 && shown[(size_t) n];
            if (b) g.drawImage(on ? A.blackDn : A.black, r.withSize(r.getWidth() + 6, r.getHeight() + 6));
            else g.drawImage(on ? A.whiteDn : A.white, r.reduced(.6f, 0));
        }
}
void Keys::poll() {
    bool changed = false;
    for (int n = 0; n < 128; ++n) { const bool on = state.isNoteOnForChannels(0xffff, n); if (on != shown[(size_t) n]) { shown[(size_t) n] = on; changed = true; } }
    if (changed) repaint();
}
void Keys::mouseDown(const juce::MouseEvent& e) {
    const int n = noteAt(e.position); if (n < 0) return;
    bool b; auto r = keyRect(n - LY::LOW_NOTE - octave * 12, b);
    heldVel = juce::jlimit(.1f, 1.f, .3f + .8f * (e.position.y - r.getY()) / r.getHeight());
    held = n; state.noteOn(1, n, heldVel);
}
void Keys::mouseDrag(const juce::MouseEvent& e) {
    const int n = noteAt(e.position);
    if (n != held) { if (held >= 0) state.noteOff(1, held, 0); held = n; if (n >= 0) state.noteOn(1, n, heldVel); }
}
void Keys::mouseUp(const juce::MouseEvent&) { if (held >= 0) state.noteOff(1, held, 0); held = -1; }

// ---------------------------------------------------------------- Preset-Browser
static const juce::Colour bInk(0xffe8e4dc), bDim(0xff8b867d), bHot(0xffff5a36), bHead(0xff2a4fc9);
Browser::Browser(KaskadeProcessor& p) : proc(p) {
    setWantsKeyboardFocus(true);
    name.setFont(monoFont(18)); name.setInputRestrictions(24);
    name.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0c1d55));
    name.setColour(juce::TextEditor::textColourId, juce::Colours::white);
    name.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff6a8bff));
    name.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::white);
    name.onReturnKey = [this] { store(); };
    name.onEscapeKey = [this] { close(); };
    addChildComponent(name);
}
juce::Array<int> Browser::items() const {
    juce::Array<int> r; for (int i = 0; i < proc.numEntries(); ++i) if (proc.entryCategory(i) == cat) r.add(i); return r;
}
juce::Rectangle<float> Browser::itemRect(int pos) const {
    const int col = pos / 10 - colOffset, row = pos % 10;
    const float x0 = 222, cw = (getWidth() - x0 - 12) / 3.f;
    return { x0 + col * cw, 60.f + row * 42.f, cw - 10, 38 };
}
int Browser::hitItem(juce::Point<float> pt) const {
    const auto it = items();
    for (int k = 0; k < it.size(); ++k) { const auto r = itemRect(k); if (r.getX() >= 200 && r.getRight() <= getWidth() && r.contains(pt)) return k; }
    return -1;
}
void Browser::open(bool storeMode) {
    storing = storeMode;
    cat = storeMode ? (int) library().size() : proc.entryCategory(proc.currentEntry);
    colOffset = 0; hover = -1;
    name.setVisible(storing);
    name.setBounds(saveRect().translated(-330, 0).withWidth(320).toNearestInt());
    setVisible(true); toFront(true);
    if (storing) { const int t = proc.getEditTarget(); name.setText(t < 0 ? proc.progName : proc.layerNames[t], false); name.selectAll(); name.grabKeyboardFocus(); }
    else grabKeyboardFocus();
    repaint();
}
void Browser::close() { storing = false; name.setVisible(false); setVisible(false); }
void Browser::store() {
    proc.storeUser(name.getText());
    if (onMessage) onMessage("Gespeichert", proc.progName);
    storing = false; name.setVisible(false); cat = (int) library().size(); grabKeyboardFocus(); repaint();
}
void Browser::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat();
    g.setColour(juce::Colours::black.withAlpha(.5f)); g.fillRoundedRectangle(r.translated(0, 8).expanded(4), 12);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xf5141518), 0, 0, juce::Colour(0xfa0d0e10), 0, r.getHeight(), false));
    g.fillRoundedRectangle(r, 10);
    g.setColour(juce::Colour(0xff3a3a3c)); g.drawRoundedRectangle(r.reduced(.5f), 10, 1);
    // Kopfzeile
    juce::Path hp; hp.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), 52, 10, 10, true, true, false, false);
    g.setGradientFill(juce::ColourGradient(bHead, 0, 0, juce::Colour(0xff1a3290), 0, 52, false)); g.fillPath(hp);
    const int t = proc.getEditTarget(); const bool multi = (int) proc.engineValue(mode) == 3;
    const juce::String title = storing ? "Speichern als" : "Laden in: " + (t < 0 ? juce::String(multi ? "alle Stimmen" : "Instrument") : "Stimme " + juce::String(t + 1));
    g.setFont(labelFont(20)); g.setColour(juce::Colour(0xfff2f5ff)); g.drawText(title, juce::Rectangle<float>(16, 0, 500, 52), juce::Justification::centredLeft);
    auto hbtn = [&](juce::Rectangle<float> b, const juce::String& s) {
        g.setColour(juce::Colour(0xff0c1d55)); g.fillRoundedRectangle(b, 4);
        g.setColour(juce::Colour(0xff6a8bff)); g.drawRoundedRectangle(b.reduced(.5f), 4, 1);
        g.setColour(juce::Colour(0xfff2f5ff)); g.setFont(labelFont(16)); g.drawText(s, b, juce::Justification::centred);
    };
    hbtn(closeRect(), "Schliessen");
    if (storing) hbtn(saveRect(), "Speichern");
    // Kategorien
    g.setColour(juce::Colour(0xff2c2c2e)); g.fillRect(210.f, 52.f, 1.f, r.getHeight() - 52);
    const int nc = (int) library().size();
    for (int c = 0; c <= nc; ++c) {
        const auto cr = catRect(c);
        const int n = c < nc ? (int) library()[(size_t) c].presets.size() : proc.numUser();
        if (c == cat) { g.setColour(juce::Colour(0xff2a2b30)); g.fillRect(cr); g.setColour(bHot); g.fillRect(cr.withWidth(3)); }
        g.setFont(labelFont(18)); g.setColour(c == cat ? juce::Colours::white : juce::Colour(0xffc9c4ba));
        g.drawText(c < nc ? juce::String(library()[(size_t) c].name) : juce::String("User"), cr.withTrimmedLeft(16), juce::Justification::centredLeft);
        g.setFont(labelFont(14)); g.setColour(bDim); g.drawText(juce::String(n), cr.withTrimmedRight(14), juce::Justification::centredRight);
    }
    // Presets
    const auto it = items();
    if (it.isEmpty()) {
        g.setFont(labelFont(17)); g.setColour(bDim);
        g.drawText(juce::String::fromUTF8("Noch keine eigenen Presets \xe2\x80\x93 \"Store\" speichert den aktuellen Klang hier."), juce::Rectangle<float>(234, 60, 900, 38), juce::Justification::centredLeft);
    }
    g.saveState(); g.reduceClipRegion(juce::Rectangle<int>(212, 53, getWidth() - 212, getHeight() - 53));
    for (int k = 0; k < it.size(); ++k) {
        const auto ir = itemRect(k); const int e = it[k];
        const bool on = e == proc.currentEntry, hv = k == hover;
        if (on) { g.setColour(bHot); g.fillRoundedRectangle(ir, 4); }
        else if (hv) { g.setColour(juce::Colour(0xff1f2024)); g.fillRoundedRectangle(ir, 4); }
        g.setFont(monoFont(14)); g.setColour(on ? juce::Colour(0xff5a1d0e) : juce::Colour(0xff77726a));
        g.drawText(juce::String(proc.entrySlot(e) + 1).paddedLeft('0', 2), ir.withTrimmedLeft(10).withWidth(26), juce::Justification::centredLeft);
        g.setFont(labelFont(18)); g.setColour(on ? juce::Colour(0xff1a0a05) : juce::Colour(0xffddd8ce));
        g.drawText(proc.entryName(e), ir.withTrimmedLeft(42).withTrimmedRight(34), juce::Justification::centredLeft, true);
        if (e >= numPresets()) { // Löschen
            const auto x = ir.withLeft(ir.getRight() - 30).reduced(10, 13);
            g.setColour(on ? juce::Colour(0xff5a1d0e) : bDim);
            g.drawLine(x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.6f); g.drawLine(x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.6f);
        }
    }
    g.restoreState();
    if (colOffset > 0 || it.size() > (colOffset + 3) * 10) {
        g.setFont(labelFont(14)); g.setColour(bDim);
        g.drawText("Mausrad: weitere Spalten", juce::Rectangle<float>(222, r.getHeight() - 24, 400, 20), juce::Justification::centredLeft);
    }
}
void Browser::mouseMove(const juce::MouseEvent& e) { const int h = hitItem(e.position); if (h != hover) { hover = h; repaint(); } }
void Browser::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) {
    const int cols = (items().size() + 9) / 10;
    const int o = juce::jlimit(0, juce::jmax(0, cols - 3), colOffset + (w.deltaY < 0 ? 1 : -1));
    if (o != colOffset) { colOffset = o; repaint(); }
}
bool Browser::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}
void Browser::mouseDown(const juce::MouseEvent& e) {
    const auto pt = e.position;
    if (closeRect().contains(pt)) { close(); return; }
    if (storing && saveRect().contains(pt)) { store(); return; }
    for (int c = 0; c <= (int) library().size(); ++c)
        if (catRect(c).contains(pt)) { cat = c; colOffset = 0; hover = -1; repaint(); return; }
    const int h = hitItem(pt); if (h < 0) return;
    const int en = items()[h];
    if (en >= numPresets() && pt.x > itemRect(h).getRight() - 30) {
        const auto nm = proc.entryName(en); proc.deleteUser(en - numPresets());
        if (onMessage) onMessage(juce::String::fromUTF8("Gel\xc3\xb6scht"), nm);
        hover = -1; repaint(); return;
    }
    proc.loadEntry(en);
    const int t = proc.getEditTarget();
    if (onMessage) onMessage(t < 0 ? juce::String("Geladen") : "Geladen in V" + juce::String(t + 1), proc.entryName(en));
    repaint();
}

// ---------------------------------------------------------------- Frontplatte
static juce::Rectangle<int> centred(float cx, float cy, float w, float h) {
    return juce::Rectangle<float>(cx - w / 2, cy - h / 2, w, h).getSmallestIntegerContainer();
}
int Content::indexOf(const char* id) const {
    for (auto& d : params()) if (std::string(d.id) == id) return d.index;
    jassertfalse; return 0;
}

Content::Content(KaskadeProcessor& p)
    : proc(p), lcd(p), browser(p),
      bendWheel(true, [&p](float v) { p.uiBend = v * 2 - 1; }),
      modWheel(false, [&p](float v) { p.uiMod = v; }),
      keys(p.keyboardState) {
    setSize(LY::W, LY::H);
    for (auto& k : LY::knobs) {
        const int idx = indexOf(k.id);
        const float D = LY::knobSize(k.size);
        auto* s = knobs.add(new juce::Slider());
        s->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        s->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s->setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s->setMouseDragSensitivity(k.size == 'L' ? 320 : 220);
        s->setVelocityBasedMode(false);
        s->setVelocityModeParameters(1.0, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        s->getProperties().set("size", Assets::sizeIndex(k.size));
        s->setLookAndFeel(&look);
        s->setBounds(centred(k.x, k.y, D, D));
        s->setDoubleClickReturnValue(true, proc.param(idx)->convertFrom0to1(proc.param(idx)->getDefaultValue()));
        s->setPopupMenuEnabled(false);
        addAndMakeVisible(s);
        knobAtt.add(new juce::SliderParameterAttachment(*proc.param(idx), *s));
        s->onDragStart = [this, idx] { showParam(idx); };
        s->onValueChange = [this, s] { if (s->isMouseButtonDown()) proc.edited = true; };
        knobIndex.add(idx);
    }
    for (auto& sd : LY::sels) {
        const int idx = indexOf(sd.id);
        auto* b = sels.add(new PadButton(BSel));
        b->setBounds(centred(sd.x, sd.y, 24, 24));
        b->onClick = [this, idx] {
            const auto& d = params()[(size_t) idx];
            const double v = proc.engineValue(idx);
            size_t i = 0; for (size_t k = 0; k < d.vals.size(); ++k) if (std::abs(d.vals[k] - v) < 1e-6) i = k;
            proc.setEngineValue(idx, d.vals[(i + 1) % d.vals.size()]);
            if (!isGlobal(idx)) proc.edited = true;
            showParam(idx);
        };
        addAndMakeVisible(b); selIndex.add(idx); selShown.add(-1);
    }
    for (auto& t : LY::togs) {
        const int idx = indexOf(t.id);
        auto* b = togs.add(new PadButton(BTog));
        b->setBounds(centred(t.x, t.y, 36, 24));
        b->setClickingTogglesState(true);
        addAndMakeVisible(b);
        togAtt.add(new juce::ButtonParameterAttachment(*proc.param(idx), *b));
        b->onStateChange = [b] { b->led = b->getToggleState(); b->repaint(); };
        b->onClick = [this, idx, b] { if (b->isMouseOverOrDragging()) { showParam(idx); proc.edited = true; } };
    }
    for (int i = 0; i < 7; ++i) {   // Bearbeitungsziel: All, 1..6
        auto* b = targets.add(new PadButton(BTgt, i ? juce::String(i) : juce::String("All")));
        b->setBounds(centred(LY::targets[i][0], LY::targets[i][1], LY::TBW, LY::TBH));
        b->onClick = [this, i] {
            const int t = i - 1, cur = proc.getEditTarget();
            const int nt = (t == cur && t >= 0) ? -1 : t;
            proc.setEditTarget(nt);
            if (nt >= 0) message("Multi - Stimme " + juce::String(nt + 1), "Regler wirken nur auf V" + juce::String(nt + 1));
            else message((int) proc.engineValue(mode) == 3 ? "Multi - alle Stimmen" : "Alle Stimmen", {});
        };
        addAndMakeVisible(b);
    }
    auto mk = [this](std::unique_ptr<PadButton>& b, BtnKind k, const char* t, LY::Rect r) {
        b = std::make_unique<PadButton>(k, juce::String::fromUTF8(t)); b->setBounds(centred(r.x, r.y, r.w, r.h)); addAndMakeVisible(*b);
    };
    mk(prev, BPreset, "\xe2\x97\x80", LY::btn_prev); mk(next, BPreset, "\xe2\x96\xb6", LY::btn_next); mk(browse, BWide, "Browse", LY::btn_browse);
    mk(copy, BSmall, "Copy", LY::btn_copy); mk(paste, BSmall, "Paste", LY::btn_paste); mk(store, BSmall, "Store", LY::btn_store);
    mk(oup, BOct, "+", LY::btn_oup); mk(odn, BOct, "-", LY::btn_odn); mk(panic, BTop, "Panic", LY::btn_panic);
    auto step = [this](int d) {
        const int n = proc.numEntries(), e = ((proc.currentEntry + d) % n + n) % n;
        proc.loadEntry(e);
        const int c = proc.entryCategory(e);
        message(c < (int) library().size() ? juce::String(library()[(size_t) c].name) + " " + juce::String(proc.entrySlot(e) + 1) + " / " + juce::String((int) library()[(size_t) c].presets.size()) : juce::String("User"), proc.entryName(e));
        browser.repaint();
    };
    prev->onClick = [step] { step(-1); };
    next->onClick = [step] { step(1); };
    browse->onClick = [this] { if (browser.isVisible() && !browser.storing) browser.close(); else browser.open(false); };
    store->onClick = [this] { browser.open(true); };
    copy->onClick = [this] { proc.copyLayer(); const int t = proc.getEditTarget(); message("Kopiert", "Stimme " + juce::String(juce::jmax(0, t) + 1)); };
    paste->onClick = [this] {
        const int t = proc.getEditTarget();
        if (proc.pasteLayer()) message(juce::String::fromUTF8("Eingef\xc3\xbcgt"), t < 0 ? juce::String("in alle Stimmen") : "in Stimme " + juce::String(t + 1));
        else message(juce::String::fromUTF8("Erst Copy dr\xc3\xbc" "cken"), {});
    };
    browser.onMessage = [this](const juce::String& a, const juce::String& b) { message(a, b); };
    oup->onClick = [this] { keys.octave = juce::jmin(2, keys.octave + 1); proc.keyboardState.allNotesOff(1); keys.repaint(); repaint(130, 670, 64, 24); };
    odn->onClick = [this] { keys.octave = juce::jmax(-2, keys.octave - 1); proc.keyboardState.allNotesOff(1); keys.repaint(); repaint(130, 670, 64, 24); };
    panic->onClick = [this] { proc.requestPanic(); };

    lcd.setBounds(juce::Rectangle<float>(LY::lcd.x, LY::lcd.y, LY::lcd.w, LY::lcd.h).getSmallestIntegerContainer());
    addAndMakeVisible(lcd);
    bendWheel.setBounds((int) LY::wb.x, (int) LY::wb.y, (int) LY::wb.w, (int) LY::wb.h); bendWheel.value = .5f;
    modWheel.setBounds((int) LY::wm.x, (int) LY::wm.y, (int) LY::wm.w, (int) LY::wm.h);
    addAndMakeVisible(bendWheel); addAndMakeVisible(modWheel);
    keys.setBounds(juce::Rectangle<float>(LY::keys.x, LY::keys.y, LY::keys.w, LY::keys.h).getSmallestIntegerContainer());
    addAndMakeVisible(keys);
    browser.setBounds(juce::Rectangle<float>(LY::browser.x, LY::browser.y, LY::browser.w, LY::browser.h).getSmallestIntegerContainer());
    addChildComponent(browser);
    lastVals.insertMultiple(0, std::numeric_limits<double>::quiet_NaN(), NUM_PARAMS);
    tick();
}

Content::~Content() { for (auto* s : knobs) s->setLookAndFeel(nullptr); }

void Content::paint(juce::Graphics& g) {
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(Assets::get().panel, getLocalBounds().toFloat());
    for (int i = 0; i < sels.size(); ++i) {
        const auto& sd = LY::sels[i];
        const float y0 = sd.y - (sd.n - 1) * LY::LED_DY / 2.f;
        if (selShown[i] >= 0) drawLed(g, sd.x + 21, y0 + selShown[i] * LY::LED_DY);
    }
    for (int i = 0; i < 6; ++i) if (shownMask > 0 && (shownMask >> i & 1)) drawLed(g, LY::targets[i + 1][0], LY::TGT_LED_Y, 26);
    const juce::String o = (keys.octave > 0 ? "+" : "") + juce::String(keys.octave);
    g.setFont(monoFont(15)); g.setColour(juce::Colour(0x66ff3c1e)); g.drawText(o, juce::Rectangle<float>(142, 678, 40, 18).translated(0, .5f), juce::Justification::centred);
    g.setColour(juce::Colour(0xffff6a4a)); g.drawText(o, juce::Rectangle<float>(142, 678, 40, 18), juce::Justification::centred);
}

void Content::showParam(int index) {
    const auto& d = params()[(size_t) index];
    lcd.line2 = juce::String(d.section) + " > " + d.name;
    lcd.line3 = format(d, proc.engineValue(index));
    lastParamShown = index; lastParamValue = proc.engineValue(index);
}

void Content::tick() {
    // LEDs der Wahlschalter
    for (int i = 0; i < sels.size(); ++i) {
        const auto& d = params()[(size_t) selIndex[i]];
        const double v = proc.engineValue(selIndex[i]);
        int k = 0; for (size_t j = 0; j < d.vals.size(); ++j) if (std::abs(d.vals[j] - v) < 1e-6) k = (int) j;
        if (k != selShown[i]) {
            selShown.set(i, k);
            const auto& sd = LY::sels[i];
            repaint(juce::Rectangle<float>(sd.x + 5, sd.y - sd.n * LY::LED_DY / 2.f - 16, 32, sd.n * LY::LED_DY + 32).getSmallestIntegerContainer());
        }
    }
    for (auto* t : togs) if (t->led != t->getToggleState()) { t->led = t->getToggleState(); t->repaint(); }
    // Bearbeitungsziel und klingende Stimmen
    int t = proc.getEditTarget();
    if (t >= 0 && (int) proc.engineValue(mode) != 3) { proc.setEditTarget(-1); t = -1; }
    if (t != shownTarget) {
        shownTarget = t;
        for (int i = 0; i < targets.size(); ++i) { targets[i]->sticky = (i - 1) == t; targets[i]->repaint(); }
        if (browser.isVisible()) browser.repaint();
    }
    const int m = proc.activeMask.load();
    if (m != shownMask) { shownMask = m; repaint(juce::Rectangle<int>(60, (int) LY::TGT_LED_Y - 16, 230, 32)); }
    // Wert-Änderungen (Automation, Host) im LCD zeigen
    for (int i = 0; i < NUM_PARAMS; ++i) {
        const double v = proc.engineValue(i);
        if (v != lastVals[i]) { lastVals.set(i, v); if (i == lastParamShown) showParam(i); }
    }
    lcd.line1 = (t < 0 ? proc.progName : "V" + juce::String(t + 1) + " " + proc.layerNames[t]) + (proc.edited.load() ? " *" : "");
    const double bpm = proc.hostBpm.load();
    lcd.status = juce::String((int) proc.engineValue(os)) + "x OS - " + juce::String(proc.getEngineSampleRate() / 1000.0, 1) + " kHz" + (bpm > 0 ? " - " + juce::String(bpm, 1) + " BPM" : "");
    if (lcd.line2.isEmpty()) { lcd.line2 = "Bereit"; lcd.line3 = {}; }
    lcd.repaint();
    bendWheel.setShown((proc.shownBend.load() + 1) / 2); modWheel.setShown(proc.shownMod.load());
    keys.poll();
}

// ---------------------------------------------------------------- Editor
KaskadeEditor::KaskadeEditor(KaskadeProcessor& p) : AudioProcessorEditor(p), proc(p), content(p) {
    addAndMakeVisible(content);
    setResizable(true, true);
    setResizeLimits(880, 410, 2640, 1230);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio((double) LY::W / LY::H);
    setSize(1408, 656);
    startTimerHz(30);
}
void KaskadeEditor::resized() {
    const float s = getWidth() / (float) LY::W;
    content.setTransform(juce::AffineTransform::scale(s));
}
