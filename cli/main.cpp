#include "../core/Generator.h"
#include "../core/Midi.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace fugue;

static std::string readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("Не удалось открыть файл: " + path);
    std::stringstream s; s << f.rdbuf();
    return s.str();
}
static void writeFile(const std::string& path, const std::string& data) {
    std::ofstream f(path, std::ios::binary);
    f.write(data.data(), (std::streamsize) data.size());
    if (!f) throw std::runtime_error("Не удалось записать файл: " + path);
}

static void report(const FugueResult& r) {
    long sounding = 0;
    std::vector<int> perVoice;
    for (auto& v : r.voiceNotes()) { int s = 0; for (auto& n : v) s += n.dur; sounding += s; perVoice.push_back(r.length ? 100 * s / r.length : 0); }
    size_t notes = 0;
    for (auto& m : r.modules) notes += m.notes.size();
    std::printf("bars=%d notes=%zu violations=%zu cost=%lld time=%.0fms fill%%=", r.length / kBar, notes, r.violations.size(), (long long) r.cost, r.millis);
    for (int x : perVoice) std::printf("%d ", x);
    std::printf("\n");
    for (auto& v : r.violations) std::printf("  ! bar %d beat %.2f: %s: %s\n", v.tick / kBar + 1, (v.tick % kBar) / (double) kPpq + 1, ruleNameRu(v.rule), v.text.c_str());
    for (auto& w : r.warnings) std::printf("  * %s\n", w.c_str());
}

static int usage() {
    std::puts("fugue_cli gen <in.fugue.json> [--seed N] [--voices N] [--out x.fugue.json] [--midi x.mid] [--bpm N]\n"
              "fugue_cli check <in.fugue.json>\n"
              "fugue_cli demos <folder>        write demo themes, results and MIDI\n"
              "fugue_cli bench                 all demos, 2-5 voices");
    return 2;
}

int main(int argc, char** argv) {
    try {
        if (argc < 2) return usage();
        std::string cmd = argv[1];
        if (cmd == "bench") {
            for (auto& d : demoThemes()) for (int v = 2; v <= 5; ++v) {
                if (d.project.settings.crabMode && v > 2) continue;
                d.project.settings.voices = v;
                std::printf("%s, %d: ", d.name.c_str(), v);
                report(generate(d.project));
            }
            return 0;
        }
        if (argc < 3) return usage();
        if (cmd == "demos") {
            int i = 0;
            for (auto& d : demoThemes()) {
                Document doc{d.project, generate(d.project), true};
                std::string base = std::string(argv[2]) + "/demo" + std::to_string(++i);
                writeFile(base + ".fugue.json", saveDocument(doc));
                auto m = writeMidi(fugueToMidi(doc.result, 90));
                writeFile(base + ".mid", std::string(m.begin(), m.end()));
                std::printf("%s: %s: ", base.c_str(), d.name.c_str());
                report(doc.result);
            }
            return 0;
        }
        Document doc = loadDocument(readFile(argv[2]));
        if (cmd == "check") {
            if (!doc.hasResult) throw std::runtime_error("В файле нет сгенерированной фуги");
            doc.result.violations = validateResult(doc.result, doc.project.settings);
            report(doc.result);
            return doc.result.violations.empty() ? 0 : 1;
        }
        if (cmd != "gen") return usage();
        std::string out, midi; double bpm = 90;
        for (int i = 3; i + 1 < argc; i += 2) {
            if (!std::strcmp(argv[i], "--seed")) doc.project.settings.seed = std::stoll(argv[i + 1]);
            else if (!std::strcmp(argv[i], "--voices")) { doc.project.settings.voices = std::stoi(argv[i + 1]); doc.project.settings.ranges.clear(); }
            else if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
            else if (!std::strcmp(argv[i], "--midi")) midi = argv[i + 1];
            else if (!std::strcmp(argv[i], "--bpm")) bpm = std::stod(argv[i + 1]);
            else return usage();
        }
        doc.result = generate(doc.project);
        doc.hasResult = true;
        report(doc.result);
        if (!out.empty()) writeFile(out, saveDocument(doc));
        if (!midi.empty()) { auto m = writeMidi(fugueToMidi(doc.result, bpm)); writeFile(midi, std::string(m.begin(), m.end())); }
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Ошибка: %s\n", e.what());
        return 1;
    }
}
