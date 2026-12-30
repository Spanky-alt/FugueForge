#pragma once
// Moves the process to a window station of its own, whose clipboard is separate from the user's.
// Must run before any window exists. The other functions refuse to work unless that succeeded.
bool isolateClipboard();
bool putTextOnClipboard(const wchar_t*);
bool putFileOnClipboard(const wchar_t* path);
void holdClipboard(int milliseconds);       // another thread keeps it open; returns once it does
int letterKeyInRussianLayout(char letter);  // key code JUCE derives for this key, 0 if the layout is not installed
