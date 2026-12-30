#pragma once
#include "Theory.h"
#include <functional>

namespace fugue {

enum class Rule { StrongDissonance, WeakDissonance, Parallels, HiddenPerfect, LeadingTone, Melodic, Range, Crossing, Cadence, Count };
constexpr int kNumRules = (int) Rule::Count;
const char* ruleId(Rule r);
const char* ruleNameRu(Rule r);

struct VoiceRange { int lo = 36, hi = 84; };

struct RuleSet {
    bool on[kNumRules] = {true, true, true, true, true, true, true, true, true};
    int maxLeap = 12;
    bool allowTritoneLeap = false;
    bool enabled(Rule r) const { return on[(int) r]; }
    static RuleSet strict() { return {}; }
    static RuleSet free();
    bool operator==(const RuleSet& o) const {
        for (int i = 0; i < kNumRules; ++i) if (on[i] != o.on[i]) return false;
        return maxLeap == o.maxLeap && allowTritoneLeap == o.allowTritoneLeap;
    }
};

// Event of one voice as seen by the rules. Voice 0 is the highest one.
struct Ev {
    int pitch = 60, start = 0, end = 0;
    int module = -1;        // id of the fixed module the note belongs to, -1 for free counterpoint
    bool given = false;     // quoted theme: its own melodic intervals are the user's responsibility
    bool pedal = false;     // organ point: exempt from vertical dissonance rules
    int dur() const { return end - start; }
};
using Line = std::vector<Ev>;

struct KeyRegion { int start = 0; Key key; };
Key keyAt(const std::vector<KeyRegion>& regions, int tick, const Key& fallback);

struct Violation {
    Rule rule = Rule::StrongDissonance;
    int tick = 0;
    int voiceA = 0, voiceB = -1;
    int pitchA = 0, pitchB = 0;
    std::string text;
};

struct ValidationInput {
    std::vector<Line> lines;
    std::vector<VoiceRange> ranges;             // empty = no range check
    std::vector<KeyRegion> keys;
    Key home;
    RuleSet rules;
    bool checkCadence = false;
    // Treats the lower voice of every pair as the bass. A set of lines that is valid in this
    // sense stays valid whatever voices are later added below or between them.
    bool conservative = false;
};
std::vector<Violation> validate(const ValidationInput& in);

// Building blocks shared by the validator and the solver, so both judge by the same code.
namespace rules {
constexpr int kParallelGap = 240;   // a shorter rest does not hide consecutive fifths/octaves
bool dissonant(int lower, int upper, bool lowerIsBass);
bool melodicOk(int from, int to, const Key& key, const RuleSet& r);
// Does note k of the line, sounding at tick t, account for a dissonance (passing, neighbour, cambiata, suspension)?
bool justified(const Line& line, int k, int t);
bool parallelPerfect(int a0, int a1, int b0, int b1);
bool hiddenPerfect(int low0, int low1, int up0, int up1);
int noteAt(const Line& line, int tick);
}

} // namespace fugue
