#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Layout.h"

namespace kaskade::ui {

struct Assets {
    static Assets& get();
    juce::Image panel, led, lcdGlass, ridges, wheelShade;
    juce::Image knobRot[4], knobLight[4];       // L, M, S, X
    juce::Image white, whiteDn, black, blackDn;
    juce::Image btn[8], btnDn[8];               // preset, sel, tog, wide, oct, top, tgt, small
    juce::Typeface::Ptr label, mono;
    static int sizeIndex(char s) { return s == 'L' ? 0 : s == 'M' ? 1 : s == 'S' ? 2 : 3; }
private:
    Assets();
};

enum BtnKind { BPreset, BSel, BTog, BWide, BOct, BTop, BTgt, BSmall };

class KnobLook : public juce::LookAndFeel_V4 {
public:
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class PadButton : public juce::Button {
public:
    PadButton(BtnKind k, juce::String text = {}) : juce::Button(text), kind(k), txt(std::move(text)) {}
    void paintButton(juce::Graphics&, bool over, bool down) override;
    bool led = false; bool showLed = false; bool sticky = false;  // sticky: bleibt gedrückt (Bearbeitungsziel)
private:
    BtnKind kind; juce::String txt;
};

class Lcd : public juce::Component {
public:
    explicit Lcd(KaskadeProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    juce::String line1, line2, line3, status;
private:
    KaskadeProcessor& proc;
};

class Wheel : public juce::Component {
public:
    Wheel(bool spring, std::function<void(float)> cb) : spring(spring), onChange(std::move(cb)) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void setShown(float v) { if (!dragging && std::abs(v - value) > 1e-4f) { value = v; repaint(); } }
    float value = 0;  // 0..1
    bool dragging = false;
private:
    bool spring; std::function<void(float)> onChange; float v0 = 0; int y0 = 0;
};

class Keys : public juce::Component {
public:
    explicit Keys(juce::MidiKeyboardState& s) : state(s) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    int octave = 0;
    void poll();
private:
    int noteAt(juce::Point<float>) const;
    juce::Rectangle<float> keyRect(int i, bool& black) const;
    juce::MidiKeyboardState& state;
    int held = -1; float heldVel = .8f;
    std::array<bool, 128> shown {};
};

// Preset-Browser: Kategorien links, Namen rechts; ein Klick lädt sofort ins Bearbeitungsziel.
class Browser : public juce::Component {
public:
    explicit Browser(KaskadeProcessor&);
    void open(bool storeMode);
    void close();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    std::function<void(const juce::String&, const juce::String&)> onMessage;
    bool storing = false;
private:
    void store();
    juce::Array<int> items() const;
    juce::Rectangle<float> itemRect(int pos) const;
    juce::Rectangle<float> catRect(int c) const { return { 0, 58.f + c * 36.f, 210, 34 }; }
    juce::Rectangle<float> closeRect() const { return { getWidth() - 118.f, 11, 104, 30 }; }
    juce::Rectangle<float> saveRect() const { return { getWidth() - 232.f, 11, 104, 30 }; }
    int hitItem(juce::Point<float>) const;
    KaskadeProcessor& proc;
    juce::TextEditor name;
    int cat = 0, colOffset = 0, hover = -1;
};

class Content : public juce::Component {
public:
    explicit Content(KaskadeProcessor&);
    ~Content() override;
    void paint(juce::Graphics&) override;
    void tick();
    void openBrowser(bool store) { browser.open(store); }
    bool browserOpen() const { return browser.isVisible(); }
private:
    void showParam(int index);
    int indexOf(const char* id) const;
    KaskadeProcessor& proc;
    KnobLook look;
    juce::OwnedArray<juce::Slider> knobs;
    juce::OwnedArray<juce::SliderParameterAttachment> knobAtt;
    juce::Array<int> knobIndex;
    juce::OwnedArray<PadButton> sels, togs, targets;
    juce::OwnedArray<juce::ButtonParameterAttachment> togAtt;
    juce::Array<int> selIndex, selShown;
    std::unique_ptr<PadButton> prev, next, browse, copy, paste, store, oup, odn, panic;
    Lcd lcd;
    Browser browser;
    void message(const juce::String& a, const juce::String& b) { lcd.line2 = a; lcd.line3 = b; lastParamShown = -1; }
    int shownTarget = -2, shownMask = -1;
    Wheel bendWheel, modWheel;
    Keys keys;
    int lastParamShown = -1; double lastParamValue = 0;
    juce::Array<double> lastVals;
};

} // namespace kaskade::ui

class KaskadeEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit KaskadeEditor(KaskadeProcessor&);
    ~KaskadeEditor() override { stopTimer(); }
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black); }
    kaskade::ui::Content& getContent() { return content; }
private:
    void timerCallback() override { content.tick(); }
    KaskadeProcessor& proc;
    kaskade::ui::Content content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaskadeEditor)
};
