#pragma once
#include "Style.h"

// Piano roll for the subject and the countersubject.
class ThemeRoll : public juce::Component {
public:
    explicit ThemeRoll(FugueProcessor&);
    bool editCounter = false, pencil = true, stepInput = false;
    int highlight = -1;                 // theme note to emphasise (chosen in the fugue view)
    std::function<void()> onViewChange, onPaste;
    std::function<void(const fugue::Notes&)> onCopy;
    juce::String notice;                // why the last paste or import failed, shown over the notes
    bool dropHover = false;             // a MIDI file is being dragged over the window
    void paste(const fugue::Notes&);    // after the selection, or at the end

    void modelChanged();                // called when the snapshot changes
    void setPlayhead(double tick);      // -1 hides it
    void stepNote(int pitch, int velocity);
    bool handleKey(const juce::KeyPress&);
    void transformSelection(const std::function<fugue::Notes(const fugue::Notes&, fugue::TransformContext&)>&);
    void zoomToFit();
    int selectionCount() const { return selected.size(); }

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify(const juce::MouseEvent&, float) override;

    static constexpr int kKeys = 44, kRuler = 20, kLow = 24, kHigh = 96;       // C1..C7
    juce::Rectangle<float> noteRect(const fugue::Note&) const;

private:
    enum class Drag { None, Draw, Move, Left, Right, Band, Loop, Pan };
    FugueProcessor& proc;
    std::shared_ptr<const fugue::Project> project;
    juce::SortedSet<int> selected, originalSelection;
    Drag drag = Drag::None;
    fugue::Notes original;
    int anchorTick = 0, anchorPitch = 0, lastPitch = -1, playing = -1, lastPreview = 0;
    juce::Point<int> origin;
    juce::Rectangle<int> band;
    double pxPerTick = 0.1, scrollX = 0;
    float rowH = 11, scrollY = 0;
    double playhead = -1;
    bool autoFit = true;           // until the user zooms or scrolls

    const fugue::Notes& notes() const { return editCounter ? project->countersubject : project->subject; }
    void change(const std::function<void(fugue::Notes&)>&, const juce::String& group = {});
    juce::Rectangle<int> area() const { return getLocalBounds().withTrimmedLeft(kKeys).withTrimmedTop(kRuler); }
    float xOf(double tick) const { return (float) (kKeys + tick * pxPerTick - scrollX); }
    double tickAt(int x) const { return (x - kKeys + scrollX) / pxPerTick; }
    float yOf(int pitch) const { return kRuler + (float) (kHigh - pitch) * rowH - scrollY; }
    int pitchAt(int y) const { return kHigh - (int) std::floor(((float) y - kRuler + scrollY) / rowH); }
    int hit(juce::Point<int>, Drag* part = nullptr) const;
    int grid() const { return project->grid; }
    int snapFloor(double t) const { return juce::jmax(0, fugue::floorDiv((int) t, grid()) * grid()); }
    int snapNear(double t) const { return fugue::quantize((int) std::lround(t), grid()); }
    void clampScroll();
    void selectOnly(const fugue::Notes& which);
    void remove();
    void nudge(int dt, int dp);
    void paste(const fugue::Notes&, int at);
};
