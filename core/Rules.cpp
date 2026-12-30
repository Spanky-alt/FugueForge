#include "Rules.h"
#include <algorithm>
#include <cstdlib>

namespace fugue {

static const char* kIds[] = {"strongDissonance", "weakDissonance", "parallels", "hiddenPerfect", "leadingTone", "melodic", "range", "crossing", "cadence"};
static const char* kNames[] = {"Диссонанс на сильной доле", "Диссонанс без подготовки/разрешения", "Параллельные квинты/октавы",
    "Скрытые квинты/октавы", "Вводный тон не разрешён", "Недопустимый мелодический ход", "Выход за диапазон", "Перекрещивание голосов", "Каденция"};
const char* ruleId(Rule r) { return kIds[(int) r]; }
const char* ruleNameRu(Rule r) { return kNames[(int) r]; }

RuleSet RuleSet::free() {
    RuleSet r;
    for (Rule x : {Rule::WeakDissonance, Rule::HiddenPerfect, Rule::LeadingTone, Rule::Melodic}) r.on[(int) x] = false;
    r.allowTritoneLeap = true;
    return r;
}

Key keyAt(const std::vector<KeyRegion>& regions, int tick, const Key& fallback) {
    Key k = fallback;
    for (auto& r : regions) { if (r.start > tick) break; k = r.key; }
    return k;
}

namespace rules {

bool dissonant(int lower, int upper, bool lowerIsBass) {
    int ic = mod(std::abs(upper - lower), 12);
    if (ic == 1 || ic == 2 || ic == 10 || ic == 11) return true;
    return lowerIsBass && (ic == 5 || ic == 6);
}

bool melodicOk(int from, int to, const Key& key, const RuleSet& r) {
    int d = std::abs(to - from);
    if (d > r.maxLeap || d > 12 || d == 10 || d == 11) return false;
    if (d == 6 && !r.allowTritoneLeap) return false;
    // Augmented second between the lowered 6th and the raised 7th.
    if (d == 3 && hasMinorThird(key.mode)) {
        int lo = mod(std::min(from, to) - key.tonic, 12);
        if (lo == 8) return false;
    }
    return true;
}

static bool isStep(int a, int b) { int d = std::abs(a - b); return d == 1 || d == 2; }

bool justified(const Line& line, int k, int t) {
    const Ev& n = line[(size_t) k];
    bool prevAdj = k > 0 && line[(size_t) k - 1].end == n.start;
    bool nextAdj = k + 1 < (int) line.size() && line[(size_t) k + 1].start == n.end;
    if (n.start < t) {      // suspension: held into the dissonance, resolves down by step
        if (!nextAdj) return false;
        int d = n.pitch - line[(size_t) k + 1].pitch;
        return d == 1 || d == 2;
    }
    if (isStrongBeat(t) || n.dur() > kPpq || !prevAdj || !nextAdj) return false;
    int p = line[(size_t) k - 1].pitch, q = line[(size_t) k + 1].pitch;
    if (!isStep(p, n.pitch)) return false;
    if (isStep(n.pitch, q)) return true;
    // Cambiata: step down, third down, step up.
    if (p > n.pitch && (n.pitch - q == 3 || n.pitch - q == 4) && k + 2 < (int) line.size()) {
        auto& a = line[(size_t) k + 1]; auto& b = line[(size_t) k + 2];
        return b.start == a.end && (b.pitch - q == 1 || b.pitch - q == 2);
    }
    return false;
}

bool parallelPerfect(int a0, int a1, int b0, int b1) {
    int da = a1 - a0, db = b1 - b0;
    if (da == 0 || db == 0 || (da > 0) != (db > 0)) return false;
    int i0 = mod(a0 - b0, 12), i1 = mod(a1 - b1, 12);
    if (a0 < b0) i0 = mod(-i0, 12);
    if (a1 < b1) i1 = mod(-i1, 12);
    return i0 == i1 && (i0 == 0 || i0 == 7);
}

bool hiddenPerfect(int low0, int low1, int up0, int up1) {
    int dl = low1 - low0, du = up1 - up0;
    if (dl == 0 || du == 0 || (dl > 0) != (du > 0)) return false;
    int ic = mod(up1 - low1, 12);
    return (ic == 0 || ic == 7) && std::abs(du) > 2;
}

int noteAt(const Line& line, int tick) {
    auto it = std::upper_bound(line.begin(), line.end(), tick, [](int t, const Ev& e) { return t < e.start; });
    if (it == line.begin()) return -1;
    --it;
    return tick < it->end ? int(it - line.begin()) : -1;
}
} // namespace rules

std::vector<Violation> validate(const ValidationInput& in) {
    using namespace rules;
    std::vector<Violation> out;
    const int nv = (int) in.lines.size();
    auto add = [&](Rule r, int tick, int va, int pa, int vb, int pb, std::string text) {
        if (in.rules.enabled(r)) out.push_back({r, tick, va, vb, pa, pb, std::move(text)});
    };
    auto who = [](int v, int p) { return "голос " + std::to_string(v + 1) + " (" + pitchName(p) + ")"; };

    std::vector<int> attacks;
    for (auto& l : in.lines) for (auto& e : l) attacks.push_back(e.start);
    std::sort(attacks.begin(), attacks.end());
    attacks.erase(std::unique(attacks.begin(), attacks.end()), attacks.end());

    for (int v = 0; v < nv; ++v) {
        auto& l = in.lines[(size_t) v];
        for (size_t k = 0; k < l.size(); ++k) {
            auto& e = l[k];
            if (!in.ranges.empty() && (e.pitch < in.ranges[(size_t) v].lo || e.pitch > in.ranges[(size_t) v].hi))
                add(Rule::Range, e.start, v, e.pitch, -1, 0, who(v, e.pitch) + " выходит за диапазон");
            if (k == 0) continue;
            auto& p = l[k - 1];
            bool sameQuote = p.given && e.given && p.module == e.module;
            if (p.end == e.start && !sameQuote && !melodicOk(p.pitch, e.pitch, keyAt(in.keys, e.start, in.home), in.rules))
                add(Rule::Melodic, e.start, v, e.pitch, -1, 0, "ход " + pitchName(p.pitch) + "→" + pitchName(e.pitch) + " в голосе " + std::to_string(v + 1));
        }
    }

    std::vector<int> cur((size_t) nv);
    for (int t : attacks) {
        int bass = -1, top = -1, realBass = -1;
        for (int v = 0; v < nv; ++v) {
            cur[(size_t) v] = noteAt(in.lines[(size_t) v], t);
            if (cur[(size_t) v] < 0) continue;
            if (top < 0) top = v;
            realBass = v;
            if (!in.lines[(size_t) v][(size_t) cur[(size_t) v]].pedal) bass = v;
        }
        auto prevOf = [&](int v) -> const Ev* {
            int k = cur[(size_t) v];
            auto& l = in.lines[(size_t) v];
            if (k <= 0 || l[(size_t) k].start != t || t - l[(size_t) k - 1].end > kParallelGap) return nullptr;
            return &l[(size_t) k - 1];
        };
        for (int u = 0; u < nv; ++u) {
            if (cur[(size_t) u] < 0) continue;
            auto& a = in.lines[(size_t) u][(size_t) cur[(size_t) u]];
            for (int w = u + 1; w < nv; ++w) {
                if (cur[(size_t) w] < 0) continue;
                auto& b = in.lines[(size_t) w][(size_t) cur[(size_t) w]];
                if (a.start != t && b.start != t) continue;
                if (a.pitch < b.pitch)
                    add(Rule::Crossing, t, u, a.pitch, w, b.pitch, who(u, a.pitch) + " ниже, чем " + who(w, b.pitch));
                if (!a.pedal && !b.pedal && dissonant(b.pitch, a.pitch, in.conservative || w == bass)) {
                    bool ok = justified(in.lines[(size_t) u], cur[(size_t) u], t) || justified(in.lines[(size_t) w], cur[(size_t) w], t);
                    if (!ok) add(isStrongBeat(t) ? Rule::StrongDissonance : Rule::WeakDissonance, t, u, a.pitch, w, b.pitch,
                                 "диссонанс: " + who(u, a.pitch) + " и " + who(w, b.pitch));
                }
                auto* pa = prevOf(u); auto* pb = prevOf(w);
                if (!pa || !pb) continue;
                if (parallelPerfect(pa->pitch, a.pitch, pb->pitch, b.pitch))
                    add(Rule::Parallels, t, u, a.pitch, w, b.pitch, std::string("параллельные ") +
                        (mod(a.pitch - b.pitch, 12) ? "квинты" : "октавы") + ": голоса " + std::to_string(u + 1) + " и " + std::to_string(w + 1));
                else if (((u == top && w == realBass) || in.conservative) && hiddenPerfect(pb->pitch, b.pitch, pa->pitch, a.pitch))
                    add(Rule::HiddenPerfect, t, u, a.pitch, w, b.pitch, std::string("скрытая ") +
                        (mod(a.pitch - b.pitch, 12) ? "квинта" : "октава") + ": голоса " + std::to_string(u + 1) + " и " + std::to_string(w + 1));
            }
        }
        // Leading tone: must rise when the bass makes the authentic step V-I.
        if (realBass > 0) {
            auto& l = in.lines[(size_t) realBass];
            int k = cur[(size_t) realBass];
            Key key = keyAt(in.keys, t, in.home);
            if (k > 0 && l[(size_t) k].start == t && l[(size_t) k - 1].end == t && mod(l[(size_t) k].pitch - key.tonic, 12) == 0
                && mod(l[(size_t) k - 1].pitch - key.tonic, 12) == 7) {
                for (int v = 0; v < realBass; ++v) {
                    int c = cur[(size_t) v];
                    auto& m = in.lines[(size_t) v];
                    if (c <= 0 || m[(size_t) c].start != t || m[(size_t) c - 1].end != t) continue;
                    auto& p = m[(size_t) c - 1]; auto& e = m[(size_t) c];
                    if (mod(p.pitch - key.tonic, 12) != 11 || e.pitch == p.pitch + 1) continue;
                    if (p.module >= 0 && p.module == e.module) continue;                 // inside quoted material
                    if (v != top && e.pitch < p.pitch) continue;                         // inner voice may descend
                    add(Rule::LeadingTone, t, v, e.pitch, -1, 0, "вводный тон " + pitchName(p.pitch) + " в голосе " + std::to_string(v + 1) + " не идёт вверх");
                }
            }
        }
    }

    if (in.checkCadence) {
        const Line* low = nullptr; int lowV = -1, last = 0;
        for (int v = 0; v < nv; ++v) if (!in.lines[(size_t) v].empty()) { low = &in.lines[(size_t) v]; lowV = v; last = std::max(last, low->back().end); }
        bool ok = low && low->size() >= 2 && low->back().end == last && mod(low->back().pitch - in.home.tonic, 12) == 0
               && mod((*low)[low->size() - 2].pitch - in.home.tonic, 12) == 7;
        if (!ok) add(Rule::Cadence, low ? low->back().start : 0, std::max(0, lowV), low ? low->back().pitch : 0, -1, 0, "нет заключительного хода V–I в басу");
    }
    return out;
}

} // namespace fugue
