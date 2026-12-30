#pragma once
#include "Processor.h"

// Flat palette modelled on the restraint of the stock Live devices: grey surfaces, one accent, colour only for meaning.
namespace style {
const juce::Colour back{0xff1c1c1c}, panel{0xff2b2b2b}, header{0xff353535}, well{0xff202020}, line{0xff141414}, gridBeat{0xff333333},
    gridBar{0xff484848}, gridFine{0xff282828}, blackRow{0xff1b1b1b}, text{0xffd6d6d6}, dim{0xff9a9a9a}, accent{0xffffb03b}, accentText{0xff1a1a1a},
    blue{0xff5fc7e0}, bad{0xffff6059};
juce::Font font(float size = 12.0f, bool bold = false);
juce::Colour moduleColour(fugue::ModuleKind k);
juce::Colour voiceColour(int v);
juce::String beatText(int tick);        // "5.3" = bar 5, beat 3
}

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return style::font(); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return style::font(); }
    juce::Font getPopupMenuFont() override { return style::font(13.0f); }
    juce::Font getLabelFont(juce::Label&) override { return style::font(); }
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    int getDefaultScrollbarWidth() override { return 10; }
};

// Value box: drag up or down (Shift = fine), double-click to reset, click and type a number, like the boxes in Live.
class NumBox : public juce::Slider {
public:
    NumBox(double lo, double hi, double step = 1);
    void set(double v) { setValue(v, juce::dontSendNotification); }
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override { reset(); }
    bool keyPressed(const juce::KeyPress&) override;
    void reset();                                       // to the double-click return value
private:
    void change(double v);
    float pixelsPerStep() const;
    std::unique_ptr<ScopedDragNotification> gesture;    // tells the host and the model that a drag is in progress
    float lastY = 0, startY = 0;
    double exact = 0;                                   // unrounded value, so that slow drags are not lost
};

// Row of mutually exclusive buttons.
class Segments : public juce::Component {
public:
    explicit Segments(const juce::StringArray& names);
    void set(int index);
    int get() const { return selected; }
    std::function<void(int)> onPick;
    void resized() override;
    juce::OwnedArray<juce::TextButton> buttons;
private:
    int selected = 0;
};

// Help texts are shown in the info line at the bottom, the way Live's Info View does it.
inline void help(juce::Component& c, const char* t) { c.getProperties().set("help", ru(t)); }
// Puts a component and everything inside it into the chosen language. The original texts are kept in the properties.
void retranslate(juce::Component&);
