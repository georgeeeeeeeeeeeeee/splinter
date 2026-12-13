#pragma once
// The buffer view (brief §5; Graphite well since 12 Dec 2026, B11): the active window's waveform (left channel above, right below) with its
// slice divisions, each voice's playhead (white, its arrow giving direction), silenced spans hatched, a ghost
// of the older audio that was in view when Time shrinks, and a flash on every tick and slice jump.
// Reads only the engine's atomics and its lock-free overview.

#include "dsp/Engine.h"
#include "ui/Theme.h"

namespace fault::ui
{
class BufferView final : public juce::Component
{
public:
    explicit BufferView (const dsp::Engine& e) : engine (e) {}

    // From the editor's timer (~60 Hz).
    void tick();
    void paint (juce::Graphics&) override;   // the content through the degraded LCD (lever-design LcdFx, S6)

    std::function<juce::String()> clockText;   // "x2", "0.50 s" ...

    // The buffer view plan (B1-B9), Graphite part 2:
    void addTick (const dsp::TickEvent&);      // the editor passes each tick it drains (in order)
    void setMicro (bool m) { micro = m; }      // Micro: the readout empty and dimmed, no stamps (B3, B4)
    void setFill (int f) { fill = f; }         // Break this bar: 0 idle, 1 armed, 2 playing (B9)
    static juce::String words (const dsp::TickEvent&, int voice);   // the readout for one voice's tick (B2)
    juce::String readout() const { return shownWords; }

private:
    void paintContent (juce::Graphics&);
    lvrs::LcdFx lcd;
    void drawLane (juce::Graphics&, juce::Rectangle<float> lane, int ch);
    void drawTape (juce::Graphics&, juce::Rectangle<float> strip);
    struct Stamp { int ch, slice, pieces; bool bend; int64_t sample; };
    std::vector<Stamp> stamps;                 // newest last, at most kMaxStamps
    static constexpr size_t kMaxStamps = 96;
    int64_t newestSample = 0;
    double newestAtMs = 0.0, fadeSeconds = 2.0;
    juce::String shownWords, pendingWords;
    double shownAtMs = -1.0e9;
    bool wordsLive = false, micro = false;
    int fill = 0;
    std::array<double, 2> jumpFrom {}, jumpTo {};
    std::array<double, 2> prevHead {};

    const dsp::Engine& engine;
    double wStart = 0.0, wLen = 0.0, viewLen = 0.0, written = 0.0;
    std::array<double, 2> head {};
    std::array<float, 2> speed { 1.0f, 1.0f }, duty {};
    std::array<int, 2> pieces { 1, 1 }, slice {};
    std::array<uint32_t, 2> jumps {};
    std::array<float, 2> jumpFlash {};
    uint64_t ticks = 0;
    uint32_t clips = 0;
    float clipFlash = 0.0f;   // the safety clipper acted (held ~0.5 s)
    float tickFlash = 0.0f;
    bool frozen = false;
    double lastMs = 0.0;
};
} // namespace fault::ui
