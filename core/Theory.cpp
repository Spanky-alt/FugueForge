#include "Theory.h"
#include <algorithm>
#include <sstream>

namespace fugue {

static const int kScales[kNumModes][7] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10},
    {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10}};

const int* scaleOf(Mode m) { return kScales[(int) m]; }
bool hasMinorThird(Mode m) { return scaleOf(m)[2] == 3; }

bool inScale(int pitch, const Key& k) {
    int pc = mod(pitch - k.tonic, 12);
    for (int i = 0; i < 7; ++i) if (scaleOf(k.mode)[i] == pc) return true;
    return false;
}

Degree toDegree(int pitch, const Key& k) {
    int rel = pitch - k.tonic, oct = floorDiv(rel, 12), pc = mod(rel, 12);
    const int* s = scaleOf(k.mode);
    for (int i = 6; i >= 0; --i)
        if (s[i] <= pc) return {oct * 7 + i, pc - s[i]};
    return {oct * 7, pc};
}

int fromDegree(Degree d, const Key& k) {
    return k.tonic + floorDiv(d.step, 7) * 12 + scaleOf(k.mode)[mod(d.step, 7)] + d.alt;
}

Key areaKey(const Key& home, Area a) {
    bool minor = hasMinorThird(home.mode);
    Key rel{mod(home.tonic + (minor ? 3 : 9), 12), minor ? Mode::Major : Mode::Minor};
    switch (a) {
        case Area::Tonic: return home;
        case Area::Dominant: return {mod(home.tonic + 7, 12), home.mode};
        case Area::Subdominant: return {mod(home.tonic + 5, 12), home.mode};
        case Area::Relative: return rel;
        case Area::RelDominant: return {mod(rel.tonic + 7, 12), rel.mode};
        case Area::RelSubdominant: return {mod(rel.tonic + 5, 12), rel.mode};
    }
    return home;
}

static const char* kAreaTokens[] = {"T", "D", "S", "P", "DP", "SP"};
std::string areaToken(Area a) { return kAreaTokens[(int) a]; }

bool parsePlan(const std::string& text, std::vector<Area>& out, std::string& error) {
    out.clear();
    std::string clean = text;
    for (char& c : clean) if (c == ',' || c == ';' || c == '-' || c == '>') c = ' ';
    std::istringstream in(clean);
    std::string tok;
    while (in >> tok) {
        int found = -1;
        for (int i = 0; i < 6; ++i) if (tok == kAreaTokens[i]) found = i;
        if (found < 0) {
            error = "План проведений: неизвестное обозначение «" + tok + "». Допустимы T, D, S, P, DP, SP.";
            return false;
        }
        out.push_back((Area) found);
    }
    if (out.size() > 8) { error = "План проведений: не больше 8 проведений."; return false; }
    return true;
}

Notes mapToKey(const Notes& in, const Key& from, const Key& to) {
    Notes out = in;
    int shift = mod(to.tonic - from.tonic, 12);
    if (from.mode == to.mode) {
        for (auto& n : out) n.pitch += shift;
        return out;
    }
    Key target{0, to.mode};
    bool toMinor = hasMinorThird(to.mode) && !hasMinorThird(from.mode);
    bool toMajor = !hasMinorThird(to.mode) && hasMinorThird(from.mode);
    std::vector<Degree> deg;
    for (auto& n : in) deg.push_back(toDegree(n.pitch - from.tonic, Key{0, from.mode}));
    for (size_t i = 0; i < out.size(); ++i) {
        Degree d = deg[i];
        int s = mod(d.step, 7);
        if (toMajor && (s == 5 || s == 6) && d.alt == 1) d.alt = 0;              // raised 6/7 are natural in major
        if (toMinor && s == 6 && d.alt == 0 && scaleOf(to.mode)[6] == 10) d.alt = 1;   // keep the leading tone
        if (toMinor && s == 5 && d.alt == 0 && scaleOf(to.mode)[5] == 8) {       // avoid the augmented second 6-7
            bool nearSeventh = (i > 0 && deg[i - 1].step == d.step + 1) || (i + 1 < deg.size() && deg[i + 1].step == d.step + 1);
            if (nearSeventh) d.alt = 1;
        }
        out[i].pitch = fromDegree(d, target) + from.tonic + shift;
    }
    return out;
}

std::string pitchName(int p) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return std::string(names[mod(p, 12)]) + std::to_string(floorDiv(p, 12) - 1);
}
const char* modeId(Mode m) {
    static const char* n[] = {"major", "minor", "dorian", "phrygian", "lydian", "mixolydian"};
    return n[(int) m];
}
const char* modeNameRu(Mode m) {
    static const char* n[] = {"мажор", "минор", "дорийский", "фригийский", "лидийский", "миксолидийский"};
    return n[(int) m];
}
std::string keyName(const Key& k) {
    std::string p = pitchName(60 + k.tonic);
    p.pop_back();
    return p + " " + modeNameRu(k.mode);
}

void sortNotes(Notes& n) {
    std::stable_sort(n.begin(), n.end(), [](const Note& a, const Note& b) {
        return a.start != b.start ? a.start < b.start : a.pitch < b.pitch;
    });
}
int lineEnd(const Notes& n) { int e = 0; for (auto& x : n) e = std::max(e, x.end()); return e; }
int quantize(int tick, int grid) { return grid <= 1 ? tick : floorDiv(tick + grid / 2, grid) * grid; }

bool normalizeMono(Notes& n) {
    sortNotes(n);
    Notes out;
    bool changed = false;
    for (auto& x : n) {
        if (!out.empty() && out.back().start == x.start) { out.back() = x; changed = true; continue; }
        if (!out.empty() && out.back().end() > x.start) { out.back().dur = x.start - out.back().start; changed = true; }
        out.push_back(x);
    }
    n = std::move(out);
    return changed;
}

} // namespace fugue
