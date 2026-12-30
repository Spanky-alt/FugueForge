#include "Style.h"
using namespace juce;

namespace style {
Font font(float size, bool bold) {
    static const String face = [] {
        auto names = Font::findAllTypefaceNames();
        return names.contains("Segoe UI") ? String("Segoe UI") : Font::getDefaultSansSerifFontName();
    }();
    return Font(FontOptions(face, size * 1.22f, bold ? Font::bold : Font::plain));
}
Colour moduleColour(fugue::ModuleKind k) {
    using K = fugue::ModuleKind;
    switch (k) {
        case K::Subject: case K::Crab: return Colour(0xffffa529);
        case K::Stretto: return Colour(0xffff7b39);
        case K::Answer: return Colour(0xff4fc3dc);
        case K::Countersubject: return Colour(0xff8fce5a);
        case K::Episode: return Colour(0xffb79bea);
        case K::Cadence: return Colour(0xffe98bb0);
        case K::Pedal: return Colour(0xffb58a5c);
        case K::Locked: return Colour(0xfff2e05c);
        case K::Free: break;
    }
    return Colour(0xff8a8f96);
}
Colour voiceColour(int v) {
    static const uint32 c[] = {0xffffa529, 0xff4fc3dc, 0xff8fce5a, 0xffb79bea, 0xffe98bb0};
    return Colour(c[v % 5]);
}
String beatText(int tick) { return String(tick / fugue::kBar + 1) + "." + String(tick % fugue::kBar / fugue::kPpq + 1); }
}

Look::Look() {
    using namespace style;
    setColour(ResizableWindow::backgroundColourId, back);
    setColour(PopupMenu::backgroundColourId, header); setColour(PopupMenu::textColourId, text);
    setColour(PopupMenu::highlightedBackgroundColourId, accent); setColour(PopupMenu::highlightedTextColourId, accentText);
    setColour(ComboBox::textColourId, text); setColour(ComboBox::arrowColourId, dim);
    setColour(Label::textColourId, text);
    setColour(TextEditor::backgroundColourId, well); setColour(TextEditor::textColourId, text);
    setColour(TextEditor::outlineColourId, line); setColour(TextEditor::focusedOutlineColourId, accent);
    setColour(TextEditor::highlightColourId, accent.withAlpha(0.4f)); setColour(CaretComponent::caretColourId, accent);
    setColour(Slider::textBoxTextColourId, text); setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour(ListBox::backgroundColourId, well); setColour(ListBox::textColourId, text);
    setColour(AlertWindow::backgroundColourId, panel); setColour(AlertWindow::textColourId, text); setColour(AlertWindow::outlineColourId, line);
    setColour(TextButton::textColourOffId, text); setColour(TextButton::textColourOnId, accentText);
}
void Look::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState() || down;
    auto c = on ? (b.getProperties().contains("tint") ? Colour((uint32) (int64) b.getProperties()["tint"]) : style::accent) : over ? style::header.brighter(0.12f) : style::header;
    if (!b.isEnabled()) c = c.withMultipliedAlpha(0.45f);
    g.setColour(c); g.fillRoundedRectangle(r, 2.0f);
    g.setColour(b.hasKeyboardFocus(false) ? style::accent : style::line); g.drawRoundedRectangle(r, 2.0f, 1.0f);
}
void Look::drawButtonText(Graphics& g, TextButton& b, bool, bool down) {
    g.setFont(style::font());
    g.setColour((b.getToggleState() || down ? style::accentText : style::text).withMultipliedAlpha(b.isEnabled() ? 1.0f : 0.45f));
    g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(3, 0), Justification::centred, 1, 0.8f);
}
void Look::drawToggleButton(Graphics& g, ToggleButton& b, bool over, bool) {
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft(11.0f).withSizeKeepingCentre(11.0f, 11.0f);
    g.setColour(b.getToggleState() ? style::accent : over ? style::header.brighter(0.2f) : style::well); g.fillRoundedRectangle(box, 2.0f);
    g.setColour(b.hasKeyboardFocus(false) ? style::accent : style::line); g.drawRoundedRectangle(box, 2.0f, 1.0f);
    g.setColour(style::text.withMultipliedAlpha(b.isEnabled() ? 1.0f : 0.45f)); g.setFont(style::font());
    g.drawFittedText(b.getButtonText(), r.withTrimmedLeft(6.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
}
void Look::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b) {
    auto r = Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    g.setColour(style::well); g.fillRoundedRectangle(r, 2.0f);
    g.setColour(b.hasKeyboardFocus(true) ? style::accent : style::line); g.drawRoundedRectangle(r, 2.0f, 1.0f);
    Path p; const float x = (float) w - 10.0f, y = (float) h * 0.5f;
    p.addTriangle(x - 3.5f, y - 2.0f, x + 3.5f, y - 2.0f, x, y + 3.0f);
    g.setColour(style::dim); g.fillPath(p);
}
void Look::positionComboBoxText(ComboBox& b, Label& l) { l.setBounds(3, 0, b.getWidth() - 18, b.getHeight()); l.setFont(style::font()); l.setMinimumHorizontalScale(0.8f); }
void Look::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float, float, float, Slider::SliderStyle, Slider& s) {
    auto r = Rectangle<int>(x, y, w, h).toFloat().reduced(0.5f);
    g.setColour(style::well); g.fillRoundedRectangle(r, 2.0f);
    const auto prop = (float) s.valueToProportionOfLength(s.getValue());
    g.setColour(style::blue.withAlpha(s.isEnabled() ? 0.32f : 0.12f)); g.fillRect(r.withWidth(r.getWidth() * prop).reduced(0, 1.0f));
    g.setColour(s.hasKeyboardFocus(true) ? style::accent : style::line); g.drawRoundedRectangle(r, 2.0f, 1.0f);
}
Label* Look::createSliderTextBox(Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(style::font()); l->setJustificationType(Justification::centred);
    l->setColour(Label::textColourId, style::text); l->setColour(Label::outlineColourId, Colours::transparentBlack);
    l->setColour(TextEditor::backgroundColourId, style::well);
    return l;
}
void Look::drawScrollbar(Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down) {
    g.setColour(style::back); g.fillRect(x, y, w, h);
    auto t = vertical ? Rectangle<int>(x, start, w, size) : Rectangle<int>(start, y, size, h);
    g.setColour(over || down ? style::dim : Colour(0xff555555)); g.fillRoundedRectangle(t.toFloat().reduced(2.0f), 2.0f);
}

NumBox::NumBox(double lo, double hi, double step) {
    setSliderStyle(LinearBar);
    setRange(lo, hi, step);
    setVelocityBasedMode(false);
    setColour(textBoxOutlineColourId, Colours::transparentBlack);
    setScrollWheelEnabled(false);
    setMouseCursor(MouseCursor::UpDownResizeCursor);
    setTextBoxIsEditable(false);        // a click must not open the editor: it would swallow the double click
    setWantsKeyboardFocus(true);
}
float NumBox::pixelsPerStep() const {
    const double steps = (getMaximum() - getMinimum()) / jmax(1.0e-9, getInterval());
    // Up to about 700 steps the whole range fits a 200 px drag; longer ranges (seed, bar number) go step by step.
    return steps > 700 ? 3.0f : (float) jlimit(0.3, 12.0, 200.0 / steps);
}
void NumBox::mouseDown(const MouseEvent& e) {
    if (!isEnabled() || !e.mods.isLeftButtonDown()) return;
    grabKeyboardFocus();
    startY = lastY = e.getScreenPosition().toFloat().y;
    exact = getValue();
}
void NumBox::mouseDrag(const MouseEvent& e) {
    if (!isEnabled() || !e.mods.isLeftButtonDown()) return;
    const float y = e.getScreenPosition().toFloat().y;
    if (!gesture) {
        if (std::abs(y - startY) < 3.0f) return;        // still a click
        gesture = std::make_unique<ScopedDragNotification>(*this);
        lastY = y;
        e.source.enableUnboundedMouseMovement(true, false);
        return;
    }
    double perPixel = getInterval() / pixelsPerStep() * (e.mods.isShiftDown() ? 0.1 : 1.0);
    // Long ranges: slow movement goes one by one, a quick one covers hundreds.
    if ((getMaximum() - getMinimum()) / getInterval() > 700 && !e.mods.isShiftDown())
        perPixel *= 1.0 + std::pow(jmax(0.0f, std::abs(lastY - y) - 3.0f) / 3.0f, 2.0f);
    exact = jlimit(getMinimum(), getMaximum(), exact + (lastY - y) * perPixel);
    lastY = y;
    setValue(exact, sendNotificationSync);
}
void NumBox::mouseUp(const MouseEvent& e) {
    if (!gesture) return;
    e.source.enableUnboundedMouseMovement(false);
    gesture.reset();
}
void NumBox::change(double v) {
    if (!isEnabled()) return;
    const ScopedDragNotification one(*this);
    setValue(v, sendNotificationSync);
}
void NumBox::reset() { if (isDoubleClickReturnEnabled()) change(getDoubleClickReturnValue()); }
bool NumBox::keyPressed(const KeyPress& k) {
    if (!isEnabled() || k.getModifiers().isCommandDown()) return false;
    const int code = k.getKeyCode();
    if (code == KeyPress::upKey || code == KeyPress::downKey) { change(getValue() + (code == KeyPress::upKey ? 1 : -1) * getInterval()); return true; }
    if (code == KeyPress::deleteKey || code == KeyPress::backspaceKey) { reset(); return true; }
    const auto ch = k.getTextCharacter();
    const bool digit = (ch >= '0' && ch <= '9') || ch == '-';
    if (!digit && code != KeyPress::returnKey) return false;
    for (auto* c : getChildren()) if (auto* l = dynamic_cast<Label*>(c)) {
        l->showEditor();
        if (auto* t = l->getCurrentTextEditor(); t && digit) t->setText(String::charToString(ch), false);
        return true;
    }
    return false;
}
Segments::Segments(const StringArray& names) {
    for (int i = 0; i < names.size(); ++i) {
        auto* b = buttons.add(new TextButton(names[i]));
        addAndMakeVisible(b);
        b->onClick = [this, i] { set(i); if (onPick) onPick(i); };
    }
    set(0);
}
void Segments::set(int index) { selected = index; for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState(i == index, dontSendNotification); }
void Segments::resized() {
    const int n = buttons.size();
    for (int i = 0; i < n; ++i) buttons[i]->setBounds(getWidth() * i / n, 0, getWidth() * (i + 1) / n - getWidth() * i / n - (i < n - 1 ? 1 : 0), getHeight());
}
void retranslate(Component& c) {
    auto& p = c.getProperties();
    if (auto* b = dynamic_cast<Button*>(&c)) {
        if (!p.contains("text")) p.set("text", b->getButtonText());
        b->setButtonText(tr(p["text"].toString()));
    }
    if (auto* s = dynamic_cast<Slider*>(&c)) s->updateText();
    if (p.contains("title")) c.setTitle(tr(p["title"].toString()));
    for (auto* child : c.getChildren()) retranslate(*child);
    c.repaint();
}
