#include "Generator.h"
#include <algorithm>

namespace fugue {

// Compact notation: {pitch or 0 for a rest, sixteenths}.
static Demo make(const char* name, Key key, int voices, std::vector<std::pair<int, int>> n) {
    Demo d;
    d.name = name;
    int t = 0;
    for (auto& x : n) {
        int dur = x.second * kDefaultGrid;
        if (x.first) d.project.subject.push_back({x.first, t, dur, 96, false, -1});
        t += dur;
    }
    d.project.subjectLength = std::max(kPpq, ceilTo(t, kHalfBar));
    d.project.settings.key = key;
    d.project.settings.voices = voices;
    return d;
}

std::vector<Demo> demoThemes() {
    const Mode M = Mode::Major, m = Mode::Minor;
    std::vector<Demo> v;
    v.push_back(make("C-dur: спокойная", {0, M}, 3, {{60,4},{62,2},{64,2},{65,4},{64,2},{62,2},{67,4},{65,2},{64,2},{62,4},{60,4}}));
    v.push_back(make("a-moll: с квинтовым ходом", {9, m}, 3, {{69,4},{76,4},{72,2},{71,2},{69,4},{68,2},{69,2},{71,2},{68,2},{69,8}}));
    v.push_back(make("d-moll: строгая", {2, m}, 4, {{62,8},{69,8},{65,8},{62,8},{61,8},{62,4},{64,4},{65,10},{67,2},{65,2},{64,2}}));
    v.push_back(make("g-moll: моторная", {7, m}, 3, {{0,2},{67,1},{66,1},{67,2},{62,2},{63,2},{67,1},{66,1},{67,2},{69,2},{62,2},{67,1},{66,1},{67,2},{69,2},{60,1},{62,1},{63,4},{62,2}}));
    v.push_back(make("Хроматическая (a-moll)", {9, m}, 3, {{69,4},{68,4},{67,4},{66,4},{65,4},{64,4},{69,4},{0,4}}));
    v.push_back(make("G-dur: танцевальная", {7, M}, 3, {{67,2},{71,2},{74,2},{71,2},{72,2},{71,2},{69,2},{74,2},{71,2},{67,2},{69,2},{66,2},{67,4},{0,4}}));
    v.push_back(make("Дорийская", {2, Mode::Dorian}, 4, {{62,6},{64,2},{65,4},{67,4},{69,6},{71,2},{69,4},{67,4}}));
    // Mirror-symmetric consonances: the line and its retrograde an octave lower satisfy the strict rules.
    auto crab = make("Крабий канон: готовая линия", {0, M}, 2, {{72,4},{74,2},{76,2},{77,4},{76,4},{72,4},{69,4},{67,2},{69,2},{72,4}});
    crab.project.settings.crabMode = true;
    v.push_back(crab);
    return v;
}

} // namespace fugue
