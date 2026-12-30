#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

// Small additive synthesiser: a soft electric piano / organ blend. No allocation after construction.
class Synth {
public:
    static constexpr int kParts = 6;        // five fugue voices and the keyboard
    Synth();
    void prepare(double sampleRate);
    void noteOn(int part, int pitch, int velocity);
    void noteOff(int part, int pitch);
    void allOff(bool keyboardToo);
    void setPartGain(int part, float g) { target[(size_t) part] = g; }
    void render(juce::AudioBuffer<float>& out, int start, int count);

private:
    static constexpr int kPartials = 5, kPoly = 48;
    struct Voice {
        bool active = false, released = false;
        int part = 0, pitch = 0;
        uint32_t age = 0;
        float level = 0, env = 0, bright = 0;
        std::array<double, kPartials> phase{}, inc{};
    };
    std::array<Voice, kPoly> voices;
    std::array<float, kParts> target{}, gain{};
    std::array<float, 2049> table{};
    double rate = 44100;
    uint32_t clock = 0;
    float attack = 0, release = 0, decay = 0, brightDecay = 0, smooth = 0;
};
