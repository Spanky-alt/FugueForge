#pragma once
#include <juce_core/juce_core.h>
// Clipboard reading that waits for a moment if another program holds the clipboard (JUCE would report it as empty).
juce::File midiFileInClipboard();       // first MIDI file among the files copied in Explorer or Finder, or an empty File
juce::String textInClipboard();
