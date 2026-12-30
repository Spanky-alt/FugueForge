#pragma once
#include "ClipboardFile.h"
#include "ControlStrip.h"
#include "FugueView.h"
#include "ThemeRoll.h"

class FugueEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget,
                          private juce::ChangeListener, private juce::Timer, private juce::ListBoxModel {
public:
    explicit FugueEditor(FugueProcessor&);
    ~FugueEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    ThemeRoll roll;
    FugueView view;
    ControlStrip strip;
    enum class Split { Both, Theme, Fugue };
    void setSplit(Split);
    void applyLanguage();                       // shows everything in the current language

    // Bringing a melody into the sequencer.
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override { hover(true); }
    void fileDragExit(const juce::StringArray&) override { hover(false); }
    void filesDropped(const juce::StringArray&, int, int) override;
    bool importMidi(const juce::File&);
    void pasteMelody();
    // Clipboard access, replaceable so that the checks never touch the user's clipboard.
    std::function<juce::String()> readClipboard = [] { return textInClipboard(); };
    std::function<void(const juce::String&)> writeClipboard = [](const juce::String& s) { juce::SystemClipboard::copyTextToClipboard(s); };
    std::function<juce::File()> clipboardFile;

private:
    // Drag source for the MIDI file.
    struct DragHandle : juce::Component {
        explicit DragHandle(FugueEditor& e) : owner(e) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
        void paint(juce::Graphics&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        FugueEditor& owner;
        bool started = false;
        void mouseUp(const juce::MouseEvent&) override { started = false; }
    };
    struct Divider : juce::Component {
        explicit Divider(FugueEditor& e) : owner(e) { setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); }
        void paint(juce::Graphics& g) override { g.fillAll(isMouseOverOrDragging() ? style::dim : style::back); }
        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override { repaint(); }
        void mouseDrag(const juce::MouseEvent& e) override;
        FugueEditor& owner;
    };

    FugueProcessor& proc;
    Look look;
    Split split = Split::Both;
    double ratio = 0.4;
    bool stripOpen = true;
    juce::Rectangle<int> themeTitle, fugueTitle, infoArea, topArea;
    juce::String infoText, lastStatus;
    fugue::Lang shownLang = fugue::Lang::Ru;
    bool showName = true;
    juce::uint32 statusUntil = 0;
    int shownMelody = 0;
    bool wasSounding = false;

    juce::TextButton generate{ru("Сгенерировать")}, again{ru("Перегенерировать")}, playFugue{ru("▶ Фуга")}, playTheme{ru("▶ Тема")}, stopButton{ru("■ Стоп")},
        undoButton{ru("↶")}, redoButton{ru("↷")}, fileButton{ru("Файл")}, exportButton{ru("Экспорт MIDI…")}, midiOut{"MIDI Out"}, follow{ru("Синхр.")}, stripButton{ru("Настройки")};
    NumBox gain{-60, 6, 0.1}, startBar{1, 999};
    Segments language{{"RU", "ENG"}};
    DragHandle dragHandle{*this};
    Divider divider{*this};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> midiOutLink, followLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainLink, startLink;

    // Sequencer toolbar
    juce::TextButton themeMax{ru("⤢")}, fugueMax{ru("⤢")}, pencil{ru("Карандаш")}, step{ru("Ввод MIDI")}, clear{ru("Очистить")}, demos{ru("Примеры")}, insert{ru("Вставить")}, record{ru("● Запись")};
    Segments layer{{ru("Тема"), ru("Противосложение")}};
    juce::TextButton opR{"R"}, opI{"I"}, opRI{ru("R∘I")}, tUp{"T +"}, tDown{ru("T −")}, slower{ru("× 2")}, faster{ru("÷ 2")};
    juce::ComboBox grid;
    NumBox length{1, 64}, firstNote{24, 96};
    // Fugue toolbar
    Segments layout{{ru("Дорожки"), ru("Вместе")}};
    juce::TextButton labels{ru("Подписи")}, lock{ru("Фиксировать")}, fit{ru("Вся фуга")};
    juce::ListBox issues;
    juce::StringArray issueText;
    int numViolations = 0;
    juce::Viewport stripView;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File dragFolder;

    void changeListenerCallback(juce::ChangeBroadcaster*) override { modelChanged(); }
    void timerCallback() override;
    void modelChanged();
    int getNumRows() override { return issueText.size(); }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked(int, const juce::MouseEvent&) override;
    void fileMenu();
    void demoMenu();
    void openFile(bool midi);
    void saveFile(bool midi);
    juce::File writeMidiForDrag();
    void insertMenu();
    void refuse(const juce::String& why);       // says it where the user is looking, not only in the status line
    juce::uint32 noticeUntil = 0;
    void hover(bool on) { roll.dropHover = on; roll.repaint(); }
    void quick(const fugue::Transformation&);
    void drawLegend(juce::Graphics&, juce::Rectangle<int>);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FugueEditor)
};
