#pragma once
#include "Rules.h"
#include <cstdint>

namespace fugue {

// Platform-independent deterministic generator (splitmix64).
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed) {}
    uint64_t next();
    int below(int n) { return n <= 1 ? 0 : (int) (next() % (uint64_t) n); }
};
uint64_t hashMix(uint64_t a, uint64_t b, uint64_t c = 0);

struct Chord {
    int root = 0, type = 0;                 // 0 major, 1 minor, 2 diminished, 3 dominant seventh
    unsigned mask() const;                  // pitch-class bit set
};
struct ForcedChord { int start, end; Chord chord; };

// One chord per quarter note, Viterbi over the fixed material.
std::vector<Chord> planHarmony(const std::vector<Line>& fixed, const std::vector<KeyRegion>& keys, const Key& home,
                               int length, const std::vector<ForcedChord>& forced, uint64_t seed);

struct FillInput {
    const std::vector<Line>* lines = nullptr;       // line `voice` holds only its fixed notes
    int voice = 0;
    int step = kDefaultGrid;                        // solver resolution in ticks
    int length = 0;                                 // ticks
    std::vector<uint8_t> silent;                    // per step: voice must rest
    std::vector<uint8_t> rhythm;                    // per step: 1 = suggested attack
    std::vector<int8_t> contour;                    // per step: suggested direction of the attack
    const std::vector<Chord>* harmony = nullptr;    // per quarter
    const std::vector<KeyRegion>* keys = nullptr;
    Key home;
    RuleSet rules;
    VoiceRange range;
    int density = 50;
    int beam = 48;
    uint64_t seed = 0;
    // Invertible mode (countersubject): every other line is an alternative partner below the voice, at most
    // an octave away; fourths and fifths both count as dissonances so the pair can be inverted at the octave.
    bool invertible = false;
};
struct FillOutput { Line notes; int64_t cost = 0; };
FillOutput fillVoice(const FillInput& in);

} // namespace fugue
