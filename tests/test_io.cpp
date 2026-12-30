#include "Generator.h"
#include "Melody.h"
#include "Midi.h"
#include <catch2/catch_test_macros.hpp>
using namespace fugue;

TEST_CASE("MIDI export matches the fugue") {
    for (auto& d : demoThemes()) {
        auto r = generate(d.project, {1});
        auto back = readMidi(writeMidi(fugueToMidi(r, 97)));
        REQUIRE(back.format == 1);
        REQUIRE((int) back.tracks.size() == r.voices + 1);
        CHECK(std::abs(back.bpm - 97) < 0.01);
        auto voices = r.voiceNotes();
        for (int v = 0; v < r.voices; ++v) {
            auto& got = back.tracks[(size_t) v + 1];
            auto& want = voices[(size_t) v];
            CHECK(got.name.rfind("Voice " + std::to_string(v + 1), 0) == 0);
            REQUIRE(got.notes.size() == want.size());
            for (size_t i = 0; i < want.size(); ++i) {
                CHECK(got.notes[i].pitch == want[i].pitch); CHECK(got.notes[i].start == want[i].start);
                CHECK(got.notes[i].dur == want[i].dur); CHECK(got.notes[i].velocity == want[i].velocity);
            }
        }
    }
}
TEST_CASE("Damaged MIDI is rejected without a crash") {
    auto good = writeMidi(fugueToMidi(generate(demoThemes()[0].project, {1}), 90));
    CHECK_THROWS(readMidi({}));
    CHECK_THROWS(readMidi({1, 2, 3, 4, 5}));
    for (size_t cut = 1; cut < good.size(); cut += 37) {
        std::vector<uint8_t> part(good.begin(), good.begin() + (long) cut);
        try { readMidi(part); } catch (const std::exception&) {}
    }
    for (size_t i = 0; i < good.size(); i += 5) { auto bad = good; bad[i] ^= 0xFF; try { readMidi(bad); } catch (const std::exception&) {} }
}
TEST_CASE("Document round trip") {
    Document d;
    d.project = demoThemes()[1].project;
    d.project.countersubject = {{57, 0, 480}, {60, 480, 480}};
    d.project.settings.voiceTransforms[1] = {{{OpKind::I}, {OpKind::R}}, PitchMode::Diatonic};
    d.project.settings.entryTransforms[3] = {{{OpKind::Scale, 2, 1}}};
    d.project.locked = {{0, {72, 1920, 480, 90, true, -1}}};
    d.project.settings.seed = -9007199254740993LL;
    d.result = generate(d.project, {1}); d.hasResult = true;
    auto text = saveDocument(d);
    auto e = loadDocument(text);
    CHECK(e.project == d.project);
    CHECK(saveDocument(e) == text);
}
TEST_CASE("Version 1 files migrate, newer ones are refused") {
    auto d = loadDocument(R"({"format":"fugueforge","version":1,"subject":[{"pitch":60,"startTicks":0,"durTicks":480}]})");
    CHECK(d.project.subject.size() == 1); CHECK_FALSE(d.hasResult);
    CHECK_THROWS_AS(loadDocument(R"({"format":"fugueforge","version":99})"), JsonError);
}
TEST_CASE("Invalid JSON gives readable errors") {
    for (const char* bad : {"", "{", "[1,2", "{\"a\":}", "{} x", "nul", "{\"format\":\"other\"}",
             R"({"format":"fugueforge","version":2})",
             R"({"format":"fugueforge","version":2,"project":{"subject":[{"pitch":200,"startTicks":0,"durTicks":1}]}})",
             R"({"format":"fugueforge","version":2,"project":{"subject":[{"pitch":60}]}})",
             R"({"format":"fugueforge","version":2,"project":{"subject":"x"}})",
             R"({"format":"fugueforge","version":2,"project":{"settings":{"voices":9}}})",
             R"({"format":"fugueforge","version":2,"project":{"settings":{"plan":"T X"}}})"}) {
        INFO(bad);
        CHECK_THROWS_AS(loadDocument(bad), JsonError);
    }
    CHECK_THROWS_AS(Json::parse(std::string(5000, '[')), JsonError);
}
TEST_CASE("Melody from text") {
    auto n = parseMelodyText("C4 D4/16 | F#4/4. r/8, Bb3 e/2\n");
    REQUIRE(n.size() == 5);
    CHECK((n[0].pitch == 60 && n[0].start == 0 && n[0].dur == 240));
    CHECK((n[1].pitch == 62 && n[1].start == 240 && n[1].dur == 120));
    CHECK((n[2].pitch == 66 && n[2].dur == 720));
    CHECK((n[3].pitch == 58 && n[3].start == 1320 && n[3].dur == 240));
    CHECK((n[4].pitch == 64 && n[4].dur == 960));
    for (const char* bad : {"", "r r", "hello", "C4/3", "C99", "C4x", "{\"a\":1}", "C4 Z"}) { INFO(bad); CHECK_THROWS_AS(parseMelodyText(bad), JsonError); }
}
TEST_CASE("Notes survive the clipboard format") {
    Notes n = demoThemes()[3].project.subject, back;
    REQUIRE(notesFromClipboard(notesToClipboard(n), back));
    CHECK(back == n);
    for (const char* other : {"", "C4 D4", "{}", "[1]", R"({"format":"fugueforge-notes","notes":[{"pitch":300}]})"}) CHECK_FALSE(notesFromClipboard(other, back));
}
TEST_CASE("Key detection on the demo themes and in all transpositions") {
    for (auto& d : demoThemes()) {
        if (d.project.settings.key.mode != Mode::Major && d.project.settings.key.mode != Mode::Minor) continue;
        for (int t = 0; t < 12; ++t) {
            auto n = d.project.subject;
            for (auto& x : n) x.pitch += t;
            INFO(d.name << " +" << t << " -> " << keyName(detectKey(n)));
            CHECK(detectKey(n) == Key{mod(d.project.settings.key.tonic + t, 12), d.project.settings.key.mode});
        }
    }
}
TEST_CASE("Imported notes are fitted to the sequencer") {
    auto m = prepareMelody({{60, 3850, 230}, {64, 3850, 230}, {67, 4330, 470}, {10, 4800, 480}, {62, 100000, 480}}, 120);
    REQUIRE(m.notes.size() == 3);
    CHECK(m.reduced);
    CHECK(m.notes[0].start == 0); CHECK(m.notes[0].dur == 240);
    CHECK(m.notes[2].pitch >= 24); CHECK(m.notes[0].pitch - m.notes[2].pitch == 54);
    CHECK(m.length == 1440);
}
TEST_CASE("Repeated passes of a looped clip are trimmed") {
    const Notes one = demoThemes()[1].project.subject;      // two bars
    auto passes = [&](int count, size_t extra) {
        Notes n;
        for (int k = 0; k <= count; ++k) for (size_t i = 0; i < (k < count ? one.size() : extra); ++i) { n.push_back(one[i]); n.back().start += k * 2 * kBar; }
        return n;
    };
    for (int c : {2, 3}) for (size_t extra : {0, 3}) { auto n = passes(c, extra); CHECK(trimRepeats(n)); CHECK(n == one); }
    auto once = passes(1, 0); CHECK_FALSE(trimRepeats(once)); CHECK(once == one);
    auto part = passes(1, 3); CHECK_FALSE(trimRepeats(part));                       // not a whole second pass: left alone
    auto other = passes(2, 0); other[other.size() - 2].pitch += 1; CHECK_FALSE(trimRepeats(other));
    CHECK(prepareMelody({{60, 1915, 240}, {62, 2160, 240}}, 120).notes[0].start == 0);    // played a little early
}
TEST_CASE("Other ways to write notes") {
    auto pitches = [](const char* t) { std::vector<int> p; for (auto& n : parseMelodyText(t)) p.push_back(n.pitch); return p; };
    CHECK(pitches("до ре ми фа соль ля си") == std::vector<int>{60, 62, 64, 65, 67, 69, 71});
    CHECK(pitches("До4/4 фа диез4 си-бемоль3 пауза Соль5") == std::vector<int>{60, 66, 58, 79});
    CHECK(pitches("H4 F\u266F4 E\u266D4") == std::vector<int>{71, 66, 63});
    CHECK(pitches("60 62/4 64") == std::vector<int>{60, 62, 64});
    for (const char* bad : {"привет, как дела", "2026 год", "10 20", "The fugue"}) { INFO(bad); CHECK_THROWS_AS(parseMelodyText(bad), JsonError); }
}
TEST_CASE("Notes inside other text") {
    bool skipped = false;
    auto n = parseMelodyText("1. `C4 D4/4 E4` (2 такта), r/8 G4.", &skipped);
    CHECK(skipped); REQUIRE(n.size() == 4);
    CHECK((n[1].dur == 480 && n[2].dur == 480 && n[3].pitch == 67 && n[3].start == 240 + 480 + 480 + 240));
    parseMelodyText("C4 D4 E4", &skipped); CHECK_FALSE(skipped);
    for (const char* bad : {"1 2 3 4 5", "0.5 0.25 1.0", "лист A4 и ещё A4", "a b c hello"}) { INFO(bad); CHECK_THROWS_AS(parseMelodyText(bad), JsonError); }
}
TEST_CASE("A take is complete when the loop has gone round") {
    const Notes one = demoThemes()[1].project.subject;      // two bars
    auto take = [](const Notes& src, int period, size_t count) { Notes n; for (size_t i = 0; i < count; ++i) { n.push_back(src[i % src.size()]); n.back().start += (int) (i / src.size()) * period; } return n; };
    CHECK_FALSE(loopCompleted(take(one, 2 * kBar, one.size() * 2 - 1)));
    CHECK_FALSE(loopCompleted(take(one, 2 * kBar, one.size() * 2)));
    CHECK(loopCompleted(take(one, 2 * kBar, one.size() * 2 + 1)));
    const Notes bar{{60, 0, 480}, {62, 480, 480}, {64, 960, 960}};
    CHECK_FALSE(loopCompleted(take(bar, kBar, 7)));             // could be a theme that starts with a repeated bar
    CHECK(loopCompleted(take(bar, kBar, 10)));
}
