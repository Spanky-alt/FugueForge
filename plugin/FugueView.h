#pragma once
#include "Style.h"

// Read-only piano roll of the generated fugue: one lane per voice, or all voices on one grid.
class FugueView : public juce::Component {
public:
    explicit FugueView(FugueProcessor&);
    bool overlay = false, labels = true;
    std::function<void(int)> onThemeNote;       // index of the source theme note, -1 = none

    void modelChanged();
    void setPlayhead(double tick);
    void showTick(int tick);
    void zoomToFit();
    void focusViolation(const fugue::Violation&);
    bool toggleLock();                          // locks or releases the picked note
    bool hasPick() const { return pickModule >= 0; }
    juce::String pickText() const;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Rectangle<float> noteRect(int voice, const fugue::Note&) const;

    static constexpr int kHead = 74, kRuler = 20;

private:
    FugueProcessor& proc;
    std::shared_ptr<const fugue::FugueResult> result;
    double pxPerTick = 0.02, scrollX = 0, playhead = -1;
    int pickModule = -1, pickNote = -1, badTick = -1;
    juce::Point<int> pickPos;
    double panFrom = 0;
    bool autoFit = true;            // until the user zooms or scrolls
    std::vector<std::pair<int, int>> spans;     // pitch span per lane (lo, hi)
    juce::OwnedArray<juce::TextButton> mute, solo;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> links;
    juce::OwnedArray<juce::Slider> volume;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> volumeLinks;

    int lanes() const { return result ? result->voices : proc.current().project->settings.voices; }
    juce::Rectangle<int> lane(int v) const;
    float xOf(double t) const { return (float) (kHead + t * pxPerTick - scrollX); }
    void clampScroll();
    bool audible(int v) const;
};
