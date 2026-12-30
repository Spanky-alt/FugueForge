#include "Generator.h"
#include "Solver.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <numeric>

namespace fugue {

Notes realAnswer(const Notes& subject) {
    Notes a = subject;
    for (auto& n : a) n.pitch += 7;
    return a;
}

// Head: while the subject moves only between degrees 1 and 5, degree 5 is answered by 1 (a fourth up).
// Tail: if the subject ends on degree 5 after tonicising it (raised 4th), the part from the last raised 4th
// on is answered a fourth up, which leads the answer back to the tonic.
Notes tonalAnswer(const Notes& subject, const Key& key) {
    Notes a = realAnswer(subject);
    for (size_t i = 0; i < subject.size(); ++i) {
        int pc = mod(subject[i].pitch - key.tonic, 12);
        if (pc == 7) a[i].pitch -= 2;
        else if (pc != 0) break;
    }
    if (subject.size() >= 4 && mod(subject.back().pitch - key.tonic, 12) == 7 && scaleOf(key.mode)[3] == 5) {
        for (size_t i = subject.size(); i-- > subject.size() / 2;)
            if (mod(subject[i].pitch - key.tonic, 12) == 6) {
                for (size_t k = i; k < a.size(); ++k) a[k].pitch = subject[k].pitch + 5;
                break;
            }
    }
    return a;
}

std::vector<Line> toLines(const FugueResult& r) {
    std::vector<Line> lines((size_t) r.voices);
    for (size_t mi = 0; mi < r.modules.size(); ++mi) {
        auto& m = r.modules[mi];
        bool given = m.kind == ModuleKind::Subject || m.kind == ModuleKind::Answer || m.kind == ModuleKind::Stretto
                  || m.kind == ModuleKind::Crab || (m.kind == ModuleKind::Countersubject && m.formula == "user") || m.kind == ModuleKind::Locked;
        bool fixed = m.kind != ModuleKind::Free;
        for (auto& n : m.notes)
            lines[(size_t) m.voice].push_back({n.pitch, n.start, n.end(), fixed ? (int) mi : -1, given, m.kind == ModuleKind::Pedal});
    }
    for (auto& l : lines) std::stable_sort(l.begin(), l.end(), [](const Ev& a, const Ev& b) { return a.start < b.start; });
    return lines;
}

std::vector<Violation> validateResult(const FugueResult& r, const Settings& s) {
    ValidationInput in;
    in.lines = toLines(r);
    in.ranges = r.ranges;       // empty for crab canons
    in.keys = r.keys; in.home = s.key; in.rules = s.rules;
    in.checkCadence = !r.crab;
    return validate(in);
}

namespace {

Notes shifted(Notes n, int ticks, int semis = 0) {
    for (auto& x : n) { x.start += ticks; x.pitch += semis; }
    return n;
}
Line asLine(const Notes& n, int module, bool given) {
    Line l;
    for (auto& x : n) l.push_back({x.pitch, x.start, x.end(), module, given, false});
    return l;
}

class Builder {
public:
    Builder(const Project& project, uint64_t seed, const std::atomic<bool>* c)
        : p(project), s(project.settings), rng(hashMix(seed, 0xF06E)), seedBase(seed), cancel(c) {
        nv = s.voices;
        ranges = s.ranges.empty() ? defaultRanges(nv) : s.ranges;
        lines.resize((size_t) nv);
        entered.assign((size_t) nv, 1 << 30);
    }

    FugueResult run() {
        subject = p.subject;
        if (normalizeMono(subject)) warn("Наложения нот в теме устранены: тема одноголосная.");
        const int before = (int) subject.size();
        subject.erase(std::remove_if(subject.begin(), subject.end(), [&](const Note& n) { return n.start >= p.subjectLength; }), subject.end());
        if ((int) subject.size() != before) warn("Ноты за пределами заданной длины темы не использованы.");
        if (subject.empty()) throw GenerationError("Тема пуста: нарисуйте хотя бы одну ноту.");
        for (size_t i = 0; i < subject.size(); ++i) {
            subject[i].src = (int) i; subject[i].locked = false;
            if (subject[i].end() > p.subjectLength) subject[i].dur = p.subjectLength - subject[i].start;
        }
        std::string err;
        if (!parsePlan(s.plan, plan, err)) throw GenerationError(err);
        composeCountersubject();

        layoutExposition();
        layoutMiddle();
        layoutStretto();
        layoutFinal();
        layoutLocked();
        checkCancel();
        fillFreeVoices();
        res.voices = nv; res.length = length; res.cost = cost;
        res.ranges = ranges;
        if (s.ranges.empty()) {
            auto d = defaultRanges(nv);
            for (int v = 0; v < nv; ++v) {
                auto a = d[(size_t) v], b = ranges[(size_t) v];
                if (a.lo != b.lo || a.hi != b.hi)
                    warn("Диапазон голоса " + std::to_string(v + 1) + " расширен до " + pitchName(b.lo) + "–" + pitchName(b.hi) + ": иначе тема не помещается ни в одной октаве.");
            }
        }
        for (auto& w : warnings) res.warnings.push_back(w);
        return std::move(res);
    }

private:
    const Project& p;
    const Settings& s;
    Rng rng;
    uint64_t seedBase;
    const std::atomic<bool>* cancel;
    int nv = 0, now = 0, length = 0, entryNo = 0, lastVoice = -1;
    int64_t cost = 0;
    std::vector<VoiceRange> ranges;
    std::vector<Line> lines;
    std::vector<int> entered;                   // first entry of every voice
    struct Silence { int voice, start, end; };
    std::vector<Silence> silences;
    std::vector<ForcedChord> forced;
    std::vector<Area> plan;
    Notes subject, counter;
    bool userCounter = false;
    FugueResult res;
    std::vector<std::string> warnings;
    struct Section { int start, end; std::string label; };
    std::vector<Section> sections;

    void warn(const std::string& w) { if (std::find(warnings.begin(), warnings.end(), w) == warnings.end()) warnings.push_back(w); }
    void checkCancel() const { if (cancel && cancel->load()) throw GenerationError("Генерация отменена."); }
    void region(int start, const Key& k) {
        while (!res.keys.empty() && res.keys.back().start >= start) res.keys.pop_back();
        if (res.keys.empty() || !(res.keys.back().key == k)) res.keys.push_back({start, k});
    }

    // ---- fixed material ----
    static bool isGiven(ModuleKind k, bool userCs) {
        return k == ModuleKind::Subject || k == ModuleKind::Answer || k == ModuleKind::Stretto || k == ModuleKind::Locked
            || (k == ModuleKind::Countersubject && userCs);
    }
    int countConflicts(const std::vector<Line>& all, int from, int to) const {
        ValidationInput in;
        in.lines.resize(all.size());
        for (size_t v = 0; v < all.size(); ++v)
            for (auto& e : all[v]) if (e.end > from - kBar && e.start < to + kBar) in.lines[v].push_back(e);
        in.ranges = ranges; in.keys = res.keys; in.home = s.key; in.rules = s.rules; in.conservative = true;
        return (int) validate(in).size();
    }
    // Number of rule conflicts the module would add, or -1 if it overlaps other fixed notes of its voice.
    int conflicts(const Module& m) const {
        auto all = lines;
        auto& l = all[(size_t) m.voice];
        const int from = m.notes.front().start, to = lineEnd(m.notes);
        for (auto& e : l) if (e.end > from && e.start < to)
            for (auto& n : m.notes) if (e.end > n.start && e.start < n.end()) return -1;
        int base = countConflicts(all, from, to);
        for (auto& n : m.notes) l.push_back({n.pitch, n.start, n.end(), (int) res.modules.size(), isGiven(m.kind, userCounter), m.kind == ModuleKind::Pedal});
        std::sort(l.begin(), l.end(), [](const Ev& a, const Ev& b) { return a.start < b.start; });
        return countConflicts(all, from, to) - base;
    }
    void place(Module m) {
        auto& l = lines[(size_t) m.voice];
        for (auto& n : m.notes) l.push_back({n.pitch, n.start, n.end(), (int) res.modules.size(), isGiven(m.kind, userCounter), m.kind == ModuleKind::Pedal});
        std::sort(l.begin(), l.end(), [](const Ev& a, const Ev& b) { return a.start < b.start; });
        res.modules.push_back(std::move(m));
    }
    // Octave shifts that fit the voice range, the best centred first.
    std::vector<int> octaves(const Notes& n, int v, int towards = -1) const {
        int lo = 127, hi = 0;
        for (auto& x : n) { lo = std::min(lo, x.pitch); hi = std::max(hi, x.pitch); }
        auto r = ranges[(size_t) v];
        std::vector<std::pair<int, int>> c;
        for (int k = -8; k <= 8; ++k) {
            int a = lo + 12 * k, b = hi + 12 * k;
            if (a < 0 || b > 127) continue;
            int over = std::max(0, r.lo - a) + std::max(0, b - r.hi);
            int ref = towards >= 0 ? std::abs(n.front().pitch + 12 * k - towards) : std::abs((a + b) - (r.lo + r.hi)) / 2;
            c.push_back({over * 100 + ref, 12 * k});
        }
        std::sort(c.begin(), c.end());
        std::vector<int> out;
        for (auto& x : c) if (x.first < 100 || out.empty()) out.push_back(x.second);
        return out;
    }
    // Shortens the note before `t` in voice v so that a rest separates it from the next module.
    void breathe(int v, int t) {
        auto& l = lines[(size_t) v];
        for (auto& e : l) if (e.end == t && e.dur() > kDefaultGrid) {
            for (auto& n : res.modules[(size_t) e.module].notes) if (n.start == e.start) n.dur -= kDefaultGrid;
            e.end -= kDefaultGrid;
        }
    }

    // ---- countersubject ----
    void composeCountersubject() {
        if (!p.countersubject.empty()) {
            counter = p.countersubject;
            normalizeMono(counter);
            counter.erase(std::remove_if(counter.begin(), counter.end(), [&](const Note& n) { return n.start >= p.subjectLength; }), counter.end());
            for (auto& n : counter) { n.src = -1; n.locked = false; n.dur = std::min(n.dur, p.subjectLength - n.start); }
            userCounter = !counter.empty();
            if (userCounter) return;
        }
        // Voice 0 is composed above two alternative partners: the subject and the answer moved to the tonic.
        // The rules check it against both, so one countersubject fits both of them.
        Notes ans = s.answer == AnswerType::Tonal ? tonalAnswer(subject, s.key) : realAnswer(subject);
        for (auto& n : ans) n.pitch -= 7;
        std::vector<Line> three{{}, asLine(subject, 0, true)};
        if (!(ans == subject)) three.push_back(asLine(ans, 1, true));
        std::vector<KeyRegion> k{{0, s.key}};
        const int len = ceilTo(p.subjectLength, solverStep(three));
        auto harmony = planHarmony({three[1]}, k, s.key, len, {}, hashMix(seedBase, 11));
        FillInput in;
        in.lines = &three; in.voice = 0; in.step = solverStep(three); in.length = len;
        in.harmony = &harmony; in.keys = &k; in.home = s.key; in.rules = s.rules; in.invertible = true;
        // The invertible texture is always composed strictly: it is reused in many positions.
        RuleSet strict; strict.maxLeap = s.rules.maxLeap; in.rules = strict;
        int lo = 127, hi = 0;
        for (auto& n : subject) { lo = std::min(lo, n.pitch); hi = std::max(hi, n.pitch); }
        in.range = {lo, hi + 12};
        in.density = s.density; in.beam = s.beamWidth * 2; in.seed = hashMix(seedBase, 12);
        suggestRhythm(in, 0, 13);
        auto out = fillVoice(in);
        for (auto& e : out.notes) counter.push_back({e.pitch, e.start, e.dur(), 84, false, -1});
        if (counter.size() < 2) { counter.clear(); warn("К этой теме не нашлось обратимого противосложения: голоса заполнены свободным контрапунктом."); }
    }

    static int solverStep(const std::vector<Line>& all) {
        int g = kDefaultGrid;
        for (auto& l : all) for (auto& e : l) { g = std::gcd(g, e.start); g = std::gcd(g, e.end); }
        return std::max(g, 10);
    }

    // Rhythm for free writing: half-bar cells quoted from the subject and countersubject or taken from a
    // small stock, whichever is closest to the requested density.
    void suggestRhythm(FillInput& in, int voice, uint64_t salt) {
        struct Cell { std::vector<int> at; std::vector<int> dir; bool thematic; };
        std::vector<Cell> cells;
        for (auto* src : {&subject, &counter})
            for (int t = 0; t < p.subjectLength; t += kHalfBar) {
                Cell c; c.thematic = true;
                for (size_t i = 0; i < src->size(); ++i) {
                    auto& n = (*src)[i];
                    if (n.start < t || n.start >= t + kHalfBar) continue;
                    c.at.push_back(n.start - t);
                    c.dir.push_back(i ? std::clamp(n.pitch - (*src)[i - 1].pitch, -1, 1) : 0);
                }
                if (!c.at.empty()) cells.push_back(c);
            }
        for (std::vector<int> a : std::vector<std::vector<int>>{{0}, {0, 480}, {0, 720}, {0, 480, 720}, {0, 240, 480}, {0, 240, 480, 720}, {240, 480, 720},
                                   {0, 360, 480, 720}, {0, 240, 360, 480, 720}, {0, 120, 240, 480, 600, 720}, {0, 240, 360, 480, 600, 720, 840}})
            cells.push_back({a, std::vector<int>(a.size(), 0), false});
        in.rhythm.assign((size_t) (in.length / in.step), 0);
        in.contour.assign(in.rhythm.size(), 0);
        const int target10 = 10 + s.density / 2;           // attacks per half bar, times ten
        int prev = -1;
        for (int t = 0; t < in.length; t += kHalfBar) {
            int best = 0, bestScore = 1 << 30;
            for (int i = 0; i < (int) cells.size(); ++i) {
                int score = std::abs((int) cells[(size_t) i].at.size() * 10 - target10) - (cells[(size_t) i].thematic ? 6 : 0) + (i == prev ? 6 : 0)
                          + (int) (hashMix(seedBase, salt * 1000 + (uint64_t) (t / kHalfBar), (uint64_t) (i * 8 + voice)) % 22);
                if (score < bestScore) { bestScore = score; best = i; }
            }
            prev = best;
            for (size_t k = 0; k < cells[(size_t) best].at.size(); ++k) {
                size_t idx = (size_t) ((t + cells[(size_t) best].at[k]) / in.step);
                if (idx < in.rhythm.size()) { in.rhythm[idx] = 1; in.contour[idx] = (int8_t) cells[(size_t) best].dir[k]; }
            }
        }
    }

    // ---- entries ----
    Transformation transformFor(int voice, int entry) const {
        auto e = s.entryTransforms.find(entry);
        if (e != s.entryTransforms.end()) return e->second;
        auto v = s.voiceTransforms.find(voice);
        return v != s.voiceTransforms.end() ? v->second : Transformation{};
    }

    // Places one thematic entry at `now` and advances time. counterVoice -1 = any voice may take the countersubject.
    void entry(int voice, Area area, bool answer, int counterVoice) {
        const Transformation tr = transformFor(voice, entryNo);
        const Key key = answer ? areaKey(s.key, Area::Dominant) : areaKey(s.key, area);
        TransformContext ctx; ctx.key = s.key; ctx.length = p.subjectLength;
        Notes base = apply(tr, subject, ctx);
        const int slot = std::max(kHalfBar, ceilTo(ctx.length, kHalfBar));
        Notes themed = answer ? (s.answer == AnswerType::Tonal && tr.isIdentity() ? tonalAnswer(base, s.key) : realAnswer(base))
                              : mapToKey(base, s.key, key);
        region(now, key);
        Module m;
        m.kind = answer ? ModuleKind::Answer : ModuleKind::Subject;
        m.voice = voice; m.length = slot; m.entry = entryNo;
        m.label = tr.isIdentity() ? (answer ? "A" : "S") : (answer ? "A·" : "S·") + tag(tr);
        const std::string arg = answer ? "A" : area == Area::Tonic ? "S" : "S[" + areaToken(area) + "]";
        m.formula = formula(tr, arg);

        widenRange(themed, voice);
        int bestShift = 0, bestConf = 1 << 30;
        for (int pass = 0; pass < 2 && bestConf != 0; ++pass) {
            if (pass == 1) breathe(voice, now);
            for (int o : octaves(themed, voice)) {
                m.notes = shifted(themed, now, o);
                int c = conflicts(m);
                if (c < 0) c = 1000;
                if (c < bestConf) { bestConf = c; bestShift = o; }
                if (c == 0) break;
            }
            if (!lines[(size_t) voice].empty() && bestConf != 0) continue;
            break;
        }
        m.notes = shifted(themed, now, bestShift);
        m.start = now;
        auto r = ranges[(size_t) voice];
        for (auto& n : m.notes)
            if (n.pitch < r.lo || n.pitch > r.hi) {
                warn("Ослаблено правило «Диапазон»: проведение " + std::to_string(entryNo + 1) + " не помещается в диапазон голоса " + std::to_string(voice + 1) + " ни в одной октаве.");
                break;
            }
        if (!tr.isIdentity() && std::abs(bestShift) >= 12)
            warn("Проведение " + std::to_string(entryNo + 1) + " (" + m.formula + ") перенесено по октавам в диапазон голоса " + std::to_string(voice + 1) + ".");
        entered[(size_t) voice] = std::min(entered[(size_t) voice], now);
        place(m);
        if (tr.isIdentity() && counterVoice != voice) placeCounter(voice, key, answer, counterVoice, slot);
        sections.push_back({now, now + slot, "entry"});
        lastVoice = voice;
        now += slot;
        ++entryNo;
    }

    // Default ranges give way by up to a fourth when no octave of the entry fits; user ranges never do.
    void widenRange(const Notes& n, int v) {
        if (!s.ranges.empty()) return;
        auto& r = ranges[(size_t) v];
        const int shift = octaves(n, v).front();
        int lo = 127, hi = 0;
        for (auto& x : n) { lo = std::min(lo, x.pitch + shift); hi = std::max(hi, x.pitch + shift); }
        const int below = std::max(0, r.lo - lo), above = std::max(0, hi - r.hi);
        if (below + above == 0 || below + above > 5) return;
        r.lo -= below; r.hi += above;
    }

    void placeCounter(int entryVoice, const Key& key, bool answer, int only, int slot) {
        if (counter.empty()) return;
        Notes cs = answer ? realAnswer(counter) : mapToKey(counter, s.key, key);
        std::vector<int> order;
        for (int v = 0; v < nv; ++v) if (v != entryVoice && entered[(size_t) v] < now) order.push_back(v);
        for (size_t i = order.size(); i > 1; --i) std::swap(order[i - 1], order[(size_t) rng.below((int) i)]);
        if (only >= 0) order.assign(1, only);
        for (int trim = 0; trim < 4 && trim + 2 <= (int) cs.size(); ++trim)        // a rough join may cost a few first notes
            for (int v : order) for (int o : octaves(cs, v)) {
                Module m;
                m.kind = ModuleKind::Countersubject; m.voice = v; m.start = now; m.length = slot; m.label = "CS";
                m.formula = userCounter ? "user" : answer ? "CS (к ответу)" : "CS";
                m.notes = shifted(Notes(cs.begin() + trim, cs.end()), now, o);
                if (conflicts(m) == 0) { place(m); return; }
            }
        if (userCounter) warn("Нарисованное противосложение не прошло проверку правил в части проведений и там заменено свободным контрапунктом.");
    }

    void layoutExposition() {
        static const std::vector<std::vector<int>> orders[6] = {{}, {},
            {{0, 1}, {1, 0}}, {{1, 0, 2}, {0, 1, 2}, {2, 1, 0}, {1, 2, 0}},
            {{2, 1, 0, 3}, {0, 1, 2, 3}, {3, 2, 1, 0}, {1, 0, 2, 3}, {1, 2, 3, 0}},
            {{2, 1, 0, 3, 4}, {0, 1, 2, 3, 4}, {4, 3, 2, 1, 0}, {3, 2, 1, 0, 4}, {1, 0, 2, 3, 4}}};
        auto& set = orders[nv];
        auto& order = set[(size_t) rng.below((int) set.size())];
        for (int i = 0; i < nv; ++i) {
            entry(order[(size_t) i], Area::Tonic, i % 2 == 1, i ? order[(size_t) i - 1] : order[(size_t) i]);
            if (i == 1 && nv > 2 && s.episodeBars > 0) {      // codetta back to the tonic
                region(now, s.key);
                sections.push_back({now, now + kHalfBar, "codetta"});
                now += kHalfBar;
            }
        }
    }

    int chooseVoice(bool noBass = false) {
        std::vector<int> c;
        for (int v = 0; v < nv; ++v) if (v != lastVoice && !(noBass && v == nv - 1)) c.push_back(v);
        if (c.empty()) { now += kHalfBar; return 0; }
        return c[(size_t) rng.below((int) c.size())];
    }

    void episode(const Key& from, const Key& to) {
        if (s.episodeBars == 0) return;
        const int len = s.episodeBars * kBar, start = now;
        region(start, from);
        region(start + len / 2, to);
        // Motive: a half-bar window of the subject, by preference its end.
        struct W { int t, n; };
        std::vector<W> windows;
        for (int t = 0; t < p.subjectLength; t += kPpq) {
            int n = 0;
            for (auto& x : subject) n += x.start >= t && x.start < t + kHalfBar;
            if (n >= 2) windows.push_back({t, n * 2 + (t + kHalfBar >= p.subjectLength ? 3 : 0) + rng.below(5)});
        }
        int a = chooseVoice(), b = -1;
        std::vector<int> rest;
        for (int v = 0; v < nv; ++v) if (v != a) rest.push_back(v);
        b = rest[(size_t) rng.below((int) rest.size())];
        if (nv >= 4) {                                                      // lighter texture between the entries
            std::vector<int> q;
            for (int v : rest) if (v != b) q.push_back(v);
            silences.push_back({q[(size_t) rng.below((int) q.size())], start + kHalfBar, start + len});
        }
        if (!windows.empty()) {
            auto w = std::max_element(windows.begin(), windows.end(), [](const W& x, const W& y) { return x.n < y.n; });
            Notes motive;
            for (auto& x : subject) if (x.start >= w->t && x.start < w->t + kHalfBar) {
                motive.push_back(x); motive.back().start -= w->t;
                motive.back().dur = std::min(motive.back().dur, kHalfBar - motive.back().start);
            }
            const int dir = rng.below(4) == 0 ? 1 : -1;
            const int answerStep = std::vector<int>{-2, 2, 4, 0}[(size_t) rng.below(4)];
            int last[kMaxVoices]; std::fill(last, last + kMaxVoices, -1);
            for (int j = 0; j * kHalfBar < len; ++j) {
                const int t = start + j * kHalfBar, v = j % 2 ? b : a;
                const Key key = keyAt(res.keys, t, s.key);
                TransformContext c; c.key = key; c.mode = PitchMode::Diatonic;
                const int steps = dir * (j / 2) + (j % 2 ? answerStep : 0);
                Notes n = transpose(mapToKey(motive, s.key, key), steps, c);
                tryMotive(n, v, t, last[v], steps, w->t);
            }
        }
        sections.push_back({start, start + len, "episode"});
        now += len;
    }
    void tryMotive(Notes n, int v, int t, int& last, int steps, int windowStart) {
        // The transposed motive is not the user's theme any more, so forbidden intervals get a rest between the notes.
        const Key key = keyAt(res.keys, t, s.key);
        for (size_t i = 0; i + 1 < n.size(); ++i)
            if (n[i].end() == n[i + 1].start && !rules::melodicOk(n[i].pitch, n[i + 1].pitch, key, s.rules)) {
                if (n[i].dur <= kDefaultGrid) return;
                n[i].dur -= kDefaultGrid;
            }
        for (int o : octaves(n, v, last)) {
            Module m;
            m.kind = ModuleKind::Episode; m.voice = v; m.start = t; m.length = kHalfBar; m.label = "E";
            m.formula = "мотив темы с доли " + std::to_string(windowStart / kPpq + 1) + ", сдвиг на " + std::to_string(steps) + " ступ.";
            m.notes = shifted(n, t, o);
            if (conflicts(m) == 0) { last = m.notes.front().pitch; place(m); return; }
        }
    }

    void layoutMiddle() {
        Key cur = nv % 2 ? s.key : areaKey(s.key, Area::Dominant);
        for (Area a : plan) {
            Key to = areaKey(s.key, a);
            episode(cur, to);
            entry(chooseVoice(), a, false, -1);
            cur = to;
        }
        episode(cur, s.key);
    }

    void layoutStretto() {
        if (!s.stretto) return;
        region(now, s.key);
        const int slot = std::max(kHalfBar, ceilTo(p.subjectLength, kHalfBar));
        std::vector<int> offsets{s.strettoOffset};
        for (int d = kPpq; d < slot; d += kPpq) if (d != s.strettoOffset) offsets.push_back(d);
        std::stable_sort(offsets.begin() + 1, offsets.end(), [&](int x, int y) { return std::abs(x - s.strettoOffset) < std::abs(y - s.strettoOffset); });
        std::vector<std::pair<int, int>> pairs;
        for (int a = 0; a < nv; ++a) for (int b = 0; b < nv; ++b) if (a != b && a != lastVoice) pairs.push_back({a, b});
        for (size_t i = pairs.size(); i > 1; --i) std::swap(pairs[i - 1], pairs[(size_t) rng.below((int) i)]);
        // Candidate answers: chromatic transpositions first, then diatonic ones.
        struct Cand { Notes n; std::string f; };
        std::vector<Cand> cands;
        TransformContext c; c.key = s.key;
        if (s.strettoTranspose != 99) cands.push_back({transpose(subject, s.strettoTranspose, c), formula({{{OpKind::T, s.strettoTranspose, 1}}, PitchMode::Chromatic})});
        else {
            for (int t : {0, 7, 5}) cands.push_back({transpose(subject, t, c), t ? formula({{{OpKind::T, t, 1}}, PitchMode::Chromatic}) : "S"});
            c.mode = PitchMode::Diatonic;
            for (int t : {4, 3, 2, 5, 1, 6}) cands.push_back({transpose(subject, t, c), formula({{{OpKind::T, t, 1}}, PitchMode::Diatonic})});
        }
        const int saved = (int) res.modules.size();
        const auto savedLines = lines;
        int bestConf = 1 << 30; Module bestA, bestB;
        for (int off : offsets) {
            for (auto& pr : pairs) {
                checkCancel();
                Module a;
                a.kind = ModuleKind::Stretto; a.voice = pr.first; a.start = now; a.length = slot; a.label = "S str."; a.formula = "S"; a.entry = entryNo;
                bool placed = false;
                for (int o : octaves(subject, a.voice)) { a.notes = shifted(subject, now, o); if (conflicts(a) == 0) { placed = true; break; } }
                if (!placed) continue;
                place(a);
                for (auto& cd : cands) for (int o : octaves(cd.n, pr.second)) {
                    Module b = a;
                    b.voice = pr.second; b.start = now + off; b.formula = cd.f; b.entry = entryNo + 1; b.label = cd.f == "S" ? "S str." : "S str. T";
                    b.notes = shifted(cd.n, now + off, o);
                    int k = conflicts(b);
                    if (k >= 0 && k < bestConf) { bestConf = k; bestA = a; bestB = b; }
                    if (bestConf == 0) break;
                }
                lines = savedLines;
                res.modules.resize((size_t) saved);
                if (bestConf == 0) break;
            }
            if (bestConf == 0) break;
        }
        const std::string beats = std::to_string(s.strettoOffset / kPpq);
        if (bestConf != 0) { warn("Стретто пропущено: тема не сочетается сама с собой без нарушений ни при одном сдвиге вступления."); return; }
        const int off = bestB.start - now;
        if (off != s.strettoOffset)
            warn("Стретто со сдвигом " + beats + " дол. невозможно без нарушений; взят ближайший подходящий сдвиг: " + std::to_string(off / kPpq) + " дол.");
        place(bestA); place(bestB);
        entryNo += 2;
        const int len = ceilTo(off + slot, kHalfBar);
        sections.push_back({now, now + len, "stretto"});
        now += len;
        lastVoice = bestB.voice;
        if (nv == 2) { sections.push_back({now, now + kHalfBar, "link"}); now += kHalfBar; lastVoice = -1; }
    }

    void layoutFinal() {
        region(now, s.key);
        const int start = now;
        entry(chooseVoice(s.pedal), Area::Tonic, false, -1);
        if (s.pedal) {
            Module m;
            m.kind = ModuleKind::Pedal; m.voice = nv - 1; m.start = start; m.length = now - start; m.label = "Ped"; m.formula = "доминантовый органный пункт";
            auto r = ranges[(size_t) (nv - 1)];
            Note n; n.pitch = r.lo + mod(s.key.tonic + 7 - r.lo, 12); n.start = start; n.dur = now - start - kDefaultGrid; n.velocity = 80;
            m.notes = {n};
            if (conflicts(m) == 0) place(m);
            else {
                // The countersubject may occupy the bass: the organ point takes precedence.
                auto& mods = res.modules;
                if (!mods.empty() && mods.back().kind == ModuleKind::Countersubject && mods.back().voice == nv - 1 && mods.back().start == start) {
                    auto& l = lines[(size_t) nv - 1];
                    l.erase(std::remove_if(l.begin(), l.end(), [&](const Ev& e) { return e.start >= start; }), l.end());
                    mods.pop_back();
                }
                if (conflicts(m) == 0) place(m); else warn("Органный пункт не удалось разместить без нарушений.");
            }
        }
        const int tonicBar = ceilTo(now + kBar, kBar), dominant = tonicBar - kHalfBar;
        sections.push_back({now, dominant, "cadence"});
        length = tonicBar + kBar;
        const int t = s.key.tonic;
        const bool minor = hasMinorThird(s.key.mode);
        const Chord V{mod(t + 7, 12), 0}, I{t, minor ? 1 : 0};
        forced.push_back({dominant - kHalfBar, dominant, {mod(t + 5, 12), minor ? 1 : 0}});
        forced.push_back({dominant, tonicBar, V});
        forced.push_back({tonicBar, length, I});
        cadence(dominant, tonicBar, minor ? 3 : 4);
        now = length;
    }

    void cadence(int dominant, int tonicBar, int third) {
        // Two-chord formula V-I. Upper voices take lines (from, to) relative to the tonic; the leading tone appears once.
        struct L { int from, to; };
        const L leading{11, 12};
        const std::vector<L> others{{2, third}, {2, 0}, {7, 7}, {7, 12 + third}};
        std::vector<Module> chosen, best;
        int bestScore = 1 << 30, budget = 20000;
        auto modFor = [&](int v, int p0, int p1) {
            Module m;
            m.kind = ModuleKind::Cadence; m.voice = v; m.start = dominant; m.length = kHalfBar + kBar; m.label = "Cad"; m.formula = "V–I";
            m.notes = {{p0, dominant, tonicBar - dominant, 88, false, -1}, {p1, tonicBar, length - tonicBar, 88, false, -1}};
            return m;
        };
        auto rec = [&](auto&& self, int v, bool usedLeading, int score) -> void {
            if (score >= bestScore || --budget < 0) return;
            if (v < 0) { if (usedLeading) { bestScore = score; best = chosen; } return; }
            const bool bass = v == nv - 1;
            std::vector<L> opts;
            if (bass) opts = {{7, 12}, {7, 0}};
            else { if (!usedLeading) opts.push_back(leading); opts.insert(opts.end(), others.begin(), others.end()); }
            auto r = ranges[(size_t) v];
            int below = bass ? -1 : chosen.back().notes[1].pitch;
            for (size_t i = 0; i < opts.size(); ++i)
                for (int o = 0; o <= 108; o += 12) {
                    int p0 = s.key.tonic + opts[i].from + o, p1 = s.key.tonic + opts[i].to + o;
                    if (std::min(p0, p1) < r.lo || std::max(p0, p1) > r.hi) continue;
                    if (below >= 0 && (p1 < below || p0 < chosen.back().notes[0].pitch)) continue;
                    Module m = modFor(v, p0, p1);
                    if (conflicts(m) != 0) continue;
                    int sc = bass ? std::abs(p1 - r.lo - 6) / 3 : std::max(0, p1 - below - (v == nv - 2 ? 19 : 9)) + (p1 == below ? 4 : 0) + std::abs(p1 - (r.lo + r.hi) / 2) / 4;
                    if (!bass) for (auto& c : chosen) if (mod(c.notes[0].pitch - p0, 12) == 0) sc += 5;
                    sc += (int) (hashMix(seedBase, 77, (uint64_t) (v * 1000 + p1)) % 4);
                    auto savedLines = lines;
                    chosen.push_back(m);
                    place(m);
                    self(self, v - 1, usedLeading || (!bass && i == 0 && !usedLeading), score + sc);
                    res.modules.pop_back();
                    chosen.pop_back();
                    lines = std::move(savedLines);
                }
        };
        rec(rec, nv - 1, false, 0);
        if (best.empty()) { warn("Каденцию не удалось построить в заданных диапазонах голосов."); return; }
        for (auto& m : best) place(m);
    }

    void layoutLocked() {
        int dropped = 0, rough = 0;
        for (auto& l : p.locked) {
            if (l.voice >= nv || l.note.start < 0 || l.note.end() > length) { ++dropped; continue; }
            Module m;
            m.kind = ModuleKind::Locked; m.voice = l.voice; m.start = l.note.start; m.length = l.note.dur; m.label = ""; m.formula = "зафиксировано";
            Note n = l.note; n.locked = true; n.src = -1;
            m.notes = {n};
            bool same = false;      // locking a note of the theme itself needs no extra module
            for (auto& mod : res.modules) if (mod.voice == l.voice) for (auto& x : mod.notes)
                if (x.start == n.start && x.pitch == n.pitch && x.dur == n.dur) { x.locked = true; same = true; }
            if (same) continue;
            const int c = l.note.start < entered[(size_t) l.voice] ? -1 : conflicts(m);
            if (c < 0) { ++dropped; continue; }
            rough += c > 0;             // the user's decision outranks the rules; the validator will show the spot
            place(m);
        }
        cost += (int64_t) dropped * 5000;           // prefer the variant whose plan keeps the locked notes
        if (rough) warn("Зафиксированные ноты сохранены, хотя могут спорить с правилами: " + std::to_string(rough) + ".");
        if (dropped) warn("Зафиксированные ноты попали на проведения темы нового плана или до вступления голоса и пропущены: " + std::to_string(dropped) + ".");
    }

    // ---- free counterpoint ----
    void fillFreeVoices() {
        const int st = solverStep(lines);
        const int total = ceilTo(length, st);
        auto harmony = planHarmony(lines, res.keys, s.key, length, forced, hashMix(seedBase, 21));
        std::vector<Module> freeModules;
        for (int v = nv - 1; v >= 0; --v) {         // from the bass up: the lowest sounding voice is always known
            checkCancel();
            FillInput in;
            in.lines = &lines; in.voice = v; in.step = st; in.length = total;
            in.harmony = &harmony; in.keys = &res.keys; in.home = s.key; in.rules = s.rules; in.range = ranges[(size_t) v];
            in.density = s.density; in.beam = s.beamWidth; in.seed = hashMix(seedBase, 31, (uint64_t) v);
            in.silent.assign((size_t) (total / st), 0);
            auto silence = [&](int a, int b) { for (int t = a; t < b && t < total; t += st) in.silent[(size_t) (t / st)] = 1; };
            silence(0, entered[(size_t) v]);
            for (auto& x : silences) if (x.voice == v) silence(x.start, x.end);
            suggestRhythm(in, v, 41 + (uint64_t) v);
            auto out = fillVoice(in);
            cost += out.cost;
            for (auto& e : out.notes) {
                lines[(size_t) v].push_back(e);
                const Section* sec = &sections.back();
                for (auto& x : sections) if (e.start >= x.start && e.start < x.end) { sec = &x; break; }
                Module* m = nullptr;
                for (auto& f : freeModules) if (f.voice == v && f.start == sec->start) m = &f;
                if (!m) {
                    Module f; f.kind = ModuleKind::Free; f.voice = v; f.start = sec->start; f.length = sec->end - sec->start; f.formula = "свободный контрапункт";
                    freeModules.push_back(f); m = &freeModules.back();
                }
                m->notes.push_back({e.pitch, e.start, e.dur(), 74, false, -1});
            }
            auto& l = lines[(size_t) v];
            std::sort(l.begin(), l.end(), [](const Ev& a, const Ev& b) { return a.start < b.start; });
        }
        for (auto& m : freeModules) res.modules.push_back(std::move(m));
        std::stable_sort(res.modules.begin(), res.modules.end(), [](const Module& a, const Module& b) { return a.start != b.start ? a.start < b.start : a.voice < b.voice; });
    }
};

} // namespace

FugueResult generateFugue(const Project& p, const GenerateOptions& o) {
    const auto t0 = std::chrono::steady_clock::now();
    if (p.settings.voices < 2 || p.settings.voices > kMaxVoices) throw GenerationError("Число голосов должно быть от 2 до 5.");
    FugueResult best;
    size_t bestBad = 0;
    for (int i = 0; i < std::max(1, o.attempts); ++i) {
        FugueResult r = Builder(p, hashMix((uint64_t) p.settings.seed, (uint64_t) i, 5), o.cancel).run();
        r.violations = validateResult(r, p.settings);
        // Dropped requirements weigh more than style.
        r.cost += (int64_t) r.warnings.size() * 400;
        if (i == 0 || r.violations.size() < bestBad || (r.violations.size() == bestBad && r.cost < best.cost)) { bestBad = r.violations.size(); best = std::move(r); }
    }
    best.seed = p.settings.seed;
    best.millis = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return best;
}

FugueResult generate(const Project& p, const GenerateOptions& o) { return p.settings.crabMode ? generateCrab(p) : generateFugue(p, o); }

} // namespace fugue
