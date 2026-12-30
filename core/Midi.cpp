#include "Midi.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace fugue {

namespace {
using Bytes = std::vector<uint8_t>;
void be(Bytes& o, uint32_t v, int n) { for (int i = n - 1; i >= 0; --i) o.push_back(uint8_t(v >> (8 * i))); }
void varLen(Bytes& o, uint32_t v) {
    uint8_t buf[5]; int n = 0;
    do { buf[n++] = v & 127; v >>= 7; } while (v);
    while (n--) o.push_back(uint8_t(buf[n] | (n ? 128 : 0)));
}
void meta(Bytes& o, uint32_t delta, uint8_t type, const Bytes& d) {
    varLen(o, delta); o.push_back(0xFF); o.push_back(type); varLen(o, (uint32_t) d.size());
    o.insert(o.end(), d.begin(), d.end());
}
void chunk(Bytes& o, const char* id, const Bytes& d) { o.insert(o.end(), id, id + 4); be(o, (uint32_t) d.size(), 4); o.insert(o.end(), d.begin(), d.end()); }

struct Reader {
    const Bytes& d; size_t p, end;
    uint8_t u8() { if (p >= end) throw std::runtime_error("MIDI-файл повреждён: неожиданный конец данных"); return d[p++]; }
    uint32_t num(int n) { uint32_t v = 0; while (n--) v = v << 8 | u8(); return v; }
    uint32_t var() { uint32_t v = 0; for (int i = 0; i < 4; ++i) { auto b = u8(); v = v << 7 | (b & 127); if (!(b & 128)) return v; } throw std::runtime_error("MIDI-файл повреждён: неверная длина"); }
    void skip(size_t n) { if (n > end - p) throw std::runtime_error("MIDI-файл повреждён: неверный размер блока"); p += n; }
};
} // namespace

std::vector<uint8_t> writeMidi(const MidiFile& f) {
    Bytes out, h;
    be(h, 1, 2); be(h, (uint32_t) f.tracks.size() + 1, 2); be(h, (uint32_t) f.ppq, 2);
    chunk(out, "MThd", h);
    Bytes t;
    const std::string title = "FugueForge";
    meta(t, 0, 3, Bytes(title.begin(), title.end()));
    Bytes tempo; be(tempo, (uint32_t) std::llround(60000000.0 / std::clamp(f.bpm, 4.0, 999.0)), 3);
    meta(t, 0, 0x51, tempo);
    meta(t, 0, 0x58, {4, 2, 24, 8});
    meta(t, 0, 0x2F, {});
    chunk(out, "MTrk", t);
    int ch = 0;
    for (auto& tr : f.tracks) {
        struct E { int tick; int on; int pitch; int vel; };
        std::vector<E> ev;
        for (auto& n : tr.notes) { ev.push_back({n.start, 1, n.pitch, n.velocity}); ev.push_back({n.end(), 0, n.pitch, 0}); }
        std::stable_sort(ev.begin(), ev.end(), [](const E& a, const E& b) { return a.tick != b.tick ? a.tick < b.tick : a.on < b.on; });
        t.clear();
        meta(t, 0, 3, Bytes(tr.name.begin(), tr.name.end()));
        int last = 0;
        for (auto& e : ev) {
            varLen(t, uint32_t(e.tick - last)); last = e.tick;
            t.push_back(uint8_t((e.on ? 0x90 : 0x80) | ch)); t.push_back((uint8_t) e.pitch); t.push_back((uint8_t) (e.on ? e.vel : 0));
        }
        meta(t, 0, 0x2F, {});
        chunk(out, "MTrk", t);
        ch = (ch + 1) % 9;      // stays clear of the percussion channel
    }
    return out;
}

MidiFile readMidi(const std::vector<uint8_t>& data) {
    Reader r{data, 0, data.size()};
    if (r.num(4) != 0x4D546864) throw std::runtime_error("Это не MIDI-файл");
    uint32_t hl = r.num(4);
    if (hl < 6) throw std::runtime_error("MIDI-файл повреждён: неверный заголовок");
    MidiFile f;
    f.tracks.clear();
    f.format = (int) r.num(2);
    int count = (int) r.num(2);
    int div = (int) r.num(2);
    if (div & 0x8000 || div == 0) throw std::runtime_error("MIDI-файлы с SMPTE-временем не поддерживаются");
    r.skip(hl - 6);
    auto conv = [&](int64_t t) { return (int) ((t * kPpq + div / 2) / div); };
    for (int i = 0; i < count && r.p < r.end; ++i) {
        uint32_t id = r.num(4), len = r.num(4);
        size_t start = r.p;
        r.skip(len);
        if (id != 0x4D54726B) { --i; continue; }
        Reader t{data, start, start + len};
        MidiTrack tr;
        std::map<int, std::pair<int64_t, int>> open;
        int64_t tick = 0;
        uint8_t status = 0;
        auto close = [&](int pitch) {
            auto it = open.find(pitch);
            if (it == open.end()) return;
            Note n; n.pitch = pitch & 127; n.start = conv(it->second.first); n.dur = std::max(1, conv(tick) - n.start); n.velocity = it->second.second;
            tr.notes.push_back(n);
            open.erase(it);
        };
        while (t.p < t.end) {
            tick += t.var();
            if (tick > 100000000) throw std::runtime_error("MIDI-файл слишком длинный");
            uint8_t b = t.u8();
            if (b == 0xFF) {
                uint8_t type = t.u8(); uint32_t n = t.var(); size_t at = t.p; t.skip(n);
                if (type == 3) tr.name.assign(data.begin() + (long) at, data.begin() + (long) (at + n));
                if (type == 0x51 && n == 3) f.bpm = 60000000.0 / std::max(1, data[at] << 16 | data[at + 1] << 8 | data[at + 2]);
                if (type == 0x2F) break;
                continue;
            }
            if (b == 0xF0 || b == 0xF7) { t.skip(t.var()); continue; }
            uint8_t d1;
            if (b & 0x80) { status = b; d1 = t.u8(); }
            else { if (!status) throw std::runtime_error("MIDI-файл повреждён: нет статусного байта"); d1 = b; }
            int type = status & 0xF0;
            uint8_t d2 = (type == 0xC0 || type == 0xD0) ? 0 : t.u8();
            int key = (status & 15) << 8 | d1;
            if (type == 0x90 && d2) { close(key); open[key] = {tick, d2}; }
            else if (type == 0x80 || type == 0x90) close(key);
        }
        while (!open.empty()) close(open.begin()->first);
        sortNotes(tr.notes);
        f.tracks.push_back(std::move(tr));
    }
    f.ppq = kPpq;
    return f;
}

MidiFile fugueToMidi(const FugueResult& r, double bpm) {
    MidiFile f;
    f.bpm = bpm;
    auto voices = r.voiceNotes();
    for (int v = 0; v < r.voices; ++v) {
        std::string label;
        int first = 1 << 30;
        for (auto& m : r.modules)
            if (m.voice == v && m.start < first && (m.entry >= 0 || m.kind == ModuleKind::Crab)) { first = m.start; label = m.label; }
        f.tracks.push_back({"Voice " + std::to_string(v + 1) + (label.empty() ? "" : " (" + label + ")"), voices[(size_t) v]});
    }
    return f;
}

} // namespace fugue
