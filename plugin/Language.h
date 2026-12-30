#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Lang.h"

// The chosen interface language belongs to the user, not to a project: one small file shared by all instances.
juce::File& languageFile();             // replaceable so that the checks never touch the user's choice
void loadLanguage();                    // once per process; without a saved choice follows the system
bool chooseLanguage(fugue::Lang);       // false if the choice could not be saved
