#include "Transform.h"
#include <algorithm>
#include <cstdio>
#include <sstream>

namespace fugue {

static int nearestInScale(int pitch, const Key& k) {
    for (int d = 0; d < 3; ++d) {
        if (inScale(pitch - d, k)) return pitch - d;
        if (inScale(pitch + d, k)) return pitch + d;
    }
    return pitch;
}

// Snaps to the scale while keeping the direction of every melodic step.
static void snapContour(const Notes& chromatic, Notes& out, const Key& k) {
    for (size_t i = 0; i < out.size(); ++i) {
        int p = nearestInScale(chromatic[i].pitch, k);
        if (i > 0) {
            int dir = chromatic[i].pitch - chromatic[i - 1].pitch, prev = out[i - 1].pitch;
            if (dir == 0) p = prev;
            while (dir > 0 && (p <= prev || !inScale(p, k))) ++p;
            while (dir < 0 && (p >= prev || !inScale(p, k))) --p;
        }
        out[i].pitch = p;
    }
}

Notes transpose(const Notes& in, int amount, const TransformContext& c) {
    Notes out = in;
    if (c.mode == PitchMode::Diatonic) {
        for (auto& n : out) { auto d = toDegree(n.pitch, c.key); d.step += amount; n.pitch = fromDegree(d, c.key); }
    } else {
        for (auto& n : out) n.pitch += amount;
        if (c.mode == PitchMode::Contour) { Notes chrom = out; snapContour(chrom, out, c.key); }
    }
    return out;
}

Notes invert(const Notes& in, const TransformContext& c) {
    Notes out = in;
    if (in.empty()) return out;
    int axis = c.axis >= 0 ? c.axis : in.front().pitch;
    if (c.mode == PitchMode::Diatonic) {
        // Mirrors scale steps. An alteration above step s mirrors to an alteration below step 2a-s,
        // which is re-spelled through the nearest pitch so that I∘I is the identity on scale tones.
        auto a = toDegree(axis, c.key);
        for (auto& n : out) {
            auto d = toDegree(n.pitch, c.key);
            d.step = 2 * a.step - d.step;
            d.alt = -d.alt;
            n.pitch = fromDegree(d, c.key);
        }
    } else {
        for (auto& n : out) n.pitch = 2 * axis - n.pitch;
        if (c.mode == PitchMode::Contour) { Notes chrom = out; snapContour(chrom, out, c.key); }
    }
    return out;
}

Notes retrograde(const Notes& in, int length) {
    Notes out = in;
    for (auto& n : out) n.start = length - n.start - n.dur;
    sortNotes(out);
    return out;
}

Notes scaleTime(const Notes& in, int num, int den, int grid) {
    Notes out = in;
    for (auto& n : out) {
        int s = n.start * num / den, e = n.end() * num / den;
        // Diminution may need half the grid; never collapse a note to zero.
        int g = std::max(1, num < den ? grid * num / den : grid);
        n.start = quantize(s, g);
        n.dur = std::max(g, quantize(e, g) - n.start);
    }
    return out;
}

int transformedLength(const Transformation& t, int length, int) {
    for (auto& o : t.ops) if (o.kind == OpKind::Scale) length = length * o.a / o.b;
    return length;
}

Notes apply(const Transformation& t, const Notes& in, TransformContext& c) {
    c.mode = t.mode;
    Notes n = in;
    for (auto& o : t.ops) {
        switch (o.kind) {
            case OpKind::T: n = transpose(n, o.a, c); break;
            case OpKind::I: n = invert(n, c); break;
            case OpKind::R: n = retrograde(n, c.length); break;
            case OpKind::Scale: n = scaleTime(n, o.a, o.b, c.grid); c.length = c.length * o.a / o.b; break;
        }
    }
    return n;
}

static std::string subscript(int v) {
    static const char* d[] = {"₀", "₁", "₂", "₃", "₄", "₅", "₆", "₇", "₈", "₉"};
    std::string s = v < 0 ? "₋" : "";
    for (char c : std::to_string(std::abs(v))) s += d[c - '0'];
    return s;
}
static std::string opName(const Op& o) {
    switch (o.kind) {
        case OpKind::T: return "T" + subscript(o.a);
        case OpKind::I: return "I";
        case OpKind::R: return "R";
        case OpKind::Scale: return o.b == 1 ? "×" + std::to_string(o.a) : o.a == 1 ? "÷" + std::to_string(o.b)
                                 : "×" + std::to_string(o.a) + "/" + std::to_string(o.b);
    }
    return "?";
}

std::string formula(const Transformation& t, const std::string& arg) {
    if (t.ops.empty()) return arg;
    std::string s;
    for (auto it = t.ops.rbegin(); it != t.ops.rend(); ++it) s += (s.empty() ? "" : "∘") + opName(*it);
    s += "(" + arg + ")";
    if (t.mode == PitchMode::Diatonic) s += " диат.";
    if (t.mode == PitchMode::Contour) s += " контур";
    return s;
}

std::string tag(const Transformation& t) {
    std::string s;
    for (auto it = t.ops.rbegin(); it != t.ops.rend(); ++it)
        s += (it->kind == OpKind::T || it->kind == OpKind::Scale) && !s.empty() ? " " + opName(*it) : opName(*it);
    return s;
}

std::string encode(const Transformation& t) {
    std::string s = t.mode == PitchMode::Diatonic ? "d:" : t.mode == PitchMode::Contour ? "k:" : "c:";
    for (size_t i = 0; i < t.ops.size(); ++i) {
        if (i) s += ",";
        auto& o = t.ops[i];
        if (o.kind == OpKind::T) s += "T" + std::to_string(o.a);
        if (o.kind == OpKind::I) s += "I";
        if (o.kind == OpKind::R) s += "R";
        if (o.kind == OpKind::Scale) s += "x" + std::to_string(o.a) + "/" + std::to_string(o.b);
    }
    return s;
}

bool decode(const std::string& text, Transformation& out, std::string& error) {
    out = {};
    error = "Неверная запись преобразования: «" + text + "»";
    if (text.size() < 2 || text[1] != ':') return false;
    if (text[0] == 'd') out.mode = PitchMode::Diatonic;
    else if (text[0] == 'k') out.mode = PitchMode::Contour;
    else if (text[0] != 'c') return false;
    std::istringstream in(text.substr(2));
    std::string tok;
    while (std::getline(in, tok, ',')) {
        int a = 0, b = 1; char extra;
        if (tok == "I") out.ops.push_back({OpKind::I});
        else if (tok == "R") out.ops.push_back({OpKind::R});
        else if (std::sscanf(tok.c_str(), "T%d%c", &a, &extra) == 1 && a >= -48 && a <= 48) out.ops.push_back({OpKind::T, a, 1});
        else if (std::sscanf(tok.c_str(), "x%d/%d%c", &a, &b, &extra) == 2 && a >= 1 && a <= 4 && b >= 1 && b <= 4) out.ops.push_back({OpKind::Scale, a, b});
        else return false;
        if (out.ops.size() > 8) return false;
    }
    error.clear();
    return true;
}

} // namespace fugue
