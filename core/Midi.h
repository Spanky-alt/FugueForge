#pragma once
#include "Model.h"
#include <cstdint>

namespace fugue {

struct MidiTrack { std::string name; Notes notes; };
struct MidiFile { int format = 1; int ppq = kPpq; double bpm = 120; std::vector<MidiTrack> tracks; };

std::vector<uint8_t> writeMidi(const MidiFile& f);
MidiFile readMidi(const std::vector<uint8_t>& data);     // throws std::runtime_error; ticks are converted to kPpq
MidiFile fugueToMidi(const FugueResult& r, double bpm);

} // namespace fugue
