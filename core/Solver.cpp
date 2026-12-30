#include "Solver.h"
#include <algorithm>
#include <cstdlib>
#include <unordered_map>

namespace fugue {

uint64_t Rng::next() {
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
uint64_t hashMix(uint64_t a, uint64_t b, uint64_t c) { Rng r(a * 0x100000001B3ull ^ (b + 0x51ED27) * 0xC2B2AE3D27D4EB4Full ^ (c + 0x7F4A7) * 0x165667B19E3779F9ull); return r.next(); }

unsigned Chord::mask() const {
    static const int t[4][4] = {{0, 4, 7, 7}, {0, 3, 7, 7}, {0, 3, 6, 6}, {0, 4, 7, 10}};
    unsigned m = 0;
    for (int i : t[type]) m |= 1u << mod(root + i, 12);
    return m;
}

std::vector<Chord> planHarmony(const std::vector<Line>& fixed, const std::vector<KeyRegion>& keys, const Key& home,
                               int length, const std::vector<ForcedChord>& forced, uint64_t seed) {
    const int beats = std::max(1, (length + kPpq - 1) / kPpq);
    constexpr int N = 48, kInf = 1 << 28;
    std::vector<int> cost((size_t) N, 0), nextCost((size_t) N);
    std::vector<uint8_t> from((size_t) beats * N);
    static const int degreePref[7] = {0, 3, 8, 2, 0, 4, 6};
    for (int b = 0; b < beats; ++b) {
        const int t0 = b * kPpq, t1 = t0 + kPpq;
        const Key key = keyAt(keys, t0, home);
        const bool minor = hasMinorThird(key.mode);
        int weight[12] = {};
        for (auto& l : fixed)
            for (auto it = std::lower_bound(l.begin(), l.end(), t0, [](const Ev& e, int t) { return e.end <= t; }); it != l.end() && it->start < t1; ++it) {
                int ov = std::min(it->end, t1) - std::max(it->start, t0);
                weight[mod(it->pitch, 12)] += ov / 40 + (it->start <= t0 ? 8 : 0);
            }
        const Chord* force = nullptr;
        for (auto& f : forced) if (f.start <= t0 && t0 < f.end) force = &f.chord;
        for (int c = 0; c < N; ++c) {
            Chord ch{c / 4, c % 4};
            int e = 0;
            if (force) e = (force->root == ch.root && force->type == ch.type) ? 0 : 1 << 20;
            else {
                unsigned m = ch.mask();
                for (int pc = 0; pc < 12; ++pc) {
                    if (weight[pc] && !(m >> pc & 1)) e += weight[pc] * 2;
                    if ((m >> pc & 1) && !inScale(pc, key)) e += (minor && mod(pc - key.tonic, 12) == 11 && mod(ch.root - key.tonic, 12) == 7) ? 1 : 16;
                }
                Degree d = toDegree(ch.root, key);
                e += d.alt ? 12 : degreePref[mod(d.step, 7)];
                if (ch.type == 2) e += 6;
                if (ch.type == 3) e += mod(ch.root - key.tonic, 12) == 7 ? 3 : 10;
                if (minor && mod(ch.root - key.tonic, 12) == 7 && ch.type == 1) e += 5;     // prefer the major dominant
                e += (int) (hashMix(seed, (uint64_t) b, (uint64_t) c) % 5);
            }
            int best = kInf, arg = 0;
            for (int p = 0; p < N; ++p) {
                int tr = 0;
                if (b > 0) {
                    if (p != c) {
                        int mv = mod(ch.root - p / 4, 12);
                        tr = (b % 2) ? 5 : 0;
                        if (mv == 5) tr -= 4;
                        else if (mv == 7 || mv == 2 || mv == 9 || mv == 8) tr += 0;
                        else if (mv == 0) tr += 2;
                        else tr += 4;
                    } else tr = (b % 2) ? 0 : 5;
                }
                int x = cost[(size_t) p] + tr;
                if (x < best) { best = x; arg = p; }
            }
            nextCost[(size_t) c] = best + e;
            from[(size_t) (b * N + c)] = (uint8_t) arg;
        }
        cost.swap(nextCost);
    }
    std::vector<Chord> out((size_t) beats);
    int c = int(std::min_element(cost.begin(), cost.end()) - cost.begin());
    for (int b = beats - 1; b >= 0; --b) { out[(size_t) b] = {c / 4, c % 4}; c = from[(size_t) (b * N + c)]; }
    return out;
}

namespace {

enum : uint8_t { kNone = 0, kStep = 1, kStepDown = 2 };        // obligation of the sounding note towards the next one

struct Node {
    int64_t cost = 0;
    int parent = -1;
    int onset = 0;              // step index of the sounding note
    int prevEnd = -1000;        // step index where the previous note ended
    int16_t pitch = -1;         // -1 = rest
    int16_t prevPitch = -1;     // last note before the sounding one
    int8_t lastMove = 0;        // last melodic interval, clamped
    uint8_t oblig = kNone;
    bool fixed = false;
    bool attack = false;
    bool brief = false;         // entered as a passing dissonance: may not outlast a quarter note
};

struct Other {
    int pitch, prev;            // prev = -1: no previous note close enough
    bool attack, justified, below, bass, pedal;
    bool leadingFall;           // non-exempt leading tone that does not rise at this very moment
};

struct Moment {
    std::vector<Other> others;
    int lower = -1000, upper = 1000;    // neighbouring voices limit the pitch (no crossing)
    bool anyAttack = false;
    bool voiceIsBass = true;
    bool bassAuthentic = false;         // the bass moves V-I at this moment
    unsigned pool = 0, chord = 0;
    Key key;
};

struct Vertical { bool ok = true; uint8_t oblig = kNone; int cost = 0; };

} // namespace

FillOutput fillVoice(const FillInput& in) {
    using namespace rules;
    const auto& lines = *in.lines;
    const int v = in.voice, nv = (int) lines.size(), st = in.step;
    const int steps = in.length / st;
    const Line& own = lines[(size_t) v];
    const RuleSet& R = in.rules;
    const int sixteenth = std::max(1, kDefaultGrid / st);
    const int maxHold = kBar / st;
    const int centre = (in.range.lo + in.range.hi) / 2;

    std::vector<std::vector<Node>> layers((size_t) steps + 1);
    layers[0].push_back({});
    std::vector<Node> next;
    Moment mo;

    auto buildMoment = [&](int s) {
        const int t = s * st;
        mo.others.clear();
        mo.lower = -1000; mo.upper = 1000; mo.anyAttack = false; mo.voiceIsBass = true; mo.bassAuthentic = false;
        mo.key = keyAt(*in.keys, t, in.home);
        int bass = -1, realBass = -1;
        for (int o = 0; o < nv; ++o) {
            if (o == v) continue;
            int k = noteAt(lines[(size_t) o], t);
            if (k < 0) continue;
            if (o > v) { realBass = o; if (!lines[(size_t) o][(size_t) k].pedal) bass = o; }
        }
        if (in.invertible) bass = realBass = -1;
        for (int o = 0; o < nv; ++o) {
            if (o == v) continue;
            const Line& l = lines[(size_t) o];
            int k = noteAt(l, t);
            if (k < 0) continue;
            const Ev& e = l[(size_t) k];
            Other x{};
            x.pitch = e.pitch; x.attack = e.start == t; x.below = o > v || in.invertible; x.bass = o == bass; x.pedal = e.pedal;
            x.prev = x.attack && k > 0 && t - l[(size_t) k - 1].end <= kParallelGap ? l[(size_t) k - 1].pitch : -1;
            x.justified = justified(l, k, t);
            if (x.attack && k > 0 && l[(size_t) k - 1].end == t) {
                auto& p = l[(size_t) k - 1];
                x.leadingFall = mod(p.pitch - mo.key.tonic, 12) == 11 && e.pitch != p.pitch + 1 && !(p.module >= 0 && p.module == e.module);
                if (o == realBass)
                    mo.bassAuthentic = mod(p.pitch - mo.key.tonic, 12) == 7 && mod(e.pitch - mo.key.tonic, 12) == 0;
            }
            mo.anyAttack |= x.attack;
            if (x.below) mo.lower = std::max(mo.lower, x.pitch); else mo.upper = std::min(mo.upper, x.pitch);
            mo.others.push_back(x);
        }
        mo.voiceIsBass = bass < 0 && !in.invertible;
        const Chord& ch = (*in.harmony)[(size_t) std::min((int) in.harmony->size() - 1, t / kPpq)];
        mo.chord = ch.mask();
        unsigned pool = 0;
        for (int i = 0; i < 7; ++i) pool |= 1u << mod(mo.key.tonic + scaleOf(mo.key.mode)[i], 12);
        for (int pc = 0; pc < 12; ++pc)
            if ((mo.chord >> pc & 1) && !inScale(pc, mo.key)) {
                Degree d = toDegree(pc, mo.key);
                unsigned natural = 1u << mod(fromDegree({d.step, 0}, mo.key), 12);
                if (!(mo.chord & natural)) pool &= ~natural;
                if (hasMinorThird(mo.key.mode) && mod(pc - mo.key.tonic, 12) == 11) pool |= 1u << mod(mo.key.tonic + 9, 12);
            }
        mo.pool = pool | mo.chord;
    };

    // Vertical rules for own pitch p at the current moment. attack: p starts now, prev = previous own pitch or -1.
    auto vertical = [&](int s, int p, bool attack, int prev, bool prevAdjacent) {
        Vertical r;
        const bool strong = isStrongBeat(s * st);
        if (R.enabled(Rule::Crossing) && (p < mo.lower || p > mo.upper)) { r.ok = false; return r; }
        if (p < mo.lower || p > mo.upper) r.cost += 60;
        if (in.invertible && p - mo.lower > 12) { r.ok = false; return r; }
        for (auto& o : mo.others) {
            if (!attack && !o.attack) continue;
            const int lo = o.below ? o.pitch : p, hi = o.below ? p : o.pitch;
            if (!o.pedal) {
                bool dis = dissonant(lo, hi, o.below ? o.bass : mo.voiceIsBass);
                if (in.invertible) { int ic = mod(p - o.pitch, 12); dis = !(ic == 0 || ic == 3 || ic == 4 || ic == 8 || ic == 9); }
                if (dis && !o.justified) {
                    bool passing = attack && !strong && prevAdjacent && std::abs(p - prev) >= 1 && std::abs(p - prev) <= 2;
                    if (!attack) r.oblig = std::max<uint8_t>(r.oblig, kStepDown), r.cost += strong ? -4 : 2;
                    else if (passing) r.oblig = std::max<uint8_t>(r.oblig, kStep);
                    else if (R.enabled(strong ? Rule::StrongDissonance : Rule::WeakDissonance)) { r.ok = false; return r; }
                    else r.cost += 40;
                }
                if (attack && p == o.pitch) r.cost += strong ? 6 : 14;
            }
            if (attack && o.attack && prev >= 0 && o.prev >= 0) {
                if (parallelPerfect(prev, p, o.prev, o.pitch)) {
                    if (R.enabled(Rule::Parallels)) { r.ok = false; return r; }
                    r.cost += 40;
                }
                int l0 = o.below ? o.prev : prev, l1 = lo, u0 = o.below ? prev : o.prev, u1 = hi;
                if ((o.below ? o.bass : mo.voiceIsBass) && hiddenPerfect(l0, l1, u0, u1)) {
                    if (R.enabled(Rule::HiddenPerfect)) { r.ok = false; return r; }
                    r.cost += 15;
                }
                int da = p - prev, db = o.pitch - o.prev;
                if (da && db) r.cost += (da > 0) == (db > 0) ? 2 : -2;
            }
        }
        if (attack && prevAdjacent && R.enabled(Rule::LeadingTone)) {
            if (mo.bassAuthentic && mod(prev - mo.key.tonic, 12) == 11 && p != prev + 1) r.ok = false;
            if (mo.voiceIsBass && mod(prev - mo.key.tonic, 12) == 7 && mod(p - mo.key.tonic, 12) == 0)
                for (auto& o : mo.others) if (o.leadingFall) r.ok = false;
        }
        return r;
    };

    auto obligationMet = [](uint8_t ob, int from, int to) {
        int d = from - to;
        if (ob == kStepDown) return d == 1 || d == 2;
        if (ob == kStep) return std::abs(d) == 1 || std::abs(d) == 2;
        return true;
    };
    // Soft cost of closing a note of `len` steps that began at step `on`.
    auto lengthCost = [&](int on, int len) {
        int c = 0;
        if (len * st < kDefaultGrid * 2) {
            c += in.density >= 60 ? 1 : (60 - in.density) / 8;
            if (mod(on * st, kPpq / 2) == 0 && len * st < kDefaultGrid) c += 20;
        }
        return c;
    };

    size_t ownIdx = 0;
    for (int s = 0; s < steps; ++s) {
        const int t = s * st;
        buildMoment(s);
        next.clear();
        while (ownIdx < own.size() && own[ownIdx].end <= t) ++ownIdx;
        const Ev* fx = ownIdx < own.size() && own[ownIdx].start <= t ? &own[ownIdx] : nullptr;
        const auto& cur = layers[(size_t) s];

        if (fx) {
            for (int i = 0; i < (int) cur.size(); ++i) {
                const Node& n = cur[(size_t) i];
                Node m = n;
                m.parent = i; m.attack = false; m.fixed = true;
                if (fx->start == t) {
                    if (n.pitch >= 0) { m.prevPitch = n.pitch; m.prevEnd = s; }
                    bool afterFree = !n.fixed;
                    if (afterFree) {
                        bool adjacent = n.pitch >= 0;
                        if (adjacent && !obligationMet(n.oblig, n.pitch, fx->pitch)) continue;
                        if (adjacent && R.enabled(Rule::Melodic) && !melodicOk(n.pitch, fx->pitch, mo.key, R)) continue;
                        int near = m.prevPitch >= 0 && (s - m.prevEnd) * st <= kParallelGap ? m.prevPitch : -1;
                        bool bad = false;
                        for (auto& o : mo.others) {
                            if (!o.attack || near < 0 || o.prev < 0) continue;
                            if (R.enabled(Rule::Parallels) && parallelPerfect(near, fx->pitch, o.prev, o.pitch)) bad = true;
                            int l0 = o.below ? o.prev : near, l1 = o.below ? o.pitch : fx->pitch, u0 = o.below ? near : o.prev, u1 = o.below ? fx->pitch : o.pitch;
                            if ((o.below ? o.bass : mo.voiceIsBass) && R.enabled(Rule::HiddenPerfect) && hiddenPerfect(l0, l1, u0, u1)) bad = true;
                        }
                        if (adjacent && R.enabled(Rule::LeadingTone)) {
                            if (mo.bassAuthentic && mod(n.pitch - mo.key.tonic, 12) == 11 && fx->pitch != n.pitch + 1) bad = true;
                            if (mo.voiceIsBass && mod(n.pitch - mo.key.tonic, 12) == 7 && mod(fx->pitch - mo.key.tonic, 12) == 0)
                                for (auto& o : mo.others) if (o.leadingFall) bad = true;
                        }
                        if (bad) continue;
                        if (adjacent) { m.cost += lengthCost(n.onset, s - n.onset); m.cost += std::abs(n.pitch - fx->pitch) / 3; }
                    }
                    m.pitch = (int16_t) fx->pitch; m.onset = s; m.oblig = kNone; m.brief = false; m.attack = true; m.lastMove = 0;
                }
                next.push_back(m);
            }
        } else {
            const bool silent = !in.silent.empty() && in.silent[(size_t) s];
            const bool wanted = !in.rhythm.empty() && in.rhythm[(size_t) s];
            const int dir = in.contour.empty() ? 0 : in.contour[(size_t) s];
            const bool onGrid = mod(t, kDefaultGrid) == 0 || mo.anyAttack;
            const Ev* upcoming = ownIdx < own.size() ? &own[ownIdx] : nullptr;
            const bool breath = upcoming && upcoming->start - t <= kPpq;
            for (int i = 0; i < (int) cur.size(); ++i) {
                const Node& n = cur[(size_t) i];
                const bool sounding = n.pitch >= 0;
                // rest
                if (n.oblig == kNone) {
                    Node m = n;
                    m.parent = i; m.attack = false; m.fixed = false; m.pitch = -1;
                    if (sounding) {
                        m.prevPitch = n.pitch; m.prevEnd = s; m.lastMove = 0;
                        if (!silent) m.cost += breath ? 2 : 14;
                        if (!n.fixed) { m.cost += lengthCost(n.onset, s - n.onset); if ((s - n.onset) * st < kPpq) m.cost += 10; }
                    }
                    if (!silent && s % sixteenth == 0) m.cost += breath ? 2 : 6;
                    next.push_back(m);
                }
                if (silent) continue;
                // hold
                if (sounding && !n.fixed && s - n.onset < maxHold && !(n.brief && (s + 1 - n.onset) * st > kPpq)) {
                    Vertical r;
                    if (mo.anyAttack) r = vertical(s, n.pitch, false, -1, false);
                    // A passing note that is hit by a new dissonance may only be released downwards.
                    if (r.ok) {
                        Node m = n;
                        m.parent = i; m.attack = false; m.oblig = std::max(n.oblig, r.oblig);
                        m.cost += r.cost + (wanted ? 5 : 0);
                        if (mod(t, kPpq) == 0 && !(mo.chord >> mod(n.pitch, 12) & 1) && m.oblig == kNone) m.cost += 6;
                        if (m.oblig == kStepDown && (s - n.onset) * st >= kBar) m.cost += 30;
                        next.push_back(m);
                    }
                }
                // attack
                if (!onGrid) continue;
                const int prev = sounding ? n.pitch : n.prevPitch;
                const bool near = sounding || (prev >= 0 && (s - n.prevEnd) * st <= kParallelGap);
                int64_t base = n.cost;
                if (sounding && !n.fixed) base += lengthCost(n.onset, s - n.onset);
                base += wanted ? -4 : 7 + (100 - in.density) / 20;
                if (mod(t, kPpq / 2) != 0 && !(sounding && (s - n.onset) * st <= kDefaultGrid * 3 && !wanted)) base += wanted ? 0 : 8;
                int lo = in.range.lo, hi = in.range.hi;
                if (R.enabled(Rule::Crossing)) { lo = std::max(lo, mo.lower); hi = std::min(hi, mo.upper); }
                if (sounding) { lo = std::max(lo, prev - 12); hi = std::min(hi, prev + 12); }
                for (int p = lo; p <= hi; ++p) {
                    if (!(mo.pool >> mod(p, 12) & 1)) continue;
                    if (sounding) {
                        if (!obligationMet(n.oblig, prev, p)) continue;
                        if (R.enabled(Rule::Melodic) && !melodicOk(prev, p, mo.key, R)) continue;
                    }
                    Vertical r = vertical(s, p, true, near ? prev : -1, sounding);
                    if (!r.ok) continue;
                    int c = r.cost;
                    const bool chordTone = mo.chord >> mod(p, 12) & 1;
                    if (!chordTone) c += mod(t, kPpq) == 0 ? 12 : mod(t, kPpq / 2) == 0 ? 5 : 2;
                    if (mo.voiceIsBass && mod(t, kPpq) == 0 && chordTone) {
                        int rel = mod(p - (*in.harmony)[(size_t) std::min((int) in.harmony->size() - 1, t / kPpq)].root, 12);
                        c += rel == 0 ? -2 : rel >= 6 && rel <= 7 ? 5 : 0;
                    }
                    int mv = 0;
                    if (prev >= 0) {
                        int d = p - prev, ad = std::abs(d);
                        mv = std::clamp(d, -12, 12);
                        c += ad == 0 ? 9 : ad <= 2 ? 0 : ad <= 4 ? 3 : ad == 5 ? 5 : ad == 7 ? 7 : ad == 12 ? 9 : 12;
                        if (std::abs(n.lastMove) > 4 && ad > 2 && (d > 0) == (n.lastMove > 0)) c += 9;
                        if (std::abs(n.lastMove) > 4 && ad >= 1 && ad <= 2 && (d > 0) != (n.lastMove > 0)) c -= 2;
                        if (sounding && (s - n.onset) * st <= kDefaultGrid && ad > 4) c += 8;
                        if (dir && d) c += (dir > 0) == (d > 0) ? -2 : 1;
                    }
                    c += std::abs(p - centre) / 4;
                    if (mo.lower > -1000 && p - mo.lower > 19) c += 3;
                    if (mo.upper < 1000 && mo.upper - p > 14 && !mo.voiceIsBass) c += 3;
                    c += (int) (hashMix(in.seed, (uint64_t) s, (uint64_t) p) % 6);
                    Node m;
                    m.cost = base + c; m.parent = i; m.onset = s; m.pitch = (int16_t) p; m.prevPitch = (int16_t) prev;
                    m.prevEnd = sounding ? s : n.prevEnd; m.lastMove = (int8_t) mv; m.oblig = r.oblig; m.brief = r.oblig == kStep; m.attack = true;
                    next.push_back(m);
                }
            }
        }

        // Prune: total order on the state makes the result independent of the sort implementation.
        auto less = [](const Node& a, const Node& b) {
            if (a.cost != b.cost) return a.cost < b.cost;
            if (a.pitch != b.pitch) return a.pitch < b.pitch;
            if (a.onset != b.onset) return a.onset < b.onset;
            if (a.prevPitch != b.prevPitch) return a.prevPitch < b.prevPitch;
            if (a.oblig != b.oblig) return a.oblig < b.oblig;
            return a.parent < b.parent;
        };
        std::sort(next.begin(), next.end(), less);
        auto& dst = layers[(size_t) s + 1];
        std::unordered_map<uint64_t, int> seen;
        int perPitch[130] = {};
        bool haveRest[2] = {};
        const int perPitchLimit = std::max(3, in.beam / 6);
        for (auto& m : next) {
            // A voice that has rested long enough satisfies every rule whatever comes next, so the best such
            // state (and the best fresh rest) always survives: the search cannot die out.
            const int restClass = (s + 1 - m.prevEnd) * st > kParallelGap ? 1 : 0;
            const bool keepRest = m.pitch < 0 && !haveRest[restClass];
            if ((int) dst.size() >= in.beam && !keepRest) { if ((haveRest[0] && haveRest[1]) || fx) break; continue; }
            uint64_t key = (uint64_t) (m.pitch + 1) | (uint64_t) (m.prevPitch + 1) << 8 | (uint64_t) (m.oblig | (m.brief ? 4 : 0)) << 16
                         | (uint64_t) (m.onset & 0xFFFF) << 20 | (uint64_t) std::min(63, std::max(0, s + 1 - m.prevEnd)) << 40;
            if (!seen.emplace(key, 1).second) continue;
            if (!keepRest && ++perPitch[m.pitch + 1] > perPitchLimit) continue;
            if (keepRest) haveRest[restClass] = true;
            dst.push_back(m);
        }
        if (dst.empty()) return {{}, INT64_MAX / 4};
    }

    const auto& last = layers[(size_t) steps];
    int best = -1;
    for (int i = 0; i < (int) last.size(); ++i)
        if ((last[(size_t) i].oblig == kNone || last[(size_t) i].fixed) && (best < 0 || last[(size_t) i].cost < last[(size_t) best].cost)) best = i;
    FillOutput out;
    if (best < 0) return {{}, INT64_MAX / 4};
    out.cost = last[(size_t) best].cost;
    int end = -1;
    for (int s = steps, i = best; s > 0; --s) {
        const Node& n = layers[(size_t) s][(size_t) i];
        if (n.pitch >= 0 && !n.fixed) {
            if (end < 0) end = s;
            if (n.attack) { out.notes.push_back({n.pitch, (s - 1) * st, end * st, -1, false, false}); end = -1; }
        } else end = -1;
        i = n.parent;
    }
    std::reverse(out.notes.begin(), out.notes.end());
    return out;
}

} // namespace fugue
