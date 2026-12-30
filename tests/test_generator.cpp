#include "Generator.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <algorithm>
using namespace fugue;

static Project proj(Key k, std::vector<std::pair<int, int>> n) {
    Project p; int t = 0;
    for (auto& x : n) { if (x.first) p.subject.push_back({x.first, t, x.second * 120}); t += x.second * 120; }
    p.subjectLength = std::max(480, ceilTo(t, 480)); p.settings.key = k;
    return p;
}
static std::vector<Project> themes() {
    std::vector<Project> v;
    for (auto& d : demoThemes()) { d.project.settings.crabMode = false; v.push_back(d.project); }
    const Mode M = Mode::Major, m = Mode::Minor;
    v.push_back(proj({0, M}, {{60,4},{72,4},{64,4},{76,4},{59,4},{69,4},{62,4},{60,4}}));                 // wild leaps
    v.push_back(proj({4, m}, {{64,4},{70,4},{65,4},{71,4}}));                                              // tritones, one bar
    v.push_back(proj({0, M}, {{60,4}}));                                                                   // a single note
    v.push_back(proj({5, M}, {{65,16},{67,8},{69,8},{70,16},{69,8},{67,8},{65,12},{0,4},{64,16},{65,16}}));  // long
    v.push_back(proj({10, M}, {{70,1},{72,1},{74,1},{75,1},{77,1},{79,1},{81,1},{82,1},{81,1},{79,1},{77,1},{75,1},{74,1},{72,1},{70,2}}));  // running
    v.push_back(proj({0, m}, {{60,3},{61,1},{62,3},{63,1},{64,3},{65,1},{66,2},{67,2}}));                  // chromatic, dotted
    v.push_back(proj({0, M}, {{0,2},{67,2},{69,2},{71,2},{72,4}}));                                        // upbeat, three beats and more
    return v;
}
static std::string dump(const FugueResult& r) { return toJson(r).dump(); }
static std::string describe(const FugueResult& r) {
    std::string s;
    for (auto& v : r.violations) s += std::to_string(v.tick) + ": " + ruleId(v.rule) + " " + v.text + "\n";
    return s;
}

// One test case per number of voices so that CTest runs them in parallel.
static void strictFor(int voices) {
    int i = 0;
    for (auto p : themes()) for (int64_t seed : {1, 2, 3}) {
        p.settings.voices = voices; p.settings.seed = seed;
        auto r = generateFugue(p);
        INFO("theme " << i << " seed " << seed << "\n" << describe(r));
        CHECK(r.violations.empty());
        CHECK(r.millis < 5000);
        int entries = 0;
        for (auto& m : r.modules) entries += m.entry >= 0;
        CHECK(entries >= voices + 3);
        for (auto& v : r.voiceNotes()) { CHECK_FALSE(v.empty()); for (size_t k = 1; k < v.size(); ++k) CHECK(v[k - 1].end() <= v[k].start); }
        i += seed == 3;
    }
}
TEST_CASE("Strict fugue, 2 voices") { strictFor(2); }
TEST_CASE("Strict fugue, 3 voices") { strictFor(3); }
TEST_CASE("Strict fugue, 4 voices") { strictFor(4); }
TEST_CASE("Strict fugue, 5 voices") { strictFor(5); }

static void optionsFor(int voices) {
    for (auto& d : demoThemes()) for (int k = 0; k < 6; ++k) {
        auto p = d.project;
        auto& s = p.settings;
        s.crabMode = false; s.voices = voices; s.seed = 10 + k;
        s.stretto = k % 2 == 0; s.pedal = k % 3 == 0; s.density = k * 20; s.episodeBars = k % 3;
        s.answer = k % 2 ? AnswerType::Real : AnswerType::Tonal;
        s.plan = std::vector<std::string>{"D P S T", "", "P", "SP DP", "T D", "S S"}[(size_t) k];
        if (k == 1) s.voiceTransforms[0] = {{{OpKind::I}}, PitchMode::Diatonic};
        if (k == 2) s.entryTransforms[1] = {{{OpKind::R}}};
        if (k == 3) s.voiceTransforms[1] = {{{OpKind::Scale, 2, 1}}};
        if (k == 4) s.voiceTransforms[0] = {{{OpKind::Scale, 1, 2}}};
        if (k == 5) s.voiceTransforms[1] = {{{OpKind::I}, {OpKind::R}, {OpKind::T, 7}}};
        auto r = generateFugue(p);
        INFO(d.name << " variant " << k << "\n" << describe(r));
        CHECK(r.violations.empty());
        CHECK(r.millis < 5000);
    }
}
TEST_CASE("Options and transformations, 2 voices") { optionsFor(2); }
TEST_CASE("Options and transformations, 3 voices") { optionsFor(3); }
TEST_CASE("Options and transformations, 4 voices") { optionsFor(4); }
TEST_CASE("Options and transformations, 5 voices") { optionsFor(5); }

TEST_CASE("Determinism: same seed, same JSON; other seed, other fugue") {
    auto p = demoThemes()[2].project;
    auto a = dump(generateFugue(p));
    CHECK(a == dump(generateFugue(p)));
    p.settings.seed = 2;
    CHECK(a != dump(generateFugue(p)));
}
TEST_CASE("The theme is quoted exactly in the exposition") {
    auto p = demoThemes()[0].project;
    auto r = generateFugue(p);
    auto it = std::find_if(r.modules.begin(), r.modules.end(), [](auto& m) { return m.entry == 0; });
    REQUIRE(it != r.modules.end());
    REQUIRE(it->notes.size() == p.subject.size());
    int shift = it->notes[0].pitch - p.subject[0].pitch;
    CHECK(shift % 12 == 0);
    for (size_t i = 0; i < p.subject.size(); ++i) { CHECK(it->notes[i].pitch == p.subject[i].pitch + shift); CHECK(it->notes[i].src == (int) i); }
}
TEST_CASE("Voices are not left empty") {
    for (auto& d : demoThemes()) for (int v = 2; v <= 4; ++v) {
        auto p = d.project; p.settings.crabMode = false; p.settings.voices = v;
        auto r = generateFugue(p);
        int k = 0;
        for (auto& l : r.voiceNotes()) {
            int first = l.front().start, s = 0;
            for (auto& n : l) s += n.dur;
            INFO(d.name << " voices " << v << " voice " << k++);
            CHECK(s * 100 / (r.length - first) >= 50);
        }
    }
}
TEST_CASE("Locked notes survive regeneration") {
    auto p = demoThemes()[0].project;
    auto r = generateFugue(p);
    const Module* free = nullptr;
    for (auto& m : r.modules) if (m.kind == ModuleKind::Free && m.notes.size() > 2) free = &m;
    REQUIRE(free);
    auto n = free->notes[1];
    p.locked.push_back({free->voice, n});
    auto again = generateFugue(p);
    for (auto& v : again.violations) CHECK((v.tick >= n.start && v.tick <= n.end()));     // only the locked spot may be rough
    bool found = false;
    const auto all = again.voiceNotes();
    for (auto& x : all[(size_t) free->voice]) found |= x.start == n.start && x.pitch == n.pitch && x.dur == n.dur && x.locked;
    std::string w; for (auto& x : again.warnings) w += x + "\n";
    INFO(w << "voice " << free->voice << " start " << n.start << " dur " << n.dur << " pitch " << n.pitch << " cost " << again.cost);
    CHECK(found);
}
TEST_CASE("Problems are reported, not hidden") {
    CHECK_THROWS_AS(generateFugue(Project{}), GenerationError);
    CHECK_THROWS_AS(generateCrab(Project{}), GenerationError);
    auto wide = proj({0, Mode::Major}, {{40,4},{52,4},{64,4},{76,4}});       // three octaves fit no voice
    auto r = generateFugue(wide);
    CHECK_FALSE(r.violations.empty());
    CHECK_FALSE(r.warnings.empty());
    for (auto& v : r.violations) CHECK(v.rule == Rule::Range);
    std::atomic<bool> stop{true};
    CHECK_THROWS_AS(generateFugue(demoThemes()[0].project, {2, &stop}), GenerationError);
}
TEST_CASE("Crab canon: the follower is the exact retrograde and obeys the rules") {
    auto p = demoThemes().back().project;
    auto r = generateCrab(p);
    INFO(describe(r));
    CHECK(r.violations.empty());
    REQUIRE(r.modules.size() == 2);
    auto expected = retrograde(r.modules[0].notes, p.subjectLength);
    auto& f = r.modules[1].notes;
    REQUIRE(f.size() == expected.size());
    int shift = f[0].pitch - expected[0].pitch, off = r.modules[1].start;
    CHECK(shift % 12 == 0);
    for (size_t i = 0; i < f.size(); ++i) {
        CHECK(f[i].pitch == expected[i].pitch + shift); CHECK(f[i].start == expected[i].start + off); CHECK(f[i].dur == expected[i].dur);
    }
}
TEST_CASE("Crab canon on arbitrary lines never fails silently") {
    for (auto p : themes()) for (int off : {0, 960}) {
        p.settings.crabOffset = off;
        auto r = generateCrab(p);
        CHECK(r.violations.empty() == std::none_of(r.warnings.begin(), r.warnings.end(), [](auto& w) { return w.find("не образует") != std::string::npos; }));
    }
}
