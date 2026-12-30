#pragma once
#include "Json.h"
#include "Rules.h"
#include "Transform.h"
#include <map>

namespace fugue {

constexpr int kSchemaVersion = 2;
constexpr int kMaxVoices = 5;

enum class AnswerType { Tonal, Real };
enum class ModuleKind { Subject, Answer, Countersubject, Episode, Free, Cadence, Pedal, Stretto, Crab, Locked };
const char* moduleKindId(ModuleKind k);
const char* moduleKindRu(ModuleKind k);
const char* moduleShort(ModuleKind k);

struct LockedNote {
    int voice = 0; Note note;
    bool operator==(const LockedNote& o) const { return voice == o.voice && note == o.note; }
};

struct Settings {
    int voices = 3;
    Key key;
    AnswerType answer = AnswerType::Tonal;
    std::string plan = "P S";            // middle entries, see parsePlan
    int episodeBars = 1;                 // 0..2
    bool stretto = false;
    int strettoOffset = 2 * kPpq;        // ticks
    int strettoTranspose = 99;           // semitones, 99 = automatic
    bool pedal = false;
    bool strict = true;
    int density = 50;                    // 0..100
    int64_t seed = 1;
    int beamWidth = 48;
    RuleSet rules;
    std::vector<VoiceRange> ranges;      // empty = defaults for the number of voices
    std::map<int, Transformation> voiceTransforms;    // voice index -> transformation of its entries
    std::map<int, Transformation> entryTransforms;    // entry ordinal -> transformation, overrides the voice
    bool crabMode = false;
    int crabOffset = 0;                  // ticks, 0 = simultaneous start
    int crabInterval = 99;               // semitones, 99 = automatic
    bool operator==(const Settings& o) const;
};
std::vector<VoiceRange> defaultRanges(int voices);

struct Project {
    Notes subject;
    Notes countersubject;
    int subjectLength = 2 * kBar;
    int grid = kDefaultGrid;
    Settings settings;
    std::vector<LockedNote> locked;
    std::map<std::string, std::string> ui;
    bool operator==(const Project& o) const;
};

struct Module {
    ModuleKind kind = ModuleKind::Free;
    int voice = 0;
    int start = 0, length = 0;
    int entry = -1;                      // ordinal of the thematic entry
    std::string label;                   // S, A, CS, ...
    std::string formula;
    Notes notes;                         // absolute time
};

struct FugueResult {
    int voices = 0;
    int length = 0;
    int64_t seed = 0;
    std::vector<Module> modules;
    std::vector<KeyRegion> keys;
    std::vector<VoiceRange> ranges;      // ranges actually used (defaults may be widened for the theme)
    std::vector<Violation> violations;
    std::vector<std::string> warnings;   // relaxed requirements, dropped material etc.
    int64_t cost = 0;
    bool crab = false;
    int crabAxis = 0;
    double millis = 0;                   // diagnostic only, never serialised
    bool empty() const { return modules.empty(); }
    std::vector<Notes> voiceNotes() const;
};

Json toJson(const Project& p);
Json toJson(const FugueResult& r);
Project projectFromJson(const Json& j);          // throws JsonError
FugueResult resultFromJson(const Json& j);       // throws JsonError

struct Document { Project project; FugueResult result; bool hasResult = false; };
std::string saveDocument(const Document& d);
Document loadDocument(const std::string& text);  // throws JsonError; migrates older schema versions

} // namespace fugue
