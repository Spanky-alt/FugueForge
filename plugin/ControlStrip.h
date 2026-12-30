#pragma once
#include "Style.h"

// The device strip: titled sections side by side, like a stock Live device.
class ControlStrip : public juce::Component {
public:
    explicit ControlStrip(FugueProcessor&);
    void modelChanged();
    void languageChanged();     // the lists; retranslate() does the rest
    std::function<void(const fugue::Transformation&)> onApplyToTheme;
    void paint(juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 150, kWidth = 1216;
    static constexpr int kSeeds = 100;      // variants offered by the Seed box; files may hold any other number

private:
    struct Section { juce::String title; int x, w; };
    std::vector<Section> sections;
    struct Row { juce::String label; juce::Component* c; int section, row, x, w; };
    std::vector<Row> rows;
    FugueProcessor& proc;
    bool updating = false;

    Segments voices{{"2", "3", "4", "5"}}, answer{{ru("Тональный"), ru("Реальный")}}, strict{{ru("Строго"), ru("Свободно")}}, octaveMode{{ru("Хром."), ru("Диат."), ru("Контур")}};
    juce::ComboBox tonic, mode, plan, strettoT, crabInterval, target, timeScale;
    NumBox episodes{0, 4}, density{0, 100}, seed{1, kSeeds}, strettoOffset{0.25, 16, 0.25}, crabOffset{0, 32, 1}, transposeBy{-24, 24};
    juce::ToggleButton stretto{ru("Стретто")}, pedal{ru("Органный пункт")}, crab{ru("Крабий канон")}, autoRegen{ru("Пересчёт сразу")};
    juce::TextButton rules{ru("Правила…")}, ranges{ru("Диапазоны…")}, opR{"R"}, opI{"I"}, toTheme{ru("Применить к теме")}, clearAll{ru("Сбросить все")};
    juce::Label formulaText;

    void add(int section, int row, const char* label, juce::Component& c, const char* helpText, int x = 0, int w = 0);
    void set(const std::function<void(fugue::Settings&)>&, const juce::String& group = {}, bool affects = true);
    fugue::Transformation uiTransform() const;
    void pushTransform();
    void loadTransform();
    void refreshTargets();
    void showRules();
    void showRanges();
};
