// Checks of the processor and the editor without a host. Usage: fugue_plugin_check audio|stop|state|undo|editor|language|shots <folder> [en]
#include "Editor.h"
#include "Melody.h"
#include <cstdio>
#include <thread>
#if JUCE_WINDOWS
 #include "isolated_clipboard.h"
#endif
using namespace juce;

static int failures = 0;
#define EXPECT(x) do { if (!(x)) { ++failures; std::printf("FAILED line %d: %s\n", __LINE__, #x); } } while (false)

static void pump(int ms) { MessageManager::getInstance()->runDispatchLoopUntil(ms); }
static void waitForFugue(FugueProcessor& p) {
    p.requestGenerate();
    for (int i = 0; i < 500 && p.isGenerating(); ++i) pump(10);
    EXPECT(p.current().result != nullptr);
}

struct Head : AudioPlayHead {
    double ppq = 0, bpm = 120, loopA = 0, loopB = 0; bool playing = true, looping = false;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo i; i.setBpm(bpm); i.setPpqPosition(ppq); i.setIsPlaying(playing); i.setIsLooping(looping); i.setLoopPoints(LoopPoints{loopA, loopB});
        return i;
    }
};
struct Heard { double ppq; int channel, pitch; };

static std::vector<Heard> run(FugueProcessor& p, Head& h, double beats, double sr, int block) {
    std::vector<Heard> out;
    AudioBuffer<float> b(2, block);
    const double per = block / sr * h.bpm / 60.0;
    for (double done = 0; done < beats; done += per) {
        MidiBuffer m;
        p.processBlock(b, m);
        for (auto x : m) if (x.getMessage().isNoteOn()) {
            double at = h.ppq + x.samplePosition / sr * h.bpm / 60.0;
            if (h.looping && at >= h.loopB) at -= h.loopB - h.loopA;
            out.push_back({at, x.getMessage().getChannel(), x.getMessage().getNoteNumber()});
        }
        for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) { const float s = b.getSample(c, i); if (!std::isfinite(s) || std::abs(s) > 1.0f) { ++failures; std::puts("bad sample"); return out; } }
        h.ppq += per;
        if (h.looping && h.ppq >= h.loopB) h.ppq -= h.loopB - h.loopA;
    }
    return out;
}

static void audio() {
    for (double sr : {44100.0, 96000.0}) for (int block : {64, 1024}) {
        FugueProcessor p; Head h;
        p.setPlayHead(&h);
        p.prepareToPlay(sr, block);
        waitForFugue(p);
        p.params.getParameter("midiOut")->setValueNotifyingHost(1.0f);
        auto r = p.current().result;
        const double total = r->length / 480.0;
        auto heard = run(p, h, total + 1, sr, block);
        size_t want = 0;
        for (auto& v : r->voiceNotes()) want += v.size();
        EXPECT(heard.size() == want);
        size_t matched = 0;
        auto voices = r->voiceNotes();
        for (auto& e : heard) for (auto& n : voices[(size_t) e.channel - 1]) if (n.pitch == e.pitch && std::abs(n.start / 480.0 - e.ppq) < 0.01) { ++matched; break; }
        EXPECT(matched == want);

        // Host cycle over bars 2-3: two passes give the same notes.
        h.ppq = 4; h.looping = true; h.loopA = 4; h.loopB = 12;
        auto once = run(p, h, 8 - 1e-6, sr, block);
        auto twice = run(p, h, 8 - 1e-6, sr, block);
        EXPECT(once.size() > 4);
        EXPECT(std::abs((int) once.size() - (int) twice.size()) <= 4);     // notes held across the seam are re-struck
        for (auto& e : twice) EXPECT(e.ppq >= 3.9 && e.ppq < 12.01);

        // Stopping the host silences the plugin.
        h.playing = false; h.looping = false;
        run(p, h, 4, sr, block);
        AudioBuffer<float> b(2, block); MidiBuffer m;
        p.processBlock(b, m);
        EXPECT(b.getMagnitude(0, block) < 1.0e-3f);

        // Local playback, start offset, keyboard.
        p.togglePlay(true);
        EXPECT(run(p, h, 2, sr, block).size() >= 1);
        p.stop();
        MidiBuffer key; key.addEvent(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
        run(p, h, 2, sr, block);
        p.processBlock(b, key);
        float peak = 0; for (int i = 0; i < 20; ++i) { MidiBuffer none; p.processBlock(b, none); peak = jmax(peak, b.getMagnitude(0, block)); }
        EXPECT(peak > 0.01f);
        int pitch = 0, vel = 0;
        EXPECT(p.popInputNote(pitch, vel)); EXPECT(pitch == 60);
        h.playing = true; h.ppq = 0; p.params.getParameter("startBar")->setValueNotifyingHost(p.params.getParameter("startBar")->convertTo0to1(3.0f));
        auto late = run(p, h, 10, sr, block);
        EXPECT(!late.empty() && late.front().ppq >= 7.99);
        p.setPlayHead(nullptr);
    }
}
static void click(FugueEditor& e, const char* text) {
    for (auto* c : e.getChildren()) if (auto* b = dynamic_cast<TextButton*>(c)) if (b->getButtonText() == ru(text)) { b->triggerClick(); pump(60); return; }
    ++failures; std::printf("no button %s\n", text);
}
// The same without the message loop: nothing else, such as a timer, can come between the last sound and the button.
static void clickAtOnce(FugueEditor& e, const char* text) {
    for (auto* c : e.getChildren()) if (auto* b = dynamic_cast<TextButton*>(c)) if (b->getButtonText() == ru(text)) { b->onClick(); return; }
    ++failures; std::printf("no button %s\n", text);
}
// The Stop button as the user presses it, with Live stopped and running.
static void stopping() {
    FugueProcessor p; Head h;
    p.setPlayHead(&h);
    p.prepareToPlay(44100, 256);
    waitForFugue(p);
    p.params.getParameter("midiOut")->setValueNotifyingHost(1.0f);
    std::unique_ptr<FugueEditor> e(dynamic_cast<FugueEditor*>(p.createEditor()));
    auto silent = [&](int line) {
        run(p, h, 3, 44100, 256);
        const auto later = run(p, h, 6, 44100, 256);
        AudioBuffer<float> b(2, 256); MidiBuffer m;
        p.processBlock(b, m);
        if (!later.empty() || b.getMagnitude(0, 256) > 1.0e-3f || p.sounding) { ++failures; std::printf("still sounding, line %d\n", line); }
    };
    auto plays = [&](int line) { if (run(p, h, 6, 44100, 256).empty() || !p.sounding) { ++failures; std::printf("not playing, line %d\n", line); } };

    h.playing = false;                                          // Live stopped
    click(*e, "▶ Фуга"); plays(__LINE__); click(*e, "■ Стоп"); silent(__LINE__);
    click(*e, "▶ Тема"); plays(__LINE__); click(*e, "■ Стоп"); silent(__LINE__);
    e->keyPressed(KeyPress(KeyPress::spaceKey)); pump(60); plays(__LINE__); e->keyPressed(KeyPress(KeyPress::spaceKey)); pump(60); silent(__LINE__);

    h.playing = true; h.ppq = 0; plays(__LINE__);               // Live running
    click(*e, "■ Стоп"); silent(__LINE__);
    click(*e, "▶ Фуга"); plays(__LINE__);                       // rejoins the transport
    click(*e, "■ Стоп"); silent(__LINE__);
    h.playing = false; run(p, h, 1, 44100, 256);
    h.playing = true; h.ppq = 0; plays(__LINE__);               // a new start in Live plays again
    e->keyPressed(KeyPress(KeyPress::spaceKey)); pump(60); silent(__LINE__);

    h.playing = false; run(p, h, 1, 44100, 256);                // Live takes over a local playback and ends it
    click(*e, "▶ Фуга"); plays(__LINE__);
    h.playing = true; h.ppq = 0; plays(__LINE__);
    h.playing = false; silent(__LINE__);

    // Stop arriving from another thread in the middle of a block must not leave a note hanging.
    for (int i = 0; i < 300; ++i) {
        p.togglePlay(false); run(p, h, 0.5, 44100, 256);
        std::thread t([&] { p.stop(); });
        run(p, h, 0.05, 44100, 256);
        t.join();
    }
    silent(__LINE__);
    e.reset();
    p.setPlayHead(nullptr);
}
// Live plays a clip into the plugin; the recorded theme must equal the clip.
static void recording() {
    const auto clip = fugue::demoThemes()[1].project;           // a minor, two bars
    const double sr = 48000; const int block = 480;
    FugueProcessor p; Head h;
    p.setPlayHead(&h);
    p.prepareToPlay(sr, block);
    waitForFugue(p);
    p.params.getParameter("midiOut")->setValueNotifyingHost(1.0f);
    std::unique_ptr<FugueEditor> e(dynamic_cast<FugueEditor*>(p.createEditor()));
    bool fugueSounded = false, live = false;
    int blocks = 0;
    auto lit = [&] { for (auto* c : e->getChildren()) if (auto* b = dynamic_cast<Button*>(c)) if (b->getButtonText() == ru("● Запись")) return b->getToggleState(); return true; };
    // Plays `beats` of the clip, which begins at clipBeat and repeats every `loop` beats when loop > 0.
    auto play = [&](double beats, double clipBeat, double loop, bool hostRuns) {
        h.playing = hostRuns;
        const double per = block / sr * h.bpm / 60.0;
        for (double at = 0; at < beats - 1e-9; at += per) {
            AudioBuffer<float> b(2, block); MidiBuffer m;
            const double from = hostRuns ? h.ppq : at;
            for (auto& n : clip.subject) for (int k = 0; k < (loop > 0 ? 40 : 1); ++k) for (bool on : {false, true}) {
                const double t = clipBeat + k * loop + (on ? n.start : n.end()) / 480.0;
                if (t >= from - 1e-9 && t < from + per - 1e-9)
                    m.addEvent(on ? MidiMessage::noteOn(1, n.pitch, (uint8) 100) : MidiMessage::noteOff(1, n.pitch), jlimit(0, block - 1, (int) ((t - from) / per * block)));
            }
            p.processBlock(b, m);
            if (live && ++blocks % 25 == 0) pump(60);          // lets the window work while Live plays
            for (auto x : m) if (x.getMessage().isNoteOn()) fugueSounded = true;
            if (hostRuns) { h.ppq += per; if (h.looping && h.ppq >= h.loopB - 1e-9) h.ppq -= h.loopB - h.loopA; }
        }
    };
    // The take must end by itself. How soon depends on how busy the computer is, so wait for the event, not for a time.
    auto ended = [&] {
        for (int i = 0; i < 1000 && p.isRecording(); ++i) pump(10);
        EXPECT(!p.isRecording());
        for (int i = 0; e && i < 200 && lit(); ++i) pump(10);
    };
    auto check = [&](int line) {
        const auto x = *p.current().project;
        bool same = x.subject.size() == clip.subject.size();
        for (size_t i = 0; same && i < x.subject.size(); ++i) same = x.subject[i].pitch == clip.subject[i].pitch && x.subject[i].start == clip.subject[i].start && x.subject[i].dur == clip.subject[i].dur;
        if (!same || p.isRecording() || !(x.settings.key == clip.settings.key) || x.subjectLength != clip.subjectLength) {
            ++failures; std::printf("wrong take, line %d: %d notes, length %d, recording %d\n", line, (int) x.subject.size(), x.subjectLength, (int) p.isRecording());
        }
        for (int i = 0; i < 500 && p.isGenerating(); ++i) pump(10);
        EXPECT(p.current().result->violations.empty());
        p.undo(); pump(20); EXPECT(!(p.current().project->subject.size() == clip.subject.size() && p.current().project->subject[0].pitch == clip.subject[0].pitch));
    };
    // Clip in the arrangement at bar 5, Live is stopped at the end.
    click(*e, "● Запись"); EXPECT(p.isRecording());
    h.ppq = 14; play(11, 16, 0, true); play(0.2, 0, 0, false); ended(); check(__LINE__);
    EXPECT(!fugueSounded);
    // Looped session clip, finished with the button in the middle of the third pass; Live keeps running.
    h.ppq = 0; click(*e, "● Запись"); play(18, 0, 8, true); EXPECT(p.isRecording()); clickAtOnce(*e, "● Запись"); pump(30); check(__LINE__);
    play(2, 1000, 0, true); EXPECT(!fugueSounded);              // stays silent until asked to play
    play(0.2, 1000, 0, false);
    // Arrangement cycle exactly over the clip: the take ends at the seam.
    h.ppq = 4; h.looping = true; h.loopA = 4; h.loopB = 12; click(*e, "● Запись"); play(12, 4, 0, true); ended(); check(__LINE__);
    h.looping = false; play(0.2, 1000, 0, false);
    // Played by hand with Live stopped: the first note is the downbeat.
    click(*e, "● Запись"); play(12, 1.37, 0, false); click(*e, "● Запись"); pump(30); check(__LINE__);
    // The clip is over but Live runs on: the take ends by itself and the button goes out.
    h.ppq = 0; click(*e, "● Запись"); pump(60); EXPECT(lit());
    play(11, 0, 0, true); pump(100); EXPECT(p.isRecording()); play(3, 1000, 0, true); ended(); EXPECT(!lit()); check(__LINE__);
    play(0.2, 1000, 0, false);
    // The same for a looped clip, soon after the third pass begins.
    h.ppq = 0; live = true; click(*e, "● Запись"); play(18.5, 0, 8, true); live = false; ended(); EXPECT(!lit()); check(__LINE__);
    play(0.2, 1000, 0, false);
    // Live stops calling the plugin at all.
    h.ppq = 0; click(*e, "● Запись"); play(8.2, 0, 0, true); ended(); EXPECT(!lit()); check(__LINE__);
    play(0.2, 1000, 0, false);
    // Nothing arrives: nothing changes.
    const auto before = p.saveText();
    click(*e, "● Запись"); play(2, 1000, 0, true); click(*e, "● Запись"); EXPECT(p.saveText() == before); EXPECT(!p.isRecording());
    // Closing the window does not break a take.
    h.ppq = 0; click(*e, "● Запись"); e.reset(); play(9, 0, 0, true); play(0.2, 0, 0, false); ended(); check(__LINE__);
    p.startRecording(false);        // destroyed while armed
    p.setPlayHead(nullptr);
}
static void state() {
    FugueProcessor a, b;
    a.edit([](fugue::Project& p) { p = fugue::demoThemes()[2].project; p.settings.seed = 77; p.settings.density = 80; });
    waitForFugue(a);
    a.params.getParameter("vol2")->setValueNotifyingHost(0.3f);
    a.autoRegenerate = false;
    MemoryBlock m; a.getStateInformation(m);
    b.setStateInformation(m.getData(), (int) m.getSize());
    pump(20);
    EXPECT(a.saveText() == b.saveText());
    EXPECT(std::abs(b.params.getParameter("vol2")->getValue() - 0.3f) < 0.01f);
    EXPECT(!b.autoRegenerate);
    const auto good = b.saveText();
    b.setStateInformation("garbage", 7);
    b.setStateInformation(m.getData(), (int) m.getSize() / 2);
    EXPECT(b.saveText() == good); EXPECT(b.statusIsError);
}
static void undo() {
    FugueProcessor p;
    const auto start = p.saveText();
    p.edit([](fugue::Project& x) { x.settings.voices = 4; });
    p.edit([](fugue::Project& x) { x.subject.clear(); });
    p.edit([](fugue::Project&) {});                 // no change, no undo step
    const auto end = p.saveText();
    p.undo(); p.undo();
    EXPECT(p.saveText() == start); EXPECT(!p.canUndo());
    p.redo(); p.redo();
    EXPECT(p.saveText() == end); EXPECT(!p.canRedo());
    for (int i = 0; i < 5; ++i) p.edit([&](fugue::Project& x) { x.settings.density = i; }, true, "drag");
    p.undo(); EXPECT(p.saveText() == end);          // one gesture, one step
    p.requestGenerate(); pump(200);
    EXPECT(p.statusIsError);                        // empty theme: a message, no crash
    try { p.loadText("{}", true); EXPECT(false); } catch (const std::exception&) {}
    EXPECT(p.saveText() == end);
}

static MouseEvent mouse(Component& c, Point<float> at, Point<float> down, int mods, bool dragged, int clicks = 1) {
    return MouseEvent(Desktop::getInstance().getMainMouseSource(), at, ModifierKeys(mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, dragged);
}
static void gesture(ThemeRoll& r, Point<float> a, Point<float> b, int mods = ModifierKeys::leftButtonModifier) {
    r.mouseDown(mouse(r, a, a, mods, false));
    r.mouseDrag(mouse(r, (a + b) / 2, a, mods, true));
    r.mouseDrag(mouse(r, b, a, mods, true));
    r.mouseUp(mouse(r, b, a, mods, true));
}
// Dragging a value box up raises the value, down lowers it; sideways movement does nothing.
static void valueBoxes(FugueProcessor& p, FugueEditor& e) {
    NumBox* box = nullptr;
    for (auto* c : e.strip.getChildren()) if (auto* n = dynamic_cast<NumBox*>(c)) if (n->getTitle() == ru("Ритм")) box = n;
    EXPECT(box != nullptr);
    if (!box) return;
    auto density = [&] { return p.current().project->settings.density; };
    p.edit([](fugue::Project& x) { x.settings.density = 50; }); pump(20);
    auto drag = [&](Point<float> by, int mods = 0) {
        const Point<float> a(20, 10);
        const int m = ModifierKeys::leftButtonModifier | mods;
        box->mouseDown(mouse(*box, a, a, m, false));
        for (int i = 1; i <= 10; ++i) box->mouseDrag(mouse(*box, a + by * (i / 10.0f), a, m, true));
        box->mouseUp(mouse(*box, a + by, a, m, true));
        pump(20);
    };
    drag({0, -40}); const int up = density(); EXPECT(up > 60 && up < 75);
    drag({0, 60}); EXPECT(density() < up - 20);
    const int before = density();
    drag({80, 0}); EXPECT(density() == before);
    drag({0, -40}, ModifierKeys::shiftModifier); EXPECT(density() > before && density() < before + 5);
    drag({0, 1000}); EXPECT(density() == 0);
    drag({0, -1000}); EXPECT(density() == 100);
    box->mouseDoubleClick(mouse(*box, {20, 10}, {20, 10}, ModifierKeys::leftButtonModifier, false, 2)); pump(20);
    EXPECT(density() == 50);
    p.undo(); pump(20); EXPECT(density() == 100);           // the reset is one undo step
    // Typing: a digit opens the editor with that digit, Enter commits.
    e.addToDesktop(0); e.setVisible(true);
    EXPECT(box->keyPressed(KeyPress('7', ModifierKeys(), '7')));
    Label* label = nullptr;
    for (auto* c : box->getChildren()) if (auto* l = dynamic_cast<Label*>(c)) label = l;
    EXPECT(label && label->getCurrentTextEditor());
    if (label && label->getCurrentTextEditor()) {
        EXPECT(label->getCurrentTextEditor()->getText() == "7");
        label->getCurrentTextEditor()->setText("73"); label->hideEditor(false); pump(20);
        EXPECT(density() == 73);
    }
    e.removeFromDesktop();
}
// Every value box of the window reacts to a vertical drag and keeps the value it was given.
static void allValueBoxes(FugueProcessor& p, FugueEditor& e) {
    p.edit([](fugue::Project& x) { x = fugue::demoThemes()[0].project; x.settings.voices = 5; x.settings.stretto = true; x.settings.seed = 50; });
    waitForFugue(p); pump(50);
    int count = 0;
    auto check = [&](NumBox& b) {
        if (!b.isEnabled()) return;
        ++count;
        b.setValue((b.getMinimum() + b.getMaximum()) / 2, sendNotificationSync); pump(20);
        const double middle = b.getValue();
        auto drag = [&](float dy) {
            const Point<float> a(20, 10);
            // The value label covers the box, so real mouse events arrive through it.
            Component* target = &b;
            for (auto* c : b.getChildren()) if (dynamic_cast<Label*>(c)) target = c;
            b.mouseDown(mouse(*target, a, a, ModifierKeys::leftButtonModifier, false));
            for (int i = 1; i <= 15; ++i) { b.mouseDrag(mouse(*target, a.translated(0, dy * (float) i / 15), a, ModifierKeys::leftButtonModifier, true)); if (i % 5 == 0) pump(15); }
            b.mouseUp(mouse(*target, a.translated(0, dy), a, ModifierKeys::leftButtonModifier, true));
            pump(120);                      // the fugue is recalculated and the window refreshed meanwhile
        };
        drag(-45); const double up = b.getValue();
        drag(90); const double down = b.getValue();
        std::printf("  %s: %g, up %g, down %g\n", b.getTitle().isNotEmpty() ? b.getTitle().toRawUTF8() : b.getProperties()["help"].toString().toRawUTF8(), middle, up, down);
        EXPECT(up > middle); EXPECT(down < up);
        b.mouseDoubleClick(mouse(b, {20, 10}, {20, 10}, ModifierKeys::leftButtonModifier, false, 2)); pump(120);
        EXPECT(b.isDoubleClickReturnEnabled()); EXPECT(std::abs(b.getValue() - b.getDoubleClickReturnValue()) < 0.051);
        std::printf("      double click: %s\n", b.getTextFromValue(b.getValue()).toRawUTF8());
    };
    std::function<void(Component&)> walk = [&](Component& c) { for (auto* k : c.getChildren()) { if (auto* n = dynamic_cast<NumBox*>(k)) check(*n); else walk(*k); } };
    walk(e);
    std::printf("  value boxes: %d\n", count);
    EXPECT(count >= 14);
}
static void seeds(FugueProcessor& p, FugueEditor& e) {
    NumBox* box = nullptr;
    for (auto* c : e.strip.getChildren()) if (auto* n = dynamic_cast<NumBox*>(c)) if (n->getTitle() == "Seed") box = n;
    EXPECT(box != nullptr);
    if (!box) return;
    auto seed = [&] { return (int) p.current().project->settings.seed; };
    auto put = [&](int v) { p.edit([v](fugue::Project& x) { x.settings.seed = v; }); pump(30); };
    put(99); EXPECT(box->getMaximum() == 100.0);
    click(e, "Перегенерировать"); EXPECT(seed() == 100);
    click(e, "Перегенерировать"); EXPECT(seed() == 1);
    put(4321); EXPECT(seed() == 4321); EXPECT(box->getValue() == 4321.0);       // a project saved with the old range
    click(e, "Перегенерировать"); EXPECT(seed() == 1); EXPECT(box->getMaximum() == 100.0);
}
// Dropping and pasting a melody. The clipboard is simulated: the user's own one stays untouched.
static void melody(FugueProcessor& p, FugueEditor& e, String& board, File& boardFile) {
    waitForFugue(p);
    auto dir = File::getSpecialLocation(File::tempDirectory).getChildFile("FugueForge-check-" + Uuid().toString());
    dir.createDirectory();
    auto mid = dir.getChildFile(ru("мелодия.mid"));
    const auto want = fugue::demoThemes()[1].project;           // a minor
    auto bytes = fugue::writeMidi({1, 480, 120, {{"empty", {}}, {"tune", want.subject}}});
    mid.replaceWithData(bytes.data(), bytes.size());
    auto subject = [&] { return p.current().project->subject; };
    auto same = [&] { auto s = subject(); if (s.size() != want.subject.size()) return false; for (size_t i = 0; i < s.size(); ++i) if (s[i].pitch != want.subject[i].pitch || s[i].start != want.subject[i].start || s[i].dur != want.subject[i].dur) return false; return true; };
    const auto before = subject();

    EXPECT(e.isInterestedInFileDrag({mid.getFullPathName()})); EXPECT(!e.isInterestedInFileDrag({"a.wav"}));
    e.filesDropped({mid.getFullPathName()}, 10, 10); pump(20);
    EXPECT(same()); EXPECT(p.current().project->settings.key == want.settings.key); EXPECT(p.current().project->subjectLength == want.subjectLength);
    p.undo(); pump(20); EXPECT(subject() == before);

    boardFile = mid;
    e.keyPressed(KeyPress('V', ModifierKeys::commandModifier, 0)); pump(20); EXPECT(same());
    boardFile = File();
    board = "G4/4 A4/8 B4 C5/4 G4";
    e.keyPressed(KeyPress('V', ModifierKeys::commandModifier, 0)); pump(20);
    EXPECT(subject().size() == 5); EXPECT(!subject().empty() && subject()[0].pitch == 67);
    for (int i = 0; i < 500 && p.isGenerating(); ++i) pump(10);
    EXPECT(p.current().result && p.current().result->violations.empty());

    const auto kept = subject();
    for (auto* junk : {"привет", "", "{\"format\":\"x\"}"}) { board = ru(junk); e.pasteMelody(); EXPECT(subject() == kept); }
    mid.replaceWithText("not midi"); EXPECT(!e.importMidi(mid)); EXPECT(p.statusIsError); EXPECT(subject() == kept);

    e.roll.editCounter = true;                                  // the active layer receives the melody
    board = "E4/2 F4"; e.pasteMelody(); EXPECT(p.current().project->countersubject.size() == 2); EXPECT(subject() == kept);
    e.roll.editCounter = false;
    dir.deleteRecursively();
}
#if JUCE_WINDOWS
// The real Windows clipboard, but one that belongs to this process only.
static void clipboard() {
    FugueProcessor p;
    std::unique_ptr<FugueEditor> e(dynamic_cast<FugueEditor*>(p.createEditor()));
    const auto want = fugue::demoThemes()[1].project.subject;
    auto dir = File::getSpecialLocation(File::tempDirectory).getChildFile("FugueForge-check-" + Uuid().toString());
    dir.createDirectory();
    auto mid = dir.getChildFile(ru("моя мелодия.mid"));
    auto bytes = fugue::writeMidi({1, 480, 120, {{"tune", want}}});
    mid.replaceWithData(bytes.data(), bytes.size());
    auto subject = [&] { return p.current().project->subject; };
    auto reset = [&] { p.edit([](fugue::Project& x) { x.subject.clear(); }); pump(20); };
    auto paste = [&] { e->keyPressed(KeyPress('V', ModifierKeys::commandModifier, 0)); pump(20); };

    reset(); EXPECT(putFileOnClipboard(mid.getFullPathName().toWideCharPointer())); paste(); EXPECT(subject().size() == want.size());
    reset(); EXPECT(putTextOnClipboard(L"C4 D4/8 F#4/4 r/8 G4/2")); paste(); EXPECT(subject().size() == 4); EXPECT(e->roll.notice.isEmpty());
    reset(); EXPECT(putTextOnClipboard(ru("до ре ми фа").toWideCharPointer())); paste(); EXPECT(subject().size() == 4);
    reset(); EXPECT(putTextOnClipboard(mid.getFullPathName().quoted().toWideCharPointer())); paste(); EXPECT(subject().size() == want.size());
    reset(); EXPECT(putTextOnClipboard(L"C4 D4 E4")); holdClipboard(120); paste(); EXPECT(subject().size() == 3);       // held by another program
    const auto kept = subject();
    EXPECT(putTextOnClipboard(ru("просто текст").toWideCharPointer())); paste();
    EXPECT(subject() == kept); EXPECT(e->roll.notice.contains(ru("Запись")));
    // Copy and paste inside the plugin.
    e->keyPressed(KeyPress('A', ModifierKeys::commandModifier, 0)); e->keyPressed(KeyPress('C', ModifierKeys::commandModifier, 0)); paste();
    EXPECT(subject().size() == 6);
    for (char c : {'A', 'C', 'V', 'X', 'Z', 'Y'}) { const int k = letterKeyInRussianLayout(c); std::printf("  Russian layout, key %c: code %d\n", c, k); EXPECT(k == 0 || k == c); }
    dir.deleteRecursively();
}
#endif
static void editor() {
    FugueProcessor p;
    std::unique_ptr<FugueEditor> e(dynamic_cast<FugueEditor*>(p.createEditor()));
    String board; File boardFile;
    e->readClipboard = [&] { return board; }; e->writeClipboard = [&](const String& s) { board = s; }; e->clipboardFile = [&] { return boardFile; };
    melody(p, *e, board, boardFile);
    p.edit([](fugue::Project& x) { x = fugue::demoThemes()[0].project; });
    valueBoxes(p, *e);
    allValueBoxes(p, *e);
    seeds(p, *e);
    p.edit([](fugue::Project& x) { x.subject.clear(); });
    pump(50);
    auto& r = e->roll;
    auto notes = [&] { return p.current().project->subject; };
    auto at = [&](int pitch, int tick) { return r.noteRect({pitch, tick, 120}).getCentre(); };
    gesture(r, at(60, 0), at(60, 360));                                             // draw a quarter
    EXPECT(notes().size() == 1); EXPECT(notes()[0].pitch == 60 && notes()[0].start == 0 && notes()[0].dur == 480);
    gesture(r, at(60, 240), at(64, 720));                                           // move
    EXPECT(notes()[0].pitch == 64); EXPECT(notes()[0].start == 480); EXPECT(notes()[0].dur == 480);
    auto box = r.noteRect(notes()[0]);
    gesture(r, {box.getRight() - 1, box.getCentreY()}, {box.getRight() - 1 + box.getWidth(), box.getCentreY()});     // stretch
    EXPECT(notes()[0].dur == 960);
    e->keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)); pump(20);
    EXPECT(notes()[0].dur == 480);
    e->keyPressed(KeyPress('Y', ModifierKeys::commandModifier, 0)); pump(20);
    EXPECT(notes()[0].dur == 960);
    e->keyPressed(KeyPress('A', ModifierKeys::commandModifier, 0));
    e->keyPressed(KeyPress('C', ModifierKeys::commandModifier, 0));
    e->keyPressed(KeyPress('V', ModifierKeys::commandModifier, 0));
    EXPECT(notes().size() == 2); EXPECT(notes()[1].start == 1440);
    e->keyPressed(KeyPress(KeyPress::upKey)); EXPECT(notes()[1].pitch == 65);
    gesture(r, at(70, 0), at(58, 2880), ModifierKeys::rightButtonModifier);         // rubber band
    EXPECT(r.selectionCount() == 2);
    e->keyPressed(KeyPress(KeyPress::deleteKey)); EXPECT(notes().empty());
    e->keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)); pump(20); EXPECT(notes().size() == 2);
    r.mouseDoubleClick(mouse(r, at(64, 600), at(64, 600), ModifierKeys::leftButtonModifier, false, 2)); EXPECT(notes().size() == 1);

    p.edit([](fugue::Project& x) { x = fugue::demoThemes()[0].project; });
    waitForFugue(p); pump(50);
    auto res = p.current().result;
    const fugue::Module* m = nullptr;
    for (auto& x : res->modules) if (x.entry == 1) m = &x;
    auto c = e->view.noteRect(m->voice, m->notes[1]).getCentre();
    e->view.mouseDown(mouse(e->view, c, c, ModifierKeys::leftButtonModifier, false));
    EXPECT(e->view.hasPick()); EXPECT(e->view.pickText().contains(ru("Нота темы №2"))); EXPECT(r.highlight == 1);
    EXPECT(e->view.toggleLock()); EXPECT(p.current().project->locked.size() == 1);
    p.undo(); EXPECT(p.current().project->locked.empty());

    // Nothing may be clipped or overlap at the smallest and larger sizes.
    for (auto size : {Point<int>(980, 560), Point<int>(1232, 760), Point<int>(1900, 1000)}) {
        e->setSize(size.x, size.y);
        for (int i = 0; i < e->getNumChildComponents(); ++i) {
            auto* a = e->getChildComponent(i);
            if (!a->isVisible() || dynamic_cast<ResizableCornerComponent*>(a)) continue;
            if (a->getWidth() < 10 && a->getHeight() < 40) { ++failures; std::printf("too small %s at %d\n", a->getName().toRawUTF8(), size.x); }
            if (!e->getLocalBounds().contains(a->getBounds())) { ++failures; std::printf("clipped %s at %d\n", a->getName().toRawUTF8(), size.x); }
            for (int k = i + 1; k < e->getNumChildComponents(); ++k) {
                auto* b = e->getChildComponent(k);
                if (b->isVisible() && !dynamic_cast<ResizableCornerComponent*>(b) && a->getBounds().intersects(b->getBounds())) { ++failures; std::printf("overlap '%s' / '%s' at %d\n", a->getName().toRawUTF8(), b->getName().toRawUTF8(), size.x); }
            }
        }
    }
}
static void noRussian(Component& c, const char* where) {
    auto check = [&](const String& t) { if (t.containsAnyOf(ru("абвгдеёжзийклмнопрстуфхцчшщъыьэюяАБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ"))) { ++failures; std::printf("%s, not translated: %s\n", where, t.toRawUTF8()); } };
    if (auto* b = dynamic_cast<Button*>(&c)) check(b->getButtonText());
    if (auto* l = dynamic_cast<Label*>(&c)) check(l->getText());
    if (auto* s = dynamic_cast<Slider*>(&c)) check(s->getTextFromValue(s->getValue()));
    if (auto* b = dynamic_cast<ComboBox*>(&c)) { check(b->getText()); for (int i = 0; i < b->getNumItems(); ++i) check(b->getItemText(i)); }
    check(c.getTitle());
    check(tr(c.getProperties()["help"].toString()));
    for (auto* x : c.getChildren()) noRussian(*x, where);
}
static void languages() {
    FugueProcessor p, q;
    std::unique_ptr<FugueEditor> e(dynamic_cast<FugueEditor*>(p.createEditor())), other(dynamic_cast<FugueEditor*>(q.createEditor()));
    p.edit([](fugue::Project& x) { x = fugue::demoThemes()[1].project; x.settings.voices = 4; x.settings.stretto = x.settings.pedal = true; x.settings.voiceTransforms[0] = {{{fugue::OpKind::I}}, fugue::PitchMode::Diatonic}; });
    waitForFugue(p); pump(60);
    auto texts = [](Component& c) {
        StringArray out;
        std::function<void(Component&)> walk = [&](Component& x) {
            if (auto* b = dynamic_cast<Button*>(&x)) out.add(b->getButtonText());
            if (auto* b = dynamic_cast<ComboBox*>(&x)) for (int i = 0; i < b->getNumItems(); ++i) out.add(b->getItemText(i));
            if (auto* s = dynamic_cast<Slider*>(&x)) out.add(s->getTextFromValue(s->getValue()));
            for (auto* y : x.getChildren()) walk(*y);
        };
        walk(c);
        return out;
    };
    const auto russian = texts(*e);
    const auto document = p.saveText();
    auto pick = [&](const char* name) {
        std::function<bool(Component&)> press = [&](Component& c) {
            if (auto* b = dynamic_cast<TextButton*>(&c); b && b->getButtonText() == name) { b->onClick(); return true; }
            for (auto* x : c.getChildren()) if (press(*x)) return true;
            return false;
        };
        EXPECT(press(*e));
        pump(120);
    };
    EXPECT(russian.contains(ru("Сгенерировать")));
    pick("ENG");
    EXPECT(fugue::lang() == fugue::Lang::En); EXPECT(languageFile().loadFileAsString() == "en");
    EXPECT(texts(*e).contains("Generate")); EXPECT(texts(*other).contains("Generate"));      // the other instance follows
    noRussian(*e, "editor");
    EXPECT(p.saveText() == document); EXPECT(!p.isGenerating());                              // the music and the file stay as they were
    for (auto& m : p.current().result->modules) if (!m.notes.empty()) {
        auto c = e->view.noteRect(m.voice, m.notes[0]).getCentre();
        e->view.mouseDown(mouse(e->view, c, c, ModifierKeys::leftButtonModifier, false));
        EXPECT(!e->view.pickText().containsAnyOf(ru("аеоит")));
    }
    { FugueProcessor fresh; EXPECT(fresh.params.getParameter("gain")->getName(50) == "Volume"); EXPECT(fresh.params.getParameter("vol2")->getName(50) == "Voice 2: Volume"); }
    pick("RU");
    EXPECT(languageFile().loadFileAsString() == "ru"); EXPECT(texts(*e) == russian);
}
static void save(Component& c, const File& f, float scale) {
    auto img = c.createComponentSnapshot(c.getLocalBounds(), true, scale);
    f.deleteFile();
    FileOutputStream s(f);
    PNGImageFormat().writeImageToStream(img, s);
}
static void shots(const File& dir, bool english) {
    dir.createDirectory();
    FugueProcessor p;
    if (english) fugue::setLang(fugue::Lang::En);
    p.edit([](fugue::Project& x) { x = fugue::demoThemes()[1].project; x.settings.voices = 4; x.settings.stretto = true; });
    waitForFugue(p);
    std::unique_ptr<FugueEditor> e(dynamic_cast<FugueEditor*>(p.createEditor()));
    pump(60);
    for (auto s : {std::pair<const char*, float>{"main.png", 1.0f}, {"main-125.png", 1.25f}, {"main-150.png", 1.5f}}) save(*e, dir.getChildFile(s.first), s.second);
    e->setSize(980, 560); pump(20); save(*e, dir.getChildFile("small.png"), 1.0f);
    e->setSize(1232, 760);
    p.edit([](fugue::Project& x) { x.settings.voiceTransforms[0] = {{{fugue::OpKind::I}}, fugue::PitchMode::Diatonic}; x.settings.stretto = false; });
    waitForFugue(p); pump(60);
    e->view.focusViolation({fugue::Rule::Range, 5 * 1920}); 
    save(*e, dir.getChildFile("isomorphisms.png"), 1.0f);
    p.edit([](fugue::Project& x) { x = fugue::demoThemes().back().project; });
    waitForFugue(p); pump(60);
    save(*e, dir.getChildFile("crab.png"), 1.0f);
}

int main(int argc, char** argv) {
   #if JUCE_WINDOWS
    if (argc > 1 && std::strcmp(argv[1], "clipboard") == 0 && !isolateClipboard()) { std::puts("clipboard: FAILED, no window station of its own"); return 1; }
   #endif
    ScopedJuceInitialiser_GUI init;
    const String what = argc > 1 ? argv[1] : "";
    const TemporaryFile choice(".txt");         // never the user's own setting
    languageFile() = choice.getFile();
    languageFile().replaceWithText("ru");
    if (what == "audio") audio();
    else if (what == "state") state();
    else if (what == "stop") stopping();
    else if (what == "record") recording();
   #if JUCE_WINDOWS
    else if (what == "clipboard") clipboard();
   #endif
    else if (what == "undo") undo();
    else if (what == "editor") editor();
    else if (what == "language") languages();
    else if (what == "shots" && argc > 2) shots(File::getCurrentWorkingDirectory().getChildFile(String::fromUTF8(argv[2])), argc > 3 && String(argv[3]) == "en");
    else { std::puts("audio | stop | state | undo | editor | language | shots <folder> [en]"); return 2; }
    std::printf("%s: %s\n", what.toRawUTF8(), failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
