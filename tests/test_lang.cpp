#include "Generator.h"
#include "Lang.h"
#include "Melody.h"
#include "Midi.h"
#include <catch2/catch_test_macros.hpp>
using namespace fugue;

static bool english(const std::string& russian) { return toEnglish(russian).find_first_of("\xD0\xD1") == std::string::npos; }

TEST_CASE("Translation of messages with parts") {
    CHECK(toEnglish("Сгенерировать") == "Generate");
    CHECK(toEnglish("8 дол.") == "8 beats"); CHECK(toEnglish("1 дол.") == "1 beat");
    CHECK(toEnglish("Готово за 78 мс · seed 1 · нарушений: 0") == "Done in 78 ms · seed 1 · violations: 0");
    CHECK(toEnglish("диссонанс: голос 1 (C4) и голос 3 (B2)") == "dissonance: voice 1 (C4) and voice 3 (B2)");
    CHECK(toEnglish("Тема вставлена: из текста, нот: 4. Тональность определена как D минор — если неверно, поправьте «Лад». Оставлен верхний голос, не длиннее 16 тактов.")
          == "Subject inserted: from text, notes: 4. The key was detected as D minor; if that is wrong, correct “Key”. Only the top voice was kept, up to 16 bars.");
    CHECK(toEnglish("Сохранено: C:\\Музыка\\Тема") == "Saved: C:\\Музыка\\Тема");       // names of files are not translated
    CHECK(toEnglish("нечто неизвестное") == "нечто неизвестное"); CHECK(toEnglish("") == "");
}
TEST_CASE("Everything a fugue says has a translation") {
    auto check = [](const FugueResult& r) {
        for (auto& w : r.warnings) { INFO(w); CHECK(english(w)); }
        for (auto& v : r.violations) { INFO(v.text); CHECK(english(v.text)); CHECK(english(ruleNameRu(v.rule))); }
        for (auto& m : r.modules) { INFO(m.formula); CHECK(english(m.formula)); CHECK(english(moduleKindRu(m.kind))); }
    };
    for (auto& d : demoThemes()) {
        CHECK(english(d.name));
        for (int voices : {2, 5}) {
            auto p = d.project;
            if (!p.settings.crabMode) { p.settings.voices = voices; p.settings.stretto = p.settings.pedal = true; p.settings.voiceTransforms[1] = {{{OpKind::I}, {OpKind::T, 9, 1}}, PitchMode::Contour}; }
            check(generate(p, {1}));
            p.settings.crabMode = true;         // an ordinary subject makes a canon full of violations
            check(generate(p, {1}));
        }
    }
    for (int i = 0; i < kNumModes; ++i) CHECK(english(keyName({3, (Mode) i})));
}
TEST_CASE("Error messages have a translation") {
    auto fails = [](auto&& f) { try { f(); FAIL_CHECK("no error"); } catch (const std::exception& e) { INFO(e.what()); CHECK(english(e.what())); } };
    for (const char* bad : {"", "{", "{\"a\":}", "[1,2", "\"x", "{\"format\":\"x\"}", "{\"format\":\"fugueforge\",\"version\":99}", "{\"format\":\"fugueforge\",\"version\":2}", "{\"format\":5}", "[]"})
        fails([&] { loadDocument(bad); });
    for (const char* bad : {"hello there", "", "10 20"}) fails([&] { parseMelodyText(bad); });
    fails([] { readMidi({1, 2, 3, 4, 5}); });
    Project empty; empty.subject.clear();
    fails([&] { generate(empty, {1}); });
    std::vector<Area> a; std::string e;
    CHECK_FALSE(parsePlan("P X", a, e)); CHECK(english(e));
}
