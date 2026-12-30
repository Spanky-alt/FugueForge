#include "Generator.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace fugue {

// The leader is the drawn line; the follower is its retrograde, possibly transposed, octave-shifted,
// inverted or displaced. Candidates are ranked by rule violations, then by distance from the plain R.
FugueResult generateCrab(const Project& p) {
    const auto t0 = std::chrono::steady_clock::now();
    const Settings& s = p.settings;
    Notes lead = p.subject;
    std::vector<std::string> warnings;
    if (normalizeMono(lead)) warnings.push_back("Наложения нот в линии устранены: линия канона одноголосная.");
    lead.erase(std::remove_if(lead.begin(), lead.end(), [&](const Note& n) { return n.start >= p.subjectLength; }), lead.end());
    if (lead.empty()) throw GenerationError("Линия пуста: нарисуйте хотя бы одну ноту.");
    const int L = p.subjectLength;
    for (size_t i = 0; i < lead.size(); ++i) { lead[i].src = (int) i; lead[i].locked = false; lead[i].dur = std::min(lead[i].dur, L - lead[i].start); }

    struct Cand { Transformation t; int offset; int penalty; };
    std::vector<Cand> cands;
    const bool autoInterval = s.crabInterval == 99;
    std::vector<int> offsets{s.crabOffset};
    for (int d = 0; d <= L; d += kPpq) if (d != s.crabOffset) offsets.push_back(d);
    for (int off : offsets) {
        const int offPenalty = off == s.crabOffset ? 0 : 200 + std::abs(off - s.crabOffset) / 48;
        for (bool inv : {false, true}) {
            auto add = [&](PitchMode mode, int amount, int pen) {
                Transformation t; t.mode = mode;
                if (inv) t.ops.push_back({OpKind::I});
                t.ops.push_back({OpKind::R});
                if (amount) t.ops.push_back({OpKind::T, amount, 1});
                cands.push_back({t, off, pen + offPenalty + (inv ? 60 : 0)});
            };
            for (int a = -24; a <= 24; ++a) {
                if (!autoInterval && mod(a - s.crabInterval, 12) == 0) add(PitchMode::Chromatic, a, a == s.crabInterval ? 0 : 10 + std::abs(a - s.crabInterval) / 12);
                else add(PitchMode::Chromatic, a, (autoInterval ? 0 : 100) + (a % 12 == 0 ? 1 : a % 12 == 7 || a % 12 == -5 ? 4 : 30) + std::abs(a) / 12);
            }
            for (int a = -14; a <= 14; ++a) if (a % 7) add(PitchMode::Diatonic, a, (autoInterval ? 0 : 100) + 12 + std::abs(a) / 7);
        }
    }

    auto build = [&](const Cand& c) {
        FugueResult r;
        r.voices = 2; r.crab = true; r.seed = s.seed;
        r.length = std::max(L, c.offset + L);
        r.crabAxis = r.length / 2;
        r.keys = {{0, s.key}};
        TransformContext ctx; ctx.key = s.key; ctx.length = L;
        Notes f = apply(c.t, lead, ctx);
        for (auto& n : f) n.start += c.offset;
        auto mean = [](const Notes& n) { int x = 0; for (auto& e : n) x += e.pitch; return x * 100 / (int) n.size(); };
        const bool leadOnTop = mean(lead) >= mean(f);
        Module a, b;
        a.kind = b.kind = ModuleKind::Crab;
        a.voice = leadOnTop ? 0 : 1; b.voice = 1 - a.voice;
        a.length = b.length = L; b.start = c.offset;
        a.entry = 0; b.entry = 1;
        a.label = "S →"; b.label = tag(c.t) + " ←";
        a.formula = "S"; b.formula = formula(c.t);
        a.notes = lead; b.notes = f;
        r.modules = {a, b};
        return r;
    };
    int64_t bestCost = INT64_MAX;
    const Cand* best = nullptr;
    for (auto& c : cands) {
        if (c.penalty >= bestCost) continue;        // violations only add to the cost
        FugueResult r = build(c);
        bool inMidi = true;
        for (auto& n : r.modules[1].notes) inMidi &= n.pitch >= 0 && n.pitch <= 127;
        if (!inMidi) continue;
        int64_t cost = (int64_t) validateResult(r, s).size() * 1000 + c.penalty;
        if (cost < bestCost) { bestCost = cost; best = &c; }
    }
    if (!best) throw GenerationError("Для этой линии нет партнёра в пределах MIDI-диапазона.");
    FugueResult r = build(*best);
    r.cost = bestCost;
    r.violations = validateResult(r, s);
    if (best->offset != s.crabOffset) warnings.push_back("Сдвиг вступления изменён на " + std::to_string(best->offset / kPpq) + " дол.: при заданном нарушений больше.");
    if (!autoInterval) {
        int got = 0;
        for (auto& o : best->t.ops) if (o.kind == OpKind::T) got = o.a;
        if (got != s.crabInterval || best->t.mode != PitchMode::Chromatic)
            warnings.push_back("Интервал изменён: при заданном нарушений больше.");
    }
    if (best->t.ops.front().kind == OpKind::I) warnings.push_back("Вместо точного ракохода R взята ракоходная инверсия: она даёт меньше нарушений.");
    if (!r.violations.empty())
        warnings.push_back("Эта линия не образует чистого крабьего канона: у лучшего варианта нарушений правил — " + std::to_string(r.violations.size()) + ". Исправьте отмеченные места линии.");
    r.warnings = warnings;
    r.millis = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

} // namespace fugue
