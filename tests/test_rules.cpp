#include "Rules.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
using namespace fugue;

using P = std::vector<std::pair<int, int>>;     // pitch (0 = rest), ticks
static Line line(const P& p) {
    Line l; int t = 0;
    for (auto& x : p) { if (x.first) l.push_back({x.first, t, t + x.second}); t += x.second; }
    return l;
}
static std::vector<Violation> check(std::vector<Line> l, std::vector<VoiceRange> r = {}, bool cadence = false) {
    ValidationInput in; in.lines = std::move(l); in.ranges = std::move(r); in.checkCadence = cadence;
    return validate(in);
}
static bool has(const std::vector<Violation>& v, Rule r) { return std::any_of(v.begin(), v.end(), [&](auto& x) { return x.rule == r; }); }

TEST_CASE("Parallel fifths and octaves") {
    CHECK(has(check({line({{67, 480}, {69, 480}}), line({{60, 480}, {62, 480}})}), Rule::Parallels));
    CHECK(has(check({line({{72, 480}, {74, 480}}), line({{60, 480}, {62, 480}})}), Rule::Parallels));
    CHECK(has(check({line({{67, 360}, {0, 120}, {69, 480}}), line({{60, 480}, {62, 480}})}), Rule::Parallels));    // a short rest does not help
    CHECK_FALSE(has(check({line({{64, 480}, {65, 480}}), line({{60, 480}, {62, 480}})}), Rule::Parallels));
    CHECK_FALSE(has(check({line({{67, 480}, {67, 480}}), line({{60, 480}, {60, 480}})}), Rule::Parallels));
}
TEST_CASE("Hidden perfect intervals in the outer voices") {
    CHECK(has(check({line({{64, 480}, {69, 480}}), line({{60, 480}, {62, 480}})}), Rule::HiddenPerfect));           // leap
    CHECK_FALSE(has(check({line({{67, 480}, {69, 480}}), line({{59, 480}, {62, 480}})}), Rule::HiddenPerfect));     // step
    CHECK_FALSE(has(check({line({{76, 960}}), line({{64, 480}, {69, 480}}), line({{60, 480}, {62, 480}})}), Rule::HiddenPerfect));
}
TEST_CASE("Dissonance on strong and weak beats") {
    CHECK(has(check({line({{62, 480}}), line({{60, 480}})}), Rule::StrongDissonance));
    CHECK(has(check({line({{65, 480}}), line({{60, 480}})}), Rule::StrongDissonance));                              // fourth above the bass
    CHECK(check({line({{69, 480}}), line({{64, 480}}), line({{57, 480}})}).empty());                                // fourth between upper voices
    CHECK(check({line({{64, 240}, {65, 240}, {67, 480}}), line({{60, 960}})}).empty());                             // passing
    CHECK(check({line({{64, 240}, {65, 240}, {64, 480}}), line({{60, 960}})}).empty());                             // neighbour
    CHECK(has(check({line({{69, 240}, {65, 240}, {64, 480}}), line({{60, 960}})}), Rule::WeakDissonance));          // reached by leap
}
TEST_CASE("Suspension must resolve down by step") {
    auto low = line({{57, 960}, {62, 960}});
    CHECK(check({line({{0, 480}, {72, 960}, {71, 480}}), low}).empty());
    CHECK(has(check({line({{0, 480}, {72, 960}, {74, 480}}), low}), Rule::StrongDissonance));
}
TEST_CASE("Range, crossing, melody") {
    CHECK(has(check({line({{90, 480}}), line({{60, 480}})}, {{60, 81}, {48, 69}}), Rule::Range));
    CHECK(has(check({line({{60, 480}}), line({{64, 480}})}), Rule::Crossing));
    CHECK(has(check({line({{60, 480}, {66, 480}})}), Rule::Melodic));
    CHECK(has(check({line({{60, 480}, {74, 480}})}), Rule::Melodic));
    CHECK(check({line({{60, 480}, {72, 480}})}).empty());
}
TEST_CASE("Leading tone and cadence") {
    CHECK(has(check({line({{71, 960}, {67, 960}}), line({{55, 960}, {60, 960}})}), Rule::LeadingTone));
    CHECK(check({line({{71, 960}, {72, 960}}), line({{55, 960}, {60, 960}})}, {}, true).empty());
    CHECK(has(check({line({{71, 960}, {72, 960}}), line({{53, 960}, {60, 960}})}, {}, true), Rule::Cadence));
}
TEST_CASE("A disabled rule is not reported") {
    ValidationInput in; in.lines = {line({{67, 480}, {69, 480}}), line({{60, 480}, {62, 480}})};
    in.rules.on[(int) Rule::Parallels] = false;
    CHECK_FALSE(has(validate(in), Rule::Parallels));
}
