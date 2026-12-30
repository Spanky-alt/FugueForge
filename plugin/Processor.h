#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Generator.h"
#include "Language.h"
#include <bitset>
#include "Melody.h"
#include "Midi.h"
#include "Synth.h"

inline juce::String ru(const char* s) { return juce::String::fromUTF8(s); }
inline juce::String ru(const std::string& s) { return juce::String::fromUTF8(s.c_str(), (int) s.size()); }
// Text for the screen in the chosen language. Everything stored (status, notices, results) stays in Russian, see Lang.h.
inline juce::String tr(const std::string& s) {
   #if JUCE_MAC
    return ru(fugue::localize(s)).replace("Ctrl", "Cmd");
   #else
    return ru(fugue::localize(s));
   #endif
}
inline juce::String tr(const char* s) { return tr(std::string(s)); }
inline juce::String tr(const juce::String& s) { return tr(s.toStdString()); }

// One undoable state: the project and the fugue that belonged to it.
struct Snapshot {
    std::shared_ptr<const fugue::Project> project;
    std::shared_ptr<const fugue::FugueResult> result;      // may be null
};

struct PlayNote { double start, end; int pitch, velocity, voice; };
struct Playback {
    std::vector<PlayNote> fugue, theme;     // sorted by start, ticks
    double fugueLength = 0, themeLength = 0;
    size_t longestFugue = 0;
};

class FugueProcessor final : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer {
public:
    FugueProcessor();
    ~FugueProcessor() override;

    // ---- model, message thread ----
    Snapshot current() const;
    // Applies an undoable edit. Edits with the same non-empty group key within a gesture are merged.
    void edit(const std::function<void(fugue::Project&)>& fn, bool affectsFugue = true, const juce::String& group = {});
    void setNoteLocked(int module, int note, bool locked);     // flag in the displayed result, part of the last edit
    void endGesture() { lastGroup.clear(); }
    void undo();
    void redo();
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    void requestGenerate();
    void cancelGenerate();
    bool isGenerating() const { return generating; }
    void loadText(const juce::String& json, bool undoable);     // throws std::exception
    juce::String saveText() const;
    juce::String status;                                        // last message for the status line, in Russian
    bool statusIsError = false;
    void say(const juce::String& s, bool error = false);
    juce::MemoryBlock midiData() const;
    bool autoRegenerate = true;

    // ---- bringing a melody in ----
    void insertMelody(fugue::Notes, const juce::String& source, bool counter, bool looped = false);
    int melodyVersion = 0;                  // grows with every inserted melody
    void startRecording(bool counter);
    void finishRecording();
    bool isRecording() const { return recording; }

    // ---- transport ----
    std::atomic<bool> localPlay{false}, playTheme{false}, loopOn{false};
    std::atomic<double> localPos{0}, shownPos{0}, loopStart{0}, loopEnd{0}, bpm{120};
    std::atomic<bool> hostPlaying{false}, sounding{false};
    std::atomic<bool> hostHold{false};      // stopped by the user while the host runs; released by its next start
    std::atomic<bool> stopRequest{false};
    bool followsHost() const { return hostPlaying && pFollow->load() > 0.5f && !hostHold; }
    void togglePlay(bool theme);
    void stop();

    // Notes from the MIDI input for step entry; read by the editor.
    bool popInputNote(int& pitch, int& velocity);
    void preview(int pitch, int velocity);      // short audition of a drawn note

    juce::AudioProcessorValueTreeState params;

    // ---- AudioProcessor ----
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "FugueForge"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    void timerCallback() override;
    void drainRecording();
    fugue::Notes assembleTake() const;
    void captureInput(const juce::MidiBuffer&, bool hostRuns, double hostTicks, double cycleEnd, double samplesPerTick, int numSamples);

    // Recording. The audio thread timestamps the incoming notes, the message thread assembles them.
    struct RecEvent { double tick; int pitch, velocity; };      // velocity 0 = note off
    juce::AbstractFifo recFifo{8192};
    std::array<RecEvent, 8192> recEvents;
    std::atomic<bool> recording{false}, recDone{false}, recReset{false};
    std::atomic<double> recNow{0};
    double recClock = 0, recFirst = -1, recExpected = -1;       // audio thread
    std::bitset<128> recHeld;                                   // audio thread
    double recLast = 0;                                         // audio thread: when the last note began or ended
    std::atomic<int> recBlocks{0};
    int recSeenBlocks = 0, recIdle = 0;
    bool recByHost = false;                                     // audio thread
    bool recCounter = false;
    std::vector<RecEvent> recorded;
    int recShown = -1;

    void setSnapshot(Snapshot s);
    void publishPlayback();
    void playRange(const Playback& pb, bool theme, double from, double to, int sample0, double samplesPerTick, int numSamples);
    void startChased(const Playback& pb, bool theme, double pos, int sample);
    void silence(int sample);
    void event(int sample, bool on, int voice, int pitch, int velocity);

    mutable juce::CriticalSection stateLock;
    Snapshot snap;
    std::vector<Snapshot> undoStack, redoStack;
    juce::String lastGroup;
    bool generating = false;
    int job = 0;
    std::shared_ptr<std::atomic<bool>> cancelFlag;
    juce::ThreadPool pool{1};

    juce::SpinLock playbackLock;
    std::shared_ptr<const Playback> pending, active;    // `active` belongs to the audio thread
    bool hasPending = false;

    struct Event { int sample; bool on; int voice, pitch, velocity; };
    std::array<Event, 2048> events;
    int numEvents = 0;
    struct Sounding { double end; int pitch; bool on; };
    std::array<Sounding, 5 * 4> held{};
    double expected = -1;
    bool wasPlaying = false, wasTheme = false;
    Synth synth;
    float limiter = 1.0f, outGain = 0.8f;
    double rate = 44100;

    juce::AbstractFifo inputFifo{128};
    std::array<std::pair<uint8_t, uint8_t>, 128> inputNotes;
    std::atomic<int> previewNote{-1};
    int previewLeft = 0, previewPitch = -1;

    std::atomic<float>*pGain, *pFollow, *pMidiOut, *pStartBar, *pVol[5], *pMute[5], *pSolo[5];

    JUCE_DECLARE_WEAK_REFERENCEABLE(FugueProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FugueProcessor)
};
