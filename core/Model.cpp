#include "Model.h"
#include <algorithm>

namespace fugue {

static const char* kKindIds[] = {"subject", "answer", "countersubject", "episode", "free", "cadence", "pedal", "stretto", "crab", "locked"};
static const char* kKindRu[] = {"тема", "ответ", "противосложение", "эпизод", "свободный контрапункт", "каденция", "педаль", "стретто", "крабий канон", "зафиксированные ноты"};
static const char* kKindShort[] = {"S", "A", "CS", "E", "", "Cad", "Ped", "Str", "Crab", "Lock"};
const char* moduleKindId(ModuleKind k) { return kKindIds[(int) k]; }
const char* moduleKindRu(ModuleKind k) { return kKindRu[(int) k]; }
const char* moduleShort(ModuleKind k) { return kKindShort[(int) k]; }

std::vector<VoiceRange> defaultRanges(int voices) {
    const VoiceRange s{60, 81}, a{53, 74}, t{48, 69}, b{40, 62};
    switch (voices) {
        case 2: return {s, t};
        case 3: return {s, a, b};
        case 4: return {s, a, t, b};
        default: return {s, {57, 77}, a, t, b};
    }
}

bool Settings::operator==(const Settings& o) const {
    auto sameRanges = ranges.size() == o.ranges.size() && std::equal(ranges.begin(), ranges.end(), o.ranges.begin(),
        [](auto& a, auto& b) { return a.lo == b.lo && a.hi == b.hi; });
    return sameRanges && voices == o.voices && key == o.key && answer == o.answer && plan == o.plan && episodeBars == o.episodeBars
        && stretto == o.stretto && strettoOffset == o.strettoOffset && strettoTranspose == o.strettoTranspose && pedal == o.pedal
        && strict == o.strict && density == o.density && seed == o.seed && beamWidth == o.beamWidth && rules == o.rules
        && voiceTransforms == o.voiceTransforms && entryTransforms == o.entryTransforms && crabMode == o.crabMode
        && crabOffset == o.crabOffset && crabInterval == o.crabInterval;
}
bool Project::operator==(const Project& o) const {
    return subject == o.subject && countersubject == o.countersubject && subjectLength == o.subjectLength && grid == o.grid
        && settings == o.settings && locked == o.locked && ui == o.ui;
}

std::vector<Notes> FugueResult::voiceNotes() const {
    std::vector<Notes> out((size_t) voices);
    for (auto& m : modules) for (auto& n : m.notes) out[(size_t) m.voice].push_back(n);
    for (auto& v : out) sortNotes(v);
    return out;
}

// ---- writing ----
static Json noteJson(const Note& n) {
    Json j = Json::object();
    j.set("pitch", n.pitch); j.set("startTicks", n.start); j.set("durTicks", n.dur); j.set("velocity", n.velocity);
    if (n.locked) j.set("locked", true);
    if (n.src >= 0) j.set("src", n.src);
    return j;
}
static Json notesJson(const Notes& ns) { Json a = Json::array(); for (auto& n : ns) a.push(noteJson(n)); return a; }
static Json keyJson(const Key& k) { Json j = Json::object(); j.set("tonic", k.tonic); j.set("mode", modeId(k.mode)); return j; }
static Json transformsJson(const std::map<int, Transformation>& m, const char* idx) {
    Json a = Json::array();
    for (auto& kv : m) { Json j = Json::object(); j.set(idx, kv.first); j.set("transform", encode(kv.second)); a.push(j); }
    return a;
}

Json toJson(const Project& p) {
    const Settings& s = p.settings;
    Json j = Json::object();
    j.set("ppq", kPpq);
    j.set("subjectLengthTicks", p.subjectLength);
    j.set("gridTicks", p.grid);
    j.set("subject", notesJson(p.subject));
    j.set("countersubject", notesJson(p.countersubject));
    Json g = Json::object();
    g.set("voices", s.voices); g.set("key", keyJson(s.key)); g.set("answer", s.answer == AnswerType::Tonal ? "tonal" : "real");
    g.set("plan", s.plan); g.set("episodeBars", s.episodeBars);
    g.set("stretto", s.stretto); g.set("strettoOffset", s.strettoOffset); g.set("strettoTranspose", s.strettoTranspose);
    g.set("pedal", s.pedal); g.set("strict", s.strict); g.set("density", s.density); g.set("seed", s.seed); g.set("beamWidth", s.beamWidth);
    Json r = Json::object();
    for (int i = 0; i < kNumRules; ++i) r.set(ruleId((Rule) i), s.rules.on[i]);
    r.set("maxLeap", s.rules.maxLeap); r.set("allowTritoneLeap", s.rules.allowTritoneLeap);
    g.set("rules", r);
    Json rg = Json::array();
    for (auto& v : s.ranges) { Json x = Json::object(); x.set("lo", v.lo); x.set("hi", v.hi); rg.push(x); }
    g.set("ranges", rg);
    g.set("voiceTransforms", transformsJson(s.voiceTransforms, "voice"));
    g.set("entryTransforms", transformsJson(s.entryTransforms, "entry"));
    g.set("crabMode", s.crabMode); g.set("crabOffset", s.crabOffset); g.set("crabInterval", s.crabInterval);
    j.set("settings", g);
    Json l = Json::array();
    for (auto& x : p.locked) { Json n = noteJson(x.note); n.set("voice", x.voice); l.push(n); }
    j.set("lockedNotes", l);
    Json u = Json::object();
    for (auto& kv : p.ui) u.set(kv.first, kv.second);
    j.set("ui", u);
    return j;
}

Json toJson(const FugueResult& r) {
    Json j = Json::object();
    j.set("voices", r.voices); j.set("lengthTicks", r.length); j.set("seed", r.seed); j.set("cost", r.cost);
    if (r.crab) { j.set("crab", true); j.set("crabAxis", r.crabAxis); }
    Json ks = Json::array();
    for (auto& k : r.keys) { Json x = keyJson(k.key); x.set("startTicks", k.start); ks.push(x); }
    j.set("keys", ks);
    Json rg = Json::array();
    for (auto& v : r.ranges) { Json x = Json::object(); x.set("lo", v.lo); x.set("hi", v.hi); rg.push(x); }
    j.set("ranges", rg);
    Json ms = Json::array();
    for (auto& m : r.modules) {
        Json x = Json::object();
        x.set("kind", moduleKindId(m.kind)); x.set("voice", m.voice); x.set("startTicks", m.start); x.set("lengthTicks", m.length);
        x.set("entry", m.entry); x.set("label", m.label); x.set("formula", m.formula); x.set("notes", notesJson(m.notes));
        ms.push(x);
    }
    j.set("modules", ms);
    Json vs = Json::array();
    for (auto& v : r.violations) {
        Json x = Json::object();
        x.set("rule", ruleId(v.rule)); x.set("tick", v.tick); x.set("voiceA", v.voiceA); x.set("voiceB", v.voiceB);
        x.set("pitchA", v.pitchA); x.set("pitchB", v.pitchB); x.set("text", v.text);
        vs.push(x);
    }
    j.set("violations", vs);
    Json w = Json::array();
    for (auto& s : r.warnings) w.push(s);
    j.set("warnings", w);
    return j;
}

// ---- reading ----
namespace {
int getInt(const Json& j, const char* k, int def, int lo, int hi) {
    auto* v = j.find(k);
    if (!v) return def;
    int64_t x = v->asInt(k);
    if (x < lo || x > hi)
        throw JsonError(std::string("Поле «") + k + "»: значение " + std::to_string(x) + " вне диапазона " + std::to_string(lo) + "…" + std::to_string(hi));
    return (int) x;
}
bool getBool(const Json& j, const char* k, bool def) { auto* v = j.find(k); return v ? v->asBool(k) : def; }
std::string getStr(const Json& j, const char* k, const std::string& def) { auto* v = j.find(k); return v ? v->asString(k) : def; }
const std::vector<Json>& getArr(const Json& j, const char* k) {
    static const std::vector<Json> none;
    auto* v = j.find(k);
    return v ? v->asArray(k) : none;
}
constexpr int kMaxTick = 4000 * kBar;

Note readNote(const Json& j) {
    j.requireObject("note");
    for (auto* k : {"pitch", "startTicks", "durTicks"})
        if (!j.find(k)) throw JsonError(std::string("В ноте нет обязательного поля «") + k + "»");
    Note n;
    n.pitch = getInt(j, "pitch", 60, 0, 127);
    n.start = getInt(j, "startTicks", 0, 0, kMaxTick);
    n.dur = getInt(j, "durTicks", 1, 1, kMaxTick);
    n.velocity = getInt(j, "velocity", 90, 1, 127);
    n.locked = getBool(j, "locked", false);
    n.src = getInt(j, "src", -1, -1, 100000);
    return n;
}
Notes readNotes(const Json& j, const char* k) {
    Notes out;
    for (auto& x : getArr(j, k)) out.push_back(readNote(x));
    if (out.size() > 20000) throw JsonError(std::string("Поле «") + k + "»: слишком много нот");
    sortNotes(out);
    return out;
}
Key readKey(const Json& j) {
    j.requireObject("key");
    Key k;
    k.tonic = getInt(j, "tonic", 0, 0, 11);
    auto m = getStr(j, "mode", "major");
    for (int i = 0; i < kNumModes; ++i) if (m == modeId((Mode) i)) { k.mode = (Mode) i; return k; }
    throw JsonError("Неизвестный лад «" + m + "»");
}
std::map<int, Transformation> readTransforms(const Json& j, const char* k, const char* idx) {
    std::map<int, Transformation> out;
    for (auto& x : getArr(j, k)) {
        x.requireObject(k);
        Transformation t; std::string err;
        if (!decode(getStr(x, "transform", ""), t, err)) throw JsonError(err);
        out[getInt(x, idx, 0, 0, 64)] = t;
    }
    return out;
}
} // namespace

Project projectFromJson(const Json& j) {
    j.requireObject("project");
    int ppq = getInt(j, "ppq", kPpq, 1, 100000);
    if (ppq != kPpq) throw JsonError("Поддерживается только ppq = " + std::to_string(kPpq));
    Project p;
    p.subjectLength = getInt(j, "subjectLengthTicks", 2 * kBar, kPpq, 16 * kBar);
    p.grid = getInt(j, "gridTicks", kDefaultGrid, 20, kBar);
    p.subject = readNotes(j, "subject");
    p.countersubject = readNotes(j, "countersubject");
    if (auto* g = j.find("settings")) {
        g->requireObject("settings");
        Settings& s = p.settings;
        s.voices = getInt(*g, "voices", 3, 2, kMaxVoices);
        if (auto* k = g->find("key")) s.key = readKey(*k);
        auto ans = getStr(*g, "answer", "tonal");
        if (ans != "tonal" && ans != "real") throw JsonError("Неизвестный тип ответа «" + ans + "»");
        s.answer = ans == "tonal" ? AnswerType::Tonal : AnswerType::Real;
        s.plan = getStr(*g, "plan", s.plan);
        std::vector<Area> areas; std::string err;
        if (!parsePlan(s.plan, areas, err)) throw JsonError(err);
        s.episodeBars = getInt(*g, "episodeBars", 1, 0, 4);
        s.stretto = getBool(*g, "stretto", false);
        s.strettoOffset = getInt(*g, "strettoOffset", 2 * kPpq, kPpq / 4, 16 * kBar);
        s.strettoTranspose = getInt(*g, "strettoTranspose", 99, -24, 99);
        s.pedal = getBool(*g, "pedal", false);
        s.strict = getBool(*g, "strict", true);
        s.density = getInt(*g, "density", 50, 0, 100);
        if (auto* v = g->find("seed")) s.seed = v->asInt("seed");
        s.beamWidth = getInt(*g, "beamWidth", 48, 4, 1000);
        if (auto* r = g->find("rules")) {
            r->requireObject("rules");
            for (int i = 0; i < kNumRules; ++i) s.rules.on[i] = getBool(*r, ruleId((Rule) i), true);
            s.rules.maxLeap = getInt(*r, "maxLeap", 12, 2, 24);
            s.rules.allowTritoneLeap = getBool(*r, "allowTritoneLeap", false);
        }
        for (auto& x : getArr(*g, "ranges")) {
            x.requireObject("ranges");
            VoiceRange v{getInt(x, "lo", 36, 0, 127), getInt(x, "hi", 84, 0, 127)};
            if (v.hi - v.lo < 12) throw JsonError("Диапазон голоса должен быть не меньше октавы");
            s.ranges.push_back(v);
        }
        if (!s.ranges.empty() && (int) s.ranges.size() != s.voices) throw JsonError("Число диапазонов не совпадает с числом голосов");
        s.voiceTransforms = readTransforms(*g, "voiceTransforms", "voice");
        s.entryTransforms = readTransforms(*g, "entryTransforms", "entry");
        s.crabMode = getBool(*g, "crabMode", false);
        s.crabOffset = getInt(*g, "crabOffset", 0, 0, 16 * kBar);
        s.crabInterval = getInt(*g, "crabInterval", 99, -36, 99);
    }
    for (auto& x : getArr(j, "lockedNotes")) p.locked.push_back({getInt(x, "voice", 0, 0, kMaxVoices - 1), readNote(x)});
    if (auto* u = j.find("ui")) {
        u->requireObject("ui");
        for (auto* k : {"split", "theme", "cs", "panel"}) if (auto* v = u->find(k)) p.ui[k] = v->asString(k);
    }
    return p;
}

FugueResult resultFromJson(const Json& j) {
    j.requireObject("result");
    FugueResult r;
    r.voices = getInt(j, "voices", 0, 0, kMaxVoices);
    r.length = getInt(j, "lengthTicks", 0, 0, kMaxTick);
    if (auto* v = j.find("seed")) r.seed = v->asInt("seed");
    if (auto* v = j.find("cost")) r.cost = v->asInt("cost");
    r.crab = getBool(j, "crab", false);
    r.crabAxis = getInt(j, "crabAxis", 0, 0, kMaxTick);
    for (auto& k : getArr(j, "keys")) r.keys.push_back({getInt(k, "startTicks", 0, 0, kMaxTick), readKey(k)});
    for (auto& x : getArr(j, "ranges")) { x.requireObject("ranges"); r.ranges.push_back({getInt(x, "lo", 0, 0, 127), getInt(x, "hi", 127, 0, 127)}); }
    if (!r.ranges.empty() && (int) r.ranges.size() != r.voices) throw JsonError("Число диапазонов не совпадает с числом голосов");
    for (auto& x : getArr(j, "modules")) {
        x.requireObject("modules");
        Module m;
        auto id = getStr(x, "kind", "free");
        bool found = false;
        for (int i = 0; i < 10; ++i) if (id == kKindIds[i]) { m.kind = (ModuleKind) i; found = true; }
        if (!found) throw JsonError("Неизвестный тип модуля «" + id + "»");
        m.voice = getInt(x, "voice", 0, 0, kMaxVoices - 1);
        if (m.voice >= r.voices) throw JsonError("Модуль ссылается на несуществующий голос");
        m.start = getInt(x, "startTicks", 0, 0, kMaxTick);
        m.length = getInt(x, "lengthTicks", 0, 0, kMaxTick);
        m.entry = getInt(x, "entry", -1, -1, 1000);
        m.label = getStr(x, "label", "");
        m.formula = getStr(x, "formula", "");
        m.notes = readNotes(x, "notes");
        r.modules.push_back(std::move(m));
    }
    for (auto& x : getArr(j, "violations")) {
        x.requireObject("violations");
        Violation v;
        auto id = getStr(x, "rule", "");
        for (int i = 0; i < kNumRules; ++i) if (id == ruleId((Rule) i)) v.rule = (Rule) i;
        v.tick = getInt(x, "tick", 0, 0, kMaxTick);
        v.voiceA = getInt(x, "voiceA", 0, 0, kMaxVoices); v.voiceB = getInt(x, "voiceB", -1, -1, kMaxVoices);
        v.pitchA = getInt(x, "pitchA", 0, 0, 127); v.pitchB = getInt(x, "pitchB", 0, 0, 127);
        v.text = getStr(x, "text", "");
        r.violations.push_back(v);
    }
    for (auto& w : getArr(j, "warnings")) r.warnings.push_back(w.asString("warnings"));
    return r;
}

std::string saveDocument(const Document& d) {
    Json j = Json::object();
    j.set("format", "fugueforge");
    j.set("version", kSchemaVersion);
    j.set("project", toJson(d.project));
    if (d.hasResult) j.set("result", toJson(d.result));
    return j.dump() + "\n";
}

Document loadDocument(const std::string& text) {
    Json j = Json::parse(text);
    j.requireObject("документ");
    if (getStr(j, "format", "") != "fugueforge") throw JsonError("Это не файл FugueForge: нет поля format = \"fugueforge\"");
    int version = getInt(j, "version", 1, 1, 1000000);
    if (version > kSchemaVersion)
        throw JsonError("Файл создан более новой версией плагина (схема " + std::to_string(version) + ", поддерживается до " + std::to_string(kSchemaVersion) + ")");
    Document d;
    // Version 1 kept the project fields at the top level and had no stored result.
    const Json* p = version == 1 ? &j : j.find("project");
    if (!p) throw JsonError("В файле нет раздела «project»");
    d.project = projectFromJson(*p);
    if (version >= 2)
        if (auto* r = j.find("result")) { d.result = resultFromJson(*r); d.hasResult = true; }
    return d;
}

} // namespace fugue
