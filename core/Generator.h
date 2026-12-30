#pragma once
#include "Model.h"
#include <atomic>

namespace fugue {

struct GenerationError : std::runtime_error { using std::runtime_error::runtime_error; };

struct GenerateOptions {
    int attempts = 2;                       // independent variants; the cheapest valid one wins
    const std::atomic<bool>* cancel = nullptr;
};

// Deterministic: the same project always yields the same result. Throws GenerationError with a readable message.
FugueResult generateFugue(const Project& p, const GenerateOptions& o = {});
// Crab canon for the subject, see docs/ALGORITHM.md.
FugueResult generateCrab(const Project& p);
FugueResult generate(const Project& p, const GenerateOptions& o = {});      // dispatches on settings.crabMode

Notes realAnswer(const Notes& subject);
Notes tonalAnswer(const Notes& subject, const Key& key);

// Re-runs the full validator on a finished result.
std::vector<Violation> validateResult(const FugueResult& r, const Settings& s);
std::vector<Line> toLines(const FugueResult& r);

struct Demo { std::string name; Project project; };
std::vector<Demo> demoThemes();

} // namespace fugue
