#pragma once
#include "Model.h"

namespace fugue {

// Notes as text: "C4 D4/8 F#4/4. r/8 Bb3/16". The number after "/" is the note value and stays in force for the
// following notes (initially 1/8), "." lengthens by half, "r" or "-" is a rest. C4 is MIDI note 60.
// Also understood: H for B natural, sharp and flat signs, Russian note names (до ре ми, диез, бемоль), MIDI numbers 24-108.
// Throws JsonError with a readable message.
// If the text as a whole is not a melody but holds at least three notes with octave numbers ("1. C4, D4 (bar 1) E4"),
// those are taken and `skipped` is set.
Notes parseMelodyText(const std::string& text, bool* skipped = nullptr);

// Clipboard format for copying notes inside the plugin and between its instances.
std::string notesToClipboard(const Notes& n);
bool notesFromClipboard(const std::string& text, Notes& out);   // false if the text is something else

// Best matching major or minor key, weighted by duration, with emphasis on the first and the last note.
Key detectKey(const Notes& n);

// Turns arbitrary imported notes into a line for the sequencer: starts in the first bar, sits on the grid,
// is monophonic (the top note of a chord stays), at most 16 bars long and inside C1-C7.
struct PreparedMelody { Notes notes; int length = 0; bool reduced = false; };
PreparedMelody prepareMelody(Notes n, int grid);

// A looped clip recorded over several passes: keeps the first pass. Expects notes on the grid, starting in bar 1.
// Trims only if everything after the first pass repeats it and at least one whole pass was repeated.
bool trimRepeats(Notes& n);

// True once a recording has clearly gone round: two passes and the start of the third, or three and a fourth for a
// one-bar loop. Stricter than trimRepeats, because a theme may well begin with a repeated bar.
bool loopCompleted(Notes n);

} // namespace fugue
