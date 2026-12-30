#pragma once
#include <string>
#include <vector>

namespace fugue {

constexpr int kPpq = 480;
constexpr int kBar = 4 * kPpq;
constexpr int kHalfBar = 2 * kPpq;
constexpr int kDefaultGrid = kPpq / 4;

inline int mod(int a, int b) { int r = a % b; return r < 0 ? r + b : r; }
inline int floorDiv(int a, int b) { return (a - mod(a, b)) / b; }
inline int ceilTo(int a, int b) { return floorDiv(a + b - 1, b) * b; }
inline bool isStrongBeat(int tick) { return mod(tick, kHalfBar) == 0; }

struct Note {
    int pitch = 60;
    int start = 0;
    int dur = kDefaultGrid;
    int velocity = 90;
    bool locked = false;
    int src = -1;       // index of the originating theme note, -1 if none
    int end() const { return start + dur; }
    bool operator==(const Note& o) const {
        return pitch == o.pitch && start == o.start && dur == o.dur && velocity == o.velocity && locked == o.locked && src == o.src;
    }
};
using Notes = std::vector<Note>;

enum class Mode { Major, Minor, Dorian, Phrygian, Lydian, Mixolydian };
constexpr int kNumModes = 6;

struct Key {
    int tonic = 0;                // pitch class 0..11
    Mode mode = Mode::Major;
    bool operator==(const Key& o) const { return tonic == o.tonic && mode == o.mode; }
};

const int* scaleOf(Mode m);       // 7 semitone offsets
bool hasMinorThird(Mode m);
bool inScale(int pitch, const Key& k);

struct Degree { int step = 0; int alt = 0; };   // step counts scale steps from MIDI 0-based tonic, alt in semitones
Degree toDegree(int pitch, const Key& k);
int fromDegree(Degree d, const Key& k);

// Related key areas used by the entry plan.
enum class Area { Tonic, Dominant, Subdominant, Relative, RelDominant, RelSubdominant };
Key areaKey(const Key& home, Area a);
bool parsePlan(const std::string& text, std::vector<Area>& out, std::string& error);
std::string areaToken(Area a);

// Moves a line into another key: chromatic if the modes match, by scale degree otherwise.
Notes mapToKey(const Notes& in, const Key& from, const Key& to);

std::string pitchName(int pitch);
std::string keyName(const Key& k);
const char* modeId(Mode m);
const char* modeNameRu(Mode m);

void sortNotes(Notes& n);
int lineEnd(const Notes& n);
int quantize(int tick, int grid);
// Makes a line monophonic (trims overlaps, keeps the upper of simultaneous notes). Returns true if changed.
bool normalizeMono(Notes& n);

} // namespace fugue
