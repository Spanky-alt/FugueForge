#include "Melody.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace fugue {

static std::string latinNotes(std::string s) {
    // Order matters: "соль" contains no other name, accidentals go first so that they stick to the note before them.
    static const char* const names[][2] = {
        {" диез", "#"}, {"-диез", "#"}, {"диез", "#"}, {" бемоль", "b"}, {"-бемоль", "b"}, {"бемоль", "b"}, {"\u266F", "#"}, {"\u266D", "b"},
        {"\u2013", "-"}, {"\u2014", "-"}, {"\u00A0", " "}, {"\uFEFF", ""}, {"пауза", "r"}, {"Пауза", "r"},
        {"соль", "G"}, {"Соль", "G"}, {"СОЛЬ", "G"}, {"до", "C"}, {"До", "C"}, {"ДО", "C"}, {"ре", "D"}, {"Ре", "D"}, {"РЕ", "D"},
        {"ми", "E"}, {"Ми", "E"}, {"МИ", "E"}, {"фа", "F"}, {"Фа", "F"}, {"ФА", "F"}, {"ля", "A"}, {"Ля", "A"}, {"ЛЯ", "A"}, {"си", "B"}, {"Си", "B"}, {"СИ", "B"}};
    for (auto& n : names) {
        const std::string from = n[0], to = n[1];
        for (size_t p = 0; (p = s.find(from, p)) != std::string::npos; p += to.size()) s.replace(p, from.size(), to);
    }
    return s;
}

static Notes parseStrict(const std::string& text) {
    if (text.size() > 100000) throw JsonError("Слишком длинный текст.");
    std::string clean = latinNotes(text);
    for (char& c : clean) if (c == ',' || c == ';' || c == '|' || c == '\t' || c == '\r' || c == '\n') c = ' ';
    std::istringstream in(clean);
    std::string tok;
    Notes out;
    int t = 0, dur = kPpq / 2, count = 0;
    auto bad = [&]() -> JsonError {
        size_t cut = std::min<size_t>(tok.size(), 24);
        while (cut < tok.size() && cut > 0 && ((unsigned char) tok[cut] & 0xC0) == 0x80) --cut;      // not inside a character
        return JsonError("Не понимаю «" + tok.substr(0, cut) + "». Пишите ноты так: C4 D4/8 F#4/4. r/8");
    };
    while (in >> tok) {
        if (++count > 2000) throw JsonError("Слишком длинная мелодия.");
        size_t p = 0;
        bool rest = false;
        int pitch = 0;
        const char c = (char) std::toupper((unsigned char) tok[0]);
        if (c == 'R' || c == '-') { rest = true; ++p; }
        else if (std::isdigit((unsigned char) c)) {
            while (p < tok.size() && std::isdigit((unsigned char) tok[p]) && p < 3) pitch = pitch * 10 + (tok[p++] - '0');
            if (pitch < 24 || pitch > 108) throw bad();
        }
        else {
            static const int pcs[] = {9, 11, 0, 2, 4, 5, 7};
            if (c != 'H' && (c < 'A' || c > 'G')) throw bad();
            pitch = c == 'H' ? 11 : pcs[c - 'A'];
            ++p;
            while (p < tok.size() && (tok[p] == '#' || tok[p] == 'b')) pitch += tok[p++] == '#' ? 1 : -1;
            const size_t digits = p;
            const bool negative = p < tok.size() && tok[p] == '-';
            if (negative) ++p;
            int octave = 0;
            const size_t first = p;
            while (p < tok.size() && std::isdigit((unsigned char) tok[p]) && p < first + 2) octave = octave * 10 + (tok[p++] - '0');
            if (p == first) { p = digits; if (p != tok.size() && tok[p] != '/') throw bad(); octave = 4; }     // no octave: the middle one
            pitch += 12 * ((negative ? -octave : octave) + 1);
            if (pitch < 0 || pitch > 127) throw bad();
        }
        if (p < tok.size() && tok[p] == '/') {
            int v = 0;
            const size_t first = ++p;
            while (p < tok.size() && std::isdigit((unsigned char) tok[p]) && p < first + 2) v = v * 10 + (tok[p++] - '0');
            if (v != 1 && v != 2 && v != 4 && v != 8 && v != 16 && v != 32) throw bad();
            dur = kBar / v;
            if (p < tok.size() && tok[p] == '.') { dur += dur / 2; ++p; }
        }
        if (p != tok.size()) throw bad();
        if (!rest) { Note n; n.pitch = pitch; n.start = t; n.dur = dur; n.velocity = 96; out.push_back(n); }
        t += dur;
    }
    if (out.empty()) throw JsonError("В тексте нет нот.");
    return out;
}

Notes parseMelodyText(const std::string& text, bool* skipped) {
    if (skipped) *skipped = false;
    try { return parseStrict(text); }
    catch (const JsonError&) {
        if (text.size() > 100000) throw;
        std::string clean = latinNotes(text), tok, found;
        for (char& c : clean) if (std::string(" \t\r\n,;|()[]{}<>\"'`*_:=").find(c) != std::string::npos) c = ' ';
        std::istringstream in(clean);
        int notes = 0;
        while (in >> tok) {
            while (tok.size() > 2 && tok.back() == '.' && tok.find('/') == std::string::npos) tok.pop_back();     // end of a sentence
            const std::string head = tok.substr(0, tok.find('/'));
            const bool rest = tok.size() > 2 && (tok[0] == 'r' || tok[0] == 'R') && tok[1] == '/';
            const bool note = head.size() >= 2 && std::isalpha((unsigned char) head[0]) && std::isdigit((unsigned char) head.back());
            if (!rest && !note) continue;
            try { if (rest) parseStrict("C4 " + tok); else parseStrict(tok); } catch (const JsonError&) { continue; }
            notes += note;
            found += tok + " ";
        }
        if (notes < 3) throw;
        if (skipped) *skipped = true;
        return parseStrict(found);
    }
}

std::string notesToClipboard(const Notes& n) {
    Json j = Json::object();
    j.set("format", "fugueforge-notes");
    Json a = Json::array();
    for (auto& x : n) {
        Json k = Json::object();
        k.set("pitch", x.pitch); k.set("startTicks", x.start); k.set("durTicks", x.dur); k.set("velocity", x.velocity);
        a.push(k);
    }
    j.set("notes", a);
    return j.dump();
}

bool notesFromClipboard(const std::string& text, Notes& out) {
    try {
        const Json j = Json::parse(text);
        auto* f = j.find("format");
        if (!f || f->asString("format") != "fugueforge-notes" || !j.find("notes")) return false;
        out.clear();
        for (auto& k : j.find("notes")->asArray("notes")) {
            auto get = [&](const char* name, int64_t lo, int64_t hi) {
                auto* v = k.find(name);
                if (!v) throw JsonError(name);
                const auto x = v->asInt(name);
                if (x < lo || x > hi) throw JsonError(name);
                return (int) x;
            };
            Note n;
            n.pitch = get("pitch", 0, 127); n.start = get("startTicks", 0, 16 * kBar); n.dur = get("durTicks", 1, 16 * kBar); n.velocity = get("velocity", 1, 127);
            out.push_back(n);
        }
        sortNotes(out);
        return !out.empty();
    } catch (const JsonError&) { return false; }
}

Key detectKey(const Notes& n) {
    // Krumhansl-Kessler profiles, times 100.
    static const int prof[2][12] = {{635, 223, 348, 233, 438, 409, 252, 519, 239, 366, 229, 288},
                                    {633, 268, 352, 538, 260, 353, 254, 475, 398, 269, 334, 317}};
    double w[12] = {};
    for (auto& x : n) w[mod(x.pitch, 12)] += x.dur;
    double total = 0;
    for (double x : w) total += x;
    if (n.empty() || total <= 0) return {};
    Key best;
    double bestScore = -1e18;
    for (int m = 0; m < 2; ++m) {
        double mean = 0, norm = 0;
        for (int v : prof[m]) mean += v / 12.0;
        for (int v : prof[m]) norm += (v - mean) * (v - mean);
        norm = std::sqrt(norm);
        for (int t = 0; t < 12; ++t) {
            double s = 0;
            for (int pc = 0; pc < 12; ++pc) s += w[pc] / total * (prof[m][mod(pc - t, 12)] - mean) / norm;
            const int first = mod(n.front().pitch - t, 12), last = mod(n.back().pitch - t, 12);
            s += first == 0 ? 0.06 : first == 7 ? 0.03 : 0;
            s += last == 0 ? 0.08 : last == (m ? 3 : 4) || last == 7 ? 0.02 : 0;
            if (s > bestScore) { bestScore = s; best = {t, m ? Mode::Minor : Mode::Major}; }
        }
    }
    return best;
}

bool trimRepeats(Notes& n) {
    if (n.size() < 4) return false;
    const int last = n.back().start;
    for (int period = kBar; period * 2 <= ceilTo(last + 1, kBar); period += kBar) {
        size_t k = 0;
        while (k < n.size() && n[k].start < period) ++k;
        if (k < 2 || n.size() < 2 * k) continue;
        bool same = true;
        for (size_t i = k; i < n.size() && same; ++i) {
            same = n[i].pitch == n[i - k].pitch && n[i].start == n[i - k].start + period;
            // The very last note may have been cut off by the end of the recording.
            if (same && i + 1 < n.size()) same = n[i].dur == n[i - k].dur;
        }
        if (same) { n.resize(k); return true; }
    }
    return false;
}

bool loopCompleted(Notes n) {
    const size_t all = n.size();
    if (!trimRepeats(n)) return false;
    const bool oneBar = n.back().start < kBar;
    return all > n.size() * (oneBar ? 3 : 2);
}

PreparedMelody prepareMelody(Notes n, int grid) {
    PreparedMelody r;
    if (n.empty()) return r;
    sortNotes(n);
    const int first = floorDiv(quantize(n.front().start, grid), kBar) * kBar;     // a slightly early downbeat is still a downbeat
    for (auto& k : n) {
        const int e = quantize(k.end() - first, grid);
        k.start = quantize(k.start - first, grid);
        k.dur = std::max(grid, e - k.start);
        k.src = -1; k.locked = false;
    }
    r.reduced = normalizeMono(n);
    const auto before = n.size();
    n.erase(std::remove_if(n.begin(), n.end(), [](const Note& k) { return k.start >= 16 * kBar; }), n.end());
    r.reduced |= before != n.size();
    for (auto& k : n) k.dur = std::min(k.dur, 16 * kBar - k.start);
    int lo = 127, hi = 0;
    for (auto& k : n) { lo = std::min(lo, k.pitch); hi = std::max(hi, k.pitch); }
    int shift = 0;
    while (lo + shift < 24) shift += 12;
    while (hi + shift > 96 && lo + shift - 12 >= 24) shift -= 12;
    for (auto& k : n) k.pitch = std::min(127, k.pitch + shift);
    r.length = std::clamp(ceilTo(lineEnd(n), kPpq), kPpq, 16 * kBar);
    r.notes = std::move(n);
    return r;
}

} // namespace fugue
