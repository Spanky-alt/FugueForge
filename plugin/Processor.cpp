#include "Processor.h"
#include "Editor.h"

using namespace fugue;

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    using namespace juce;
    loadLanguage();     // the host reads the parameter names once, when the plugin is loaded
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"gain", 1}, tr("Громкость"), NormalisableRange<float>(-60.0f, 6.0f, 0.1f), -3.0f,
                                                AudioParameterFloatAttributes().withLabel("dB")));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"follow", 1}, tr("Следовать за транспортом"), true));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"midiOut", 1}, "MIDI Out", false));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"startBar", 1}, tr("Начать с такта"), 1, 999, 1));
    for (int i = 1; i <= 5; ++i) {
        const String n(i);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{"vol" + n, 1}, tr(ru("Голос ") + n + ru(": громкость")), NormalisableRange<float>(-60.0f, 6.0f, 0.1f), 0.0f,
                                                    AudioParameterFloatAttributes().withLabel("dB")));
        l.add(std::make_unique<AudioParameterBool>(ParameterID{"mute" + n, 1}, tr(ru("Голос ") + n + ": Mute"), false));
        l.add(std::make_unique<AudioParameterBool>(ParameterID{"solo" + n, 1}, tr(ru("Голос ") + n + ": Solo"), false));
    }
    return l;
}

FugueProcessor::FugueProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "params", makeLayout()) {
    pGain = params.getRawParameterValue("gain"); pFollow = params.getRawParameterValue("follow");
    pMidiOut = params.getRawParameterValue("midiOut"); pStartBar = params.getRawParameterValue("startBar");
    for (int i = 0; i < 5; ++i) {
        const juce::String n(i + 1);
        pVol[i] = params.getRawParameterValue("vol" + n); pMute[i] = params.getRawParameterValue("mute" + n); pSolo[i] = params.getRawParameterValue("solo" + n);
    }
    Snapshot s;
    s.project = std::make_shared<Project>(demoThemes().front().project);
    setSnapshot(s);
    status = ru("Нарисуйте тему слева и нажмите «Сгенерировать».");
}

FugueProcessor::~FugueProcessor() {
    stopTimer();
    if (cancelFlag) cancelFlag->store(true);
    pool.removeAllJobs(true, 10000);
}

void FugueProcessor::say(const juce::String& s, bool error) {
    if (juce::MessageManager::existsAndIsCurrentThread()) { status = s; statusIsError = error; sendChangeMessage(); return; }
    juce::WeakReference<FugueProcessor> weak(this);
    juce::MessageManager::callAsync([weak, s, error] { if (auto* self = weak.get()) self->say(s, error); });
}

Snapshot FugueProcessor::current() const { const juce::ScopedLock l(stateLock); return snap; }

void FugueProcessor::setSnapshot(Snapshot s) {
    { const juce::ScopedLock l(stateLock); snap = std::move(s); }
    publishPlayback();
    sendChangeMessage();
}

void FugueProcessor::edit(const std::function<void(Project&)>& fn, bool affectsFugue, const juce::String& group) {
    Snapshot now = current();
    auto p = std::make_shared<Project>(*now.project);
    fn(*p);
    if (*p == *now.project) return;
    if (group.isEmpty() || group != lastGroup) {
        undoStack.push_back(now);
        if (undoStack.size() > 200) undoStack.erase(undoStack.begin());
    }
    lastGroup = group;
    redoStack.clear();
    setSnapshot({p, now.result});
    if (affectsFugue && autoRegenerate && (now.result || generating)) requestGenerate();
}

void FugueProcessor::setNoteLocked(int module, int note, bool locked) {
    auto s = current();
    if (!s.result || module < 0 || module >= (int) s.result->modules.size()) return;
    auto r = std::make_shared<FugueResult>(*s.result);
    auto& notes = r->modules[(size_t) module].notes;
    if (note < 0 || note >= (int) notes.size()) return;
    notes[(size_t) note].locked = locked;
    s.result = r;
    setSnapshot(s);
}

void FugueProcessor::undo() {
    if (undoStack.empty()) return;
    cancelGenerate();
    redoStack.push_back(current());
    auto s = undoStack.back(); undoStack.pop_back();
    lastGroup.clear();
    setSnapshot(s);
}
void FugueProcessor::redo() {
    if (redoStack.empty()) return;
    cancelGenerate();
    undoStack.push_back(current());
    auto s = redoStack.back(); redoStack.pop_back();
    lastGroup.clear();
    setSnapshot(s);
}

void FugueProcessor::cancelGenerate() {
    if (cancelFlag) cancelFlag->store(true);
    ++job;
    generating = false;
}

void FugueProcessor::requestGenerate() {
    cancelGenerate();
    generating = true;
    auto flag = cancelFlag = std::make_shared<std::atomic<bool>>(false);
    auto project = current().project;
    const int id = job;
    juce::WeakReference<FugueProcessor> weak(this);
    status = ru("Сочиняю…"); statusIsError = false;
    sendChangeMessage();
    pool.addJob([weak, flag, project, id] {
        std::shared_ptr<FugueResult> r;
        juce::String error;
        try { r = std::make_shared<FugueResult>(generate(*project, {2, flag.get()})); }
        catch (const std::exception& e) { error = ru(e.what()); }
        catch (...) { error = ru("Неизвестная ошибка генерации."); }
        if (flag->load()) return;
        juce::MessageManager::callAsync([weak, r, error, project, id] {
            auto* self = weak.get();
            if (!self || self->job != id) return;
            self->generating = false;
            if (!r) { self->say(error, true); return; }
            auto s = self->current();
            s.result = r;
            self->status = ru("Готово за ") + juce::String(juce::roundToInt(r->millis)) + ru(" мс · seed ") + juce::String(r->seed) + ru(" · нарушений: ") + juce::String((int) r->violations.size());
            self->statusIsError = false;
            self->setSnapshot(s);
        });
    });
}

void FugueProcessor::loadText(const juce::String& json, bool undoable) {
    auto doc = loadDocument(json.toStdString());
    Snapshot s;
    s.project = std::make_shared<Project>(std::move(doc.project));
    if (doc.hasResult) s.result = std::make_shared<FugueResult>(std::move(doc.result));
    if (undoable) {
        cancelGenerate();
        undoStack.push_back(current());
        redoStack.clear();
        lastGroup.clear();
    }
    setSnapshot(std::move(s));
}

static Document documentOf(const Snapshot& s) {
    Document d;
    d.project = *s.project;
    if (s.result) { d.result = *s.result; d.hasResult = true; }
    return d;
}
juce::String FugueProcessor::saveText() const { return ru(saveDocument(documentOf(current()))); }

juce::MemoryBlock FugueProcessor::midiData() const {
    auto s = current();
    if (!s.result) return {};
    auto bytes = writeMidi(fugueToMidi(*s.result, bpm.load()));
    return {bytes.data(), bytes.size()};
}

// ---- melody input ----
void FugueProcessor::insertMelody(Notes raw, const juce::String& source, bool counter, bool looped) {
    auto m = prepareMelody(std::move(raw), current().project->grid);
    if (m.notes.empty()) { say(ru("Нот для вставки нет."), true); return; }
    const bool trimmed = looped && trimRepeats(m.notes);
    if (trimmed) m.length = juce::jlimit(kPpq, 16 * kBar, ceilTo(lineEnd(m.notes), kPpq));
    const Key key = detectKey(m.notes);
    ++melodyVersion;
    lastGroup.clear();
    edit([&](Project& x) {
        if (counter) { x.countersubject = m.notes; return; }
        x.subject = m.notes;
        x.subjectLength = m.length;
        x.settings.key = key;       // the answer and the whole harmony depend on it
        x.locked.clear();
    });
    juce::String s = (counter ? ru("Противосложение вставлено: ") : ru("Тема вставлена: ")) + source + ru(", нот: ") + juce::String((int) m.notes.size()) + ".";
    if (trimmed) s << ru(" Повторы клипа отброшены.");
    if (!counter) s << ru(" Тональность определена как ") << ru(keyName(key)) << ru(" — если неверно, поправьте «Лад».");
    if (m.reduced) s << ru(" Оставлен верхний голос, не длиннее 16 тактов.");
    say(s);
}

void FugueProcessor::startRecording(bool counter) {
    recording = false;
    recFifo.read(recFifo.getNumReady());        // leftovers of the previous take
    recorded.clear();
    recCounter = counter;
    recShown = -1;
    recIdle = 0;
    recDone = false;
    recReset = true;
    stop();                                     // the fugue must not sound over the clip being recorded
    recording = true;
    startTimerHz(20);
    timerCallback();
}
void FugueProcessor::drainRecording() {
    recFifo.read(recFifo.getNumReady()).forEach([this](int i) { recorded.push_back(recEvents[(size_t) i]); });
}
Notes FugueProcessor::assembleTake() const {
    const double end = recNow;
    Notes notes;
    std::array<int, 128> open;
    open.fill(-1);
    auto close = [&](int pitch, double at) {
        if (int& i = open[(size_t) pitch]; i >= 0) { notes[(size_t) i].dur = juce::jmax(1, (int) std::lround(at) - notes[(size_t) i].start); i = -1; }
    };
    for (auto& e : recorded) {
        // At the seam of a loop a host may send the new note before the end of the old one of the same pitch.
        if (e.velocity == 0 && open[(size_t) e.pitch] >= 0 && e.tick - notes[(size_t) open[(size_t) e.pitch]].start < 2.0) continue;
        close(e.pitch, e.tick);
        if (e.velocity == 0) continue;
        open[(size_t) e.pitch] = (int) notes.size();
        Note n; n.pitch = e.pitch; n.start = (int) std::lround(e.tick); n.velocity = e.velocity;
        notes.push_back(n);
    }
    for (int p = 0; p < 128; ++p) close(p, end);
    return notes;
}
void FugueProcessor::timerCallback() {
    drainRecording();
    if (recDone) { finishRecording(); return; }
    int count = 0;
    for (auto& e : recorded) count += e.velocity > 0;
    // A host may stop calling the plugin altogether when its transport stops.
    if (const int blocks = recBlocks; blocks != recSeenBlocks) { recSeenBlocks = blocks; recIdle = 0; }
    else if (++recIdle > 12 && count > 0) { finishRecording(); return; }
    if (count != recShown) {
        if (count > 4) if (auto m = prepareMelody(assembleTake(), current().project->grid); loopCompleted(m.notes)) { finishRecording(); return; }
        recShown = count;
        say(count == 0 ? ru("Запись включена: запустите клип в Live или играйте на клавиатуре.")
                       : ru("Идёт запись, нот: ") + juce::String(count) + ru(". Закончится сама после такта тишины, или нажмите «Запись» ещё раз."));
    }
}
void FugueProcessor::finishRecording() {
    if (!recording) return;
    recording = false;
    stopTimer();
    drainRecording();
    if (hostPlaying) hostHold = true;           // do not burst in with the new fugue in the middle of the bar
    Notes notes = assembleTake();
    recorded.clear();
    if (notes.empty()) { say(ru("Ничего не записано: на дорожку плагина не пришло ни одной ноты.")); return; }
    insertMelody(std::move(notes), ru("запись"), recCounter, true);
}

// Audio thread. With the host running, notes get host positions; otherwise the first note starts the clock.
void FugueProcessor::captureInput(const juce::MidiBuffer& midi, bool hostRuns, double hostTicks, double cycleEnd, double spt, int num) {
    if (recReset.exchange(false)) { recClock = 0; recFirst = -1; recExpected = -1; recByHost = false; recHeld.reset(); recLast = 0; }
    ++recBlocks;
    if (!recording.load() || recDone.load()) return;
    const double block = num / spt;
    const bool started = recFirst >= 0;
    if (started && recByHost && (!hostRuns || hostTicks < recExpected - 2.0)) { recDone = true; return; }     // stopped or jumped back
    const double base = (started ? recByHost : hostRuns) ? hostTicks : recClock;
    bool wrapped = false;
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        if (!m.isNoteOnOrOff()) continue;
        const bool byHost = recFirst >= 0 ? recByHost : hostRuns;
        double tick = base + meta.samplePosition / spt;
        if (byHost && cycleEnd > 0 && tick >= cycleEnd - 0.5) { if (recFirst >= 0) wrapped = true; if (m.isNoteOn()) continue; tick = cycleEnd; }
        if (recFirst < 0) {
            if (!m.isNoteOn()) continue;
            recByHost = hostRuns;
            if (!recByHost) { recClock = -meta.samplePosition / spt; tick = 0; }
            recFirst = tick;
        }
        else if (!recByHost) tick = recClock + meta.samplePosition / spt;
        recHeld.set((size_t) m.getNoteNumber(), m.isNoteOn());
        recLast = tick;
        recFifo.write(1).forEach([&](int i) { recEvents[(size_t) i] = {tick, m.getNoteNumber(), m.isNoteOn() ? juce::jmax(1, (int) m.getVelocity()) : 0}; });
    }
    if (!recByHost || recFirst < 0) recClock += block;
    recExpected = hostTicks + block;
    const double now = recByHost ? (cycleEnd > 0 ? juce::jmin(recExpected, cycleEnd) : recExpected) : recClock;
    recNow = now;
    const bool silent = recHeld.none() && now - recLast >= kBar;                          // the clip or the player has finished
    if (recFirst >= 0 && (wrapped || silent || now - recFirst > 33.0 * kBar)) recDone = true;       // 33: two passes of the longest theme
}

void FugueProcessor::publishPlayback() {
    auto s = current();
    auto pb = std::make_shared<Playback>();
    auto add = [](std::vector<PlayNote>& out, const Notes& notes, int voice) {
        for (auto& n : notes) out.push_back({(double) n.start, (double) n.end(), n.pitch, n.velocity, voice});
    };
    if (s.result) {
        auto v = s.result->voiceNotes();
        for (size_t i = 0; i < v.size(); ++i) add(pb->fugue, v[i], (int) i);
        pb->fugueLength = s.result->length;
    }
    add(pb->theme, s.project->subject, 0);
    add(pb->theme, s.project->countersubject, 1);
    pb->themeLength = s.project->subjectLength;
    for (auto* l : {&pb->fugue, &pb->theme})
        std::stable_sort(l->begin(), l->end(), [](auto& a, auto& b) { return a.start < b.start; });
    std::shared_ptr<const Playback> old;        // destroyed here, outside the lock and off the audio thread
    {
        const juce::SpinLock::ScopedLockType l(playbackLock);
        old = std::move(pending);
        pending = std::move(pb);
        hasPending = true;
    }
}

// ---- transport ----
void FugueProcessor::togglePlay(bool theme) {
    if (localPlay && playTheme == theme) { stop(); return; }
    if (!theme && hostPlaying && pFollow->load() > 0.5f) {
        // The host transport runs: join it or leave it instead of starting a second clock.
        if (hostHold || localPlay) { localPlay = false; hostHold = false; } else stop();
        return;
    }
    playTheme = theme;
    localPos = loopOn ? loopStart.load() : 0.0;
    localPlay = true;
}
void FugueProcessor::stop() {
    if (hostPlaying) hostHold = true;
    localPlay = false;
    localPos = 0;
    stopRequest = true;
}

bool FugueProcessor::popInputNote(int& pitch, int& velocity) {
    bool got = false;
    inputFifo.read(1).forEach([&](int i) { pitch = inputNotes[(size_t) i].first; velocity = inputNotes[(size_t) i].second; got = true; });
    return got;
}
void FugueProcessor::preview(int pitch, int velocity) { previewNote = pitch | velocity << 8; }

// ---- audio ----
void FugueProcessor::prepareToPlay(double sr, int) {
    rate = sr;
    synth.prepare(sr);
    held.fill({});
    expected = -1; wasPlaying = false; limiter = 1.0f; previewLeft = 0; previewPitch = -1;
}
bool FugueProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}
void FugueProcessor::event(int sample, bool on, int voice, int pitch, int velocity) {
    if (numEvents < (int) events.size()) events[(size_t) numEvents++] = {sample, on, voice, pitch, velocity};
}
void FugueProcessor::silence(int sample) {
    for (size_t i = 0; i < held.size(); ++i) if (held[i].on) { held[i].on = false; event(sample, false, (int) i / 4, held[i].pitch, 0); }
}
void FugueProcessor::startChased(const Playback& pb, bool theme, double pos, int sample) {
    for (auto& n : theme ? pb.theme : pb.fugue) {
        if (n.start >= pos) break;
        if (n.end <= pos) continue;
        for (size_t k = (size_t) n.voice * 4; k < (size_t) n.voice * 4 + 4; ++k)
            if (!held[k].on) { held[k] = {n.end, n.pitch, true}; event(sample, true, n.voice, n.pitch, n.velocity); break; }
    }
}
void FugueProcessor::playRange(const Playback& pb, bool theme, double from, double to, int sample0, double spt, int numSamples) {
    auto at = [&](double t) { return juce::jlimit(0, juce::jmax(0, numSamples - 1), sample0 + (int) ((t - from) * spt)); };
    auto releaseUntil = [&](double limit) {
        for (size_t i = 0; i < held.size(); ++i)
            if (held[i].on && held[i].end <= limit) { held[i].on = false; event(at(juce::jmax(from, held[i].end)), false, (int) i / 4, held[i].pitch, 0); }
    };
    auto& notes = theme ? pb.theme : pb.fugue;
    for (auto it = std::lower_bound(notes.begin(), notes.end(), from, [](const PlayNote& n, double t) { return n.start < t; }); it != notes.end() && it->start < to; ++it) {
        releaseUntil(it->start);
        for (size_t k = (size_t) it->voice * 4; k < (size_t) it->voice * 4 + 4; ++k)
            if (!held[k].on) { held[k] = {it->end, it->pitch, true}; event(at(it->start), true, it->voice, it->pitch, it->velocity); break; }
    }
    releaseUntil(to);
}

void FugueProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int num = audio.getNumSamples();
    audio.clear();
    numEvents = 0;
    bool replaced = false;
    {
        const juce::SpinLock::ScopedTryLockType l(playbackLock);
        if (l.isLocked() && hasPending) { std::swap(active, pending); hasPending = false; replaced = true; }
    }

    double hostTicks = 0, tempo = bpm.load(), cycleStart = 0, cycleEnd = 0;
    bool hostRuns = false, cycling = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) if (*b > 1.0) tempo = *b;
            if (auto q = pos->getPpqPosition()) { hostTicks = *q * kPpq; hostRuns = pos->getIsPlaying(); }
            if (auto lp = pos->getLoopPoints()) {
                cycleStart = lp->ppqStart * kPpq; cycleEnd = lp->ppqEnd * kPpq;
                cycling = pos->getIsLooping() && cycleEnd > cycleStart + 1.0;
            }
        }
    bpm = tempo;
    hostPlaying = hostRuns;
    if (!hostRuns) hostHold = false;
    if (recording.load() && hostRuns) hostHold = true;
    const bool themePreview = localPlay.load() && playTheme.load();     // may be heard over a running host
    const bool followHost = hostRuns && pFollow->load() > 0.5f && !hostHold.load() && !themePreview;
    if (followHost) localPlay = false;          // otherwise the plugin would go on by itself after the host stops
    const bool local = !followHost && localPlay.load();
    if (stopRequest.exchange(false)) { silence(0); synth.allOff(true); wasPlaying = false; }
    const double spt = rate * 60.0 / (tempo * kPpq);        // samples per tick
    const double blockTicks = num / spt;
    captureInput(midi, hostRuns, hostTicks, cycling && hostTicks < cycleEnd ? cycleEnd : 0.0, spt, num);

    if (active && num > 0 && (followHost || local)) {
        const Playback& pb = *active;
        const bool theme = local && playTheme.load();
        const double offset = followHost ? ((int) pStartBar->load() - 1) * (double) kBar : 0.0;
        double pos = followHost ? hostTicks - offset : localPos.load();
        const double length = theme ? pb.themeLength : pb.fugueLength;
        const bool jumped = !wasPlaying || wasTheme != theme || std::abs(pos - expected) > juce::jmax(2.0, blockTicks * 0.05);
        if (jumped || replaced) { silence(0); startChased(pb, theme, pos, 0); }
        double lo = 0, hi = 0;
        bool wrap = false;
        if (followHost && cycling) { lo = cycleStart - offset; hi = cycleEnd - offset; wrap = pos < hi; }
        else if (local && loopOn.load() && loopEnd > loopStart + 1.0) { lo = loopStart; hi = loopEnd; wrap = pos < hi; }
        double left = blockTicks;
        int guard = 0;
        while (left > 1e-9 && ++guard < 64) {
            const double span = wrap ? juce::jmin(left, hi - pos) : left;
            const int s0 = juce::jlimit(0, num - 1, (int) ((blockTicks - left) * spt));
            playRange(pb, theme, pos, pos + span, s0, spt, num);
            pos += span; left -= span;
            if (wrap && pos >= hi - 1e-9) { silence(juce::jmin(num - 1, (int) ((blockTicks - left) * spt))); pos = lo; if (left > 1e-9) startChased(pb, theme, pos, juce::jmin(num - 1, (int) ((blockTicks - left) * spt))); }
        }
        expected = pos;
        shownPos = pos;
        // Decided from this block alone: a stop() arriving meanwhile is handled by the next block,
        // which still has to know that notes are being held.
        wasPlaying = true;
        if (local) {
            if (localPlay.load()) localPos = pos;
            if (!wrap && pos >= length) { silence(num - 1); localPlay = false; localPos = 0; wasPlaying = false; }
        }
        wasTheme = theme;
    } else {
        if (wasPlaying) silence(0);
        wasPlaying = false;
        expected = -1;
        shownPos = local ? localPos.load() : 0.0;
    }
    sounding = wasPlaying;

    // Part gains with mute/solo. The theme preview ignores them so that it is always audible.
    bool anySolo = false;
    for (int i = 0; i < 5; ++i) anySolo |= pSolo[i]->load() > 0.5f;
    bool audible[5];
    for (int i = 0; i < 5; ++i) {
        audible[i] = wasTheme || (anySolo ? pSolo[i]->load() > 0.5f : pMute[i]->load() < 0.5f);
        synth.setPartGain(i, audible[i] ? juce::Decibels::decibelsToGain(pVol[i]->load(), -59.9f) : 0.0f);
    }

    // Keyboard input.
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        const int s = juce::jlimit(0, juce::jmax(0, num - 1), meta.samplePosition);
        if (m.isNoteOn()) {
            event(s, true, 5, m.getNoteNumber(), m.getVelocity());
            inputFifo.write(1).forEach([&](int i) { inputNotes[(size_t) i] = {(uint8_t) m.getNoteNumber(), m.getVelocity()}; });
        } else if (m.isNoteOff()) event(s, false, 5, m.getNoteNumber(), 0);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allOff(true);
    }
    if (const int pv = previewNote.exchange(-1); pv >= 0) {
        if (previewPitch >= 0) event(0, false, 5, previewPitch, 0);
        previewPitch = pv & 127; previewLeft = (int) (rate * 0.18);
        event(0, true, 5, previewPitch, juce::jlimit(1, 127, pv >> 8));
    } else if (previewPitch >= 0 && (previewLeft -= num) <= 0) { event(0, false, 5, previewPitch, 0); previewPitch = -1; }

    // Insertion sort: nearly sorted, no allocation, keeps note-offs in front of note-ons at the same sample.
    for (int i = 1; i < numEvents; ++i) {
        Event e = events[(size_t) i];
        int k = i - 1;
        while (k >= 0 && events[(size_t) k].sample > e.sample) { events[(size_t) k + 1] = events[(size_t) k]; --k; }
        events[(size_t) k + 1] = e;
    }
    midi.clear();
    const bool midiOut = pMidiOut->load() > 0.5f;
    int done = 0;
    for (int i = 0; i < numEvents; ++i) {
        auto& e = events[(size_t) i];
        if (e.sample > done) { synth.render(audio, done, e.sample - done); done = e.sample; }
        if (e.on) synth.noteOn(e.voice, e.pitch, e.velocity); else synth.noteOff(e.voice, e.pitch);
        if (midiOut && e.voice < 5 && (!e.on || audible[e.voice]))
            midi.addEvent(e.on ? juce::MidiMessage::noteOn(e.voice + 1, e.pitch, (juce::uint8) e.velocity) : juce::MidiMessage::noteOff(e.voice + 1, e.pitch), e.sample);
    }
    synth.render(audio, done, num - done);

    // Master gain and a peak limiter with instant attack.
    const float goal = juce::Decibels::decibelsToGain(pGain->load(), -59.9f), rel = 1.0f - (float) std::exp(-1.0 / (0.15 * rate));
    const int ch = audio.getNumChannels();
    for (int i = 0; i < num; ++i) {
        outGain += (goal - outGain) * 0.002f;
        float peak = 0;
        for (int c = 0; c < ch; ++c) { float& x = audio.getWritePointer(c)[i]; x *= outGain; peak = juce::jmax(peak, std::abs(x)); }
        const float need = peak > 0.95f ? 0.95f / peak : 1.0f;
        limiter = need < limiter ? need : limiter + (need - limiter) * rel;
        for (int c = 0; c < ch; ++c) audio.getWritePointer(c)[i] *= limiter;
    }
}

// ---- state ----
void FugueProcessor::getStateInformation(juce::MemoryBlock& out) {
    Json root = Json::object();
    root.set("document", saveDocument(documentOf(current())));
    Json p = Json::object();
    for (auto* x : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(x)) p.set(r->paramID.toStdString(), (double) r->getValue());
    root.set("params", p);
    root.set("autoRegenerate", autoRegenerate);
    const auto text = root.dump(false);
    out.replaceAll(text.data(), text.size());
}
void FugueProcessor::setStateInformation(const void* data, int size) {
    if (!data || size <= 0) return;
    try {
        Json root = Json::parse(std::string((const char*) data, (size_t) size));
        root.requireObject("state");
        if (auto* a = root.find("autoRegenerate")) autoRegenerate = a->asBool("autoRegenerate");
        if (auto* p = root.find("params"))
            for (auto* x : getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(x))
                    if (auto* v = p->find(r->paramID.toStdString())) r->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, (float) v->asDouble("params")));
        if (auto* d = root.find("document")) loadText(ru(d->asString("document")), false);
    } catch (const std::exception& e) { say(ru("Состояние проекта не прочитано: ") + ru(e.what()), true); }
}

juce::AudioProcessorEditor* FugueProcessor::createEditor() { return new FugueEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FugueProcessor(); }
