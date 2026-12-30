#include "Synth.h"
#include <cmath>

Synth::Synth() {
    for (size_t i = 0; i < table.size(); ++i) table[i] = (float) std::sin(juce::MathConstants<double>::twoPi * (double) i / 2048.0);
    target.fill(1.0f); gain.fill(1.0f);
    prepare(44100);
}
void Synth::prepare(double sampleRate) {
    rate = sampleRate;
    auto coeff = [&](double seconds) { return (float) std::exp(-1.0 / (seconds * rate)); };
    attack = 1.0f - coeff(0.004); release = coeff(0.09); decay = coeff(1.6); brightDecay = coeff(0.35); smooth = 1.0f - coeff(0.02);
    for (auto& v : voices) v = {};
}
void Synth::noteOn(int part, int pitch, int velocity) {
    noteOff(part, pitch);
    Voice* best = &voices[0];
    for (auto& v : voices) {
        if (!v.active) { best = &v; break; }
        if ((v.released && !best->released) || (v.released == best->released && v.age < best->age)) best = &v;
    }
    Voice& v = *best;
    v = {};
    v.active = true; v.part = part; v.pitch = pitch; v.age = ++clock;
    v.level = 0.13f * std::pow((float) velocity / 127.0f, 1.4f);
    v.bright = 1.0f;
    const double f = 440.0 * std::pow(2.0, (pitch - 69) / 12.0) / rate;
    static const double ratio[kPartials] = {1.0, 2.0, 3.0, 4.0, 1.003};
    for (int i = 0; i < kPartials; ++i) v.inc[(size_t) i] = f * ratio[i] < 0.45 ? f * ratio[i] : 0.0;
}
void Synth::noteOff(int part, int pitch) {
    for (auto& v : voices) if (v.active && !v.released && v.part == part && v.pitch == pitch) v.released = true;
}
void Synth::allOff(bool keyboardToo) {
    for (auto& v : voices) if (v.active && (keyboardToo || v.part != kParts - 1)) v.released = true;
}
void Synth::render(juce::AudioBuffer<float>& out, int start, int count) {
    if (count <= 0 || out.getNumChannels() == 0) return;
    float* l = out.getWritePointer(0, start);
    float* r = out.getNumChannels() > 1 ? out.getWritePointer(1, start) : nullptr;
    std::array<float, kParts> from = gain;
    for (int p = 0; p < kParts; ++p) gain[(size_t) p] += (target[(size_t) p] - gain[(size_t) p]) * juce::jmin(1.0f, smooth * (float) count);
    static const float pan[kParts] = {0.35f, 0.6f, 0.42f, 0.58f, 0.5f, 0.5f};
    static const float amp[kPartials] = {1.0f, 0.42f, 0.22f, 0.12f, 0.35f};
    for (auto& v : voices) {
        if (!v.active) continue;
        const float g0 = from[(size_t) v.part], dg = (gain[(size_t) v.part] - g0) / (float) count;
        const float pl = std::cos(pan[v.part] * juce::MathConstants<float>::halfPi), pr = std::sin(pan[v.part] * juce::MathConstants<float>::halfPi);
        for (int i = 0; i < count; ++i) {
            if (v.released) v.env *= release;
            else { v.env += (1.0f - v.env) * attack; v.level = v.level * decay + v.level * 0.45f * (1.0f - decay); }
            v.bright *= brightDecay;
            float s = 0;
            for (int k = 0; k < kPartials; ++k) {
                auto& ph = v.phase[(size_t) k];
                const double x = ph * 2048.0;
                const int ix = (int) x;
                const float fr = (float) (x - ix);
                const float a = k == 0 || k == 4 ? amp[k] : amp[k] * (0.35f + 0.65f * v.bright);
                if (v.inc[(size_t) k] > 0) s += a * (table[(size_t) ix] + fr * (table[(size_t) ix + 1] - table[(size_t) ix]));
                ph += v.inc[(size_t) k];
                if (ph >= 1.0) ph -= 1.0;
            }
            s *= v.env * v.level * (g0 + dg * (float) i);
            l[i] += s * pl;
            if (r) r[i] += s * pr;
        }
        if (v.released && v.env < 1.0e-4f) v.active = false;
    }
}
