// fault-presets: the real FaultProcessor, offline.
//
//   fault-presets --check --in build/fixtures/drums.wav [--out build/renders/presets]
//       loads every factory preset strictly, renders the input through it (120 BPM, playing), prints
//       peak / RMS against the dry input, and fails on a bad preset, NaN/Inf or a peak over +6 dBFS.
//   fault-presets --render preset.json --in in.wav --out out.wav [--seed 5] [--bpm 120] [--midi events.json]
//       renders one preset file (not yet compiled in) through the real processor, for designing presets.
//       --seed sets a fixed seed after the preset loads, so renders repeat. events.json is a list of
//       { "time": s, "note": 36, "on": true } and { "time": s, "cc": 1, "value": 0..127 }.
//   fault-presets --snapshot ui.png --in drums.wav [--preset "Sixteenth Stutter"] [--tab modulation|midi|settings] [--scale 150]
//       [--seconds 3] [--2x] [--target]
//   fault-presets --snapshot x --frames dir [--count 60] --in drums.wav [--target]: the buffer view alone, 30 frames a second
//       --2x renders at twice the pixels; --target sets the state George's design shows (wiki/redesign-brief.md 4.1),
//       for the match against design/target.html. --drawer mod|settings is the old name for --tab.
//   fault-presets --editor-check: every parameter has one control in the window, no two visible controls overlap on
//       any tab, and the design's texts (B14 Seed, B16 Damage's lines, B18 clock steps).

#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>
#include <map>
#include <vector>

namespace
{
struct FakeHost final : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

bool readWav (const juce::File& f, juce::AudioBuffer<float>& out, double& sr)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) return false;
    sr = r->sampleRate;
    out.setSize (2, (int) r->lengthInSamples);
    r->read (&out, 0, (int) r->lengthInSamples, 0, true, true);
    if (r->numChannels == 1) out.copyFrom (1, 0, out, 0, 0, out.getNumSamples());
    return true;
}

// Runs `in` (plus a tail) through the processor in 512-sample blocks, host playing at 120 BPM.
struct TimedMidi { double time; juce::MidiMessage msg; };

juce::AudioBuffer<float> run (fault::FaultProcessor& p, const juce::AudioBuffer<float>& in, double sr, double seconds,
                              double bpm = 120.0, const std::vector<TimedMidi>& events = {}, std::function<void (double)> atTime = {})
{
    FakeHost host;
    host.bpm = bpm;
    p.setPlayHead (&host);
    p.prepareToPlay (sr, 512);
    const int total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = std::min (512, total - pos);
        juce::AudioBuffer<float> block (2, n);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
                block.setSample (ch, i, pos + i < in.getNumSamples() ? in.getSample (ch, pos + i) : 0.0f);
        host.ppq = pos / sr * host.bpm / 60.0;
        midi.clear();
        for (const auto& e : events)
        {
            const int at = (int) std::llround (e.time * sr);
            if (at >= pos && at < pos + n) midi.addEvent (e.msg, at - pos);
        }
        if (atTime) atTime (pos / sr);
        p.processBlock (block, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, block, ch, 0, n);
    }
    p.setPlayHead (nullptr);
    return out;
}

double rms (const juce::AudioBuffer<float>& b, int n)
{
    double s = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i) s += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return std::sqrt (s / std::max (1, 2 * n));
}
} // namespace

// The state George's design shows (wiki/redesign-brief.md 4.1): Macro, Host, Time 1/4, Repeats 8, Mix 50 %, Bend 62 % and
// Break 48 % with On, Corrupt 35 % Decimate, Break this bar 1 bar every 4 bars, Mod 1 a triangle at 1/8 sync, four routes.
void setTargetState (fault::FaultProcessor& p)
{
    auto& s = p.getApvts();
    const auto set = [&s] (const char* id, float v) { auto* q = s.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("mode", 0); set ("clockSource", 1); set ("time", 0.5f); set ("repeats", 8); set ("mix", 50); set ("windowing", 2); set ("width", 50); set ("output", 0);
    set ("bend", 0.62f); set ("bendOnMacro", 1); set ("break", 0.48f); set ("breakOnMacro", 1); set ("corrupt", 0.35f); set ("corruptType", 0); set ("corruptSet", 0);
    set ("fillLength", 2); set ("fillEvery", 2); set ("fillAmount", 60); set ("fillChance", 50);
    set ("stereoMode", 0); set ("seed", 0); set ("noteToSpeed", 0); set ("freeze", 0);
    set ("mod1Shape", 1); set ("mod1Sync", 6); set ("mod1Phase", 0); set ("mod1Polarity", 1);
    const int src[] = { 1, 5, 6, 2 }, dst[] = { 2, 6, 4, 1 };
    const float depth[] = { 40, 25, 60, -15 };
    for (int r = 0; r < 4; ++r)
    {
        const juce::String id = "route" + juce::String (r + 1);
        set ((id + "Source").toRawUTF8(), (float) src[r]); set ((id + "Dest").toRawUTF8(), (float) dst[r]); set ((id + "Depth").toRawUTF8(), depth[r]);
    }
}

// The editor's own checks: every parameter has one control; no two visible controls overlap on any tab; the texts.
int editorCheck()
{
    fault::FaultProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* fe = dynamic_cast<fault::FaultEditor*> (ed.get());
    int failures = 0;
    const auto expect = [&failures] (bool ok, const juce::String& what) { std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl; failures += ok ? 0 : 1; };
    const auto controls = fe->controls();
    std::map<juce::String, int> count;
    for (auto& [c, id] : controls) ++count[id];
    for (auto* prm : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! r->getParameterID().endsWith ("Sync"))   // a modulator's Sync is turned by its Rate knob and the value menu
                expect (count[r->getParameterID()] >= 1, "a control for " + r->getParameterID());
    for (int m = 1; m <= 4; ++m) expect (count["mod" + juce::String (m) + "Rate"] == 1, "Mod " + juce::String (m) + " Rate (and Sync) has its knob");
    for (int tab = 0; tab < 3; ++tab)
        for (int sub = 0; sub < 5; ++sub)
        {
            fe->setBayTab (tab);
            fe->setModTab (sub);
            fe->refreshNow();
            std::vector<std::tuple<juce::Rectangle<int>, juce::String, juce::Component*>> shown;
            for (auto& [c, id] : controls)
                if (c->isShowing())
                    shown.emplace_back (fe->face().getLocalArea (c->getParentComponent(), c->getBounds()), id, c);
            for (size_t i = 0; i < shown.size(); ++i)
                for (size_t j = i + 1; j < shown.size(); ++j)
                    if (std::get<2> (shown[i]) != std::get<2> (shown[j]) && std::get<0> (shown[i]).intersects (std::get<0> (shown[j])))
                        expect (false, "tab " + juce::String (tab) + "/" + juce::String (sub) + ": " + std::get<1> (shown[i]) + " overlaps " + std::get<1> (shown[j]));
            if (tab > 0) break;
        }
    expect (true, "overlap scan done");
    setTargetState (p);
    fe->refreshNow();
    expect (fe->stepText() == "1/4", "B18: Host, Time at its middle step shows 1/4 (got " + fe->stepText() + ")");
    expect (fe->seedText() == "0  new each run", "B14: Seed 0 reads '0  new each run' (got " + fe->seedText() + ")");
    expect (fe->damageValue (0) == "62%", "B17: Bend reads 62% in Macro (got " + fe->damageValue (0) + ")");
    expect (fe->damageLine (2).startsWith ("Decimate"), "B16: Corrupt's line names its type (got " + fe->damageLine (2) + ")");
    expect (fe->damageLine (0).contains ("zone"), "B16: Bend's line names its zone (got " + fe->damageLine (0) + ")");
    std::cout << "Bend: " << fe->damageLine (0) << "\nBreak: " << fe->damageLine (1) << "\nCorrupt: " << fe->damageLine (2) << std::endl;
    return failures > 0 ? 1 : 0;
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::map<juce::String, juce::String> args;
    for (int i = 1; i < argc; ++i)
    {
        juce::String a (argv[i]);
        if (a.startsWith ("--")) args[a] = (i + 1 < argc && ! juce::String (argv[i + 1]).startsWith ("--")) ? juce::String (argv[++i]) : juce::String ("1");
    }
    const auto opt = [&] (const char* k) { auto it = args.find (k); return it == args.end() ? juce::String() : it->second; };
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    juce::AudioBuffer<float> in;
    double sr = 48000.0;
    if (opt ("--in").isNotEmpty() && ! readWav (cwd.getChildFile (opt ("--in")), in, sr))
    {
        std::cerr << "error: cannot read " << opt ("--in") << std::endl;
        return 1;
    }

    if (opt ("--check").isNotEmpty())
    {
        fault::FaultProcessor probe;
        const auto list = probe.presetManager().presets();
        int failures = 0;
        const double dryRms = in.getNumSamples() > 0 ? rms (in, in.getNumSamples()) : 0.0;
        const auto outDir = opt ("--out").isNotEmpty() ? cwd.getChildFile (opt ("--out")) : juce::File();
        if (outDir != juce::File()) outDir.createDirectory();
        for (const auto& pr : list)
        {
            if (pr.user) continue;
            fault::FaultProcessor p;
            juce::String err;
            const bool ok = fault::PresetManager::apply (p.getApvts(), juce::JSON::parse (pr.json), err, true);
            juce::String line = (pr.category + " / " + pr.name).paddedRight (' ', 32);
            if (! ok)
            {
                std::cout << line << "  BAD PRESET: " << err << std::endl;
                ++failures;
                continue;
            }
            if (in.getNumSamples() > 0)
            {
                const auto out = run (p, in, sr, in.getNumSamples() / sr + 1.0);
                int nonFinite = 0;
                float peak = 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < out.getNumSamples(); ++i)
                    {
                        const float v = out.getSample (ch, i);
                        nonFinite += std::isfinite (v) ? 0 : 1;
                        peak = std::max (peak, std::abs (v));
                    }
                const double r = rms (out, out.getNumSamples());
                const double peakDb = 20.0 * std::log10 (std::max (1.0e-9f, peak)), rmsDb = 20.0 * std::log10 (std::max (1.0e-12, r / std::max (1.0e-12, dryRms)));
                line << "peak " << juce::String (peakDb, 1).paddedLeft (' ', 6) << " dBFS   rms vs dry " << juce::String (rmsDb, 1).paddedLeft (' ', 6) << " dB";
                if (nonFinite > 0 || peakDb > 6.0) { line << "   FAIL"; ++failures; }
                if (outDir != juce::File())
                {
                    const auto f = outDir.getChildFile (juce::File::createLegalFileName (pr.category + " - " + pr.name) + ".wav");
                    f.deleteFile();
                    juce::WavAudioFormat wav;
                    if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0)); w != nullptr)
                        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
                }
            }
            std::cout << line << std::endl;
        }
        std::cout << list.size() << " presets, " << failures << " failed" << std::endl;
        return failures == 0 ? 0 : 1;
    }

    if (opt ("--render").isNotEmpty())
    {
        fault::FaultProcessor p;
        juce::String err;
        const auto json = juce::JSON::parse (cwd.getChildFile (opt ("--render")).loadFileAsString());
        if (! fault::PresetManager::apply (p.getApvts(), json, err, true))
        {
            std::cerr << "BAD PRESET: " << err << std::endl;
            return 1;
        }
        if (opt ("--seed").isNotEmpty())
            if (auto* sp = p.getApvts().getParameter ("seed"))
                sp->setValueNotifyingHost (sp->convertTo0to1 ((float) opt ("--seed").getIntValue()));
        std::vector<TimedMidi> events;
        const auto midiJson = opt ("--midi").isNotEmpty() ? juce::JSON::parse (cwd.getChildFile (opt ("--midi")).loadFileAsString()) : juce::var();
        if (auto* arr = midiJson.getArray())   // (the var must outlive the loop)
                for (const auto& e : *arr)
                {
                    const double t = (double) e.getProperty ("time", 0.0);
                    if (e.hasProperty ("cc"))
                        events.push_back ({ t, juce::MidiMessage::controllerEvent (1, (int) e["cc"], (int) e["value"]) });
                    else if ((bool) e.getProperty ("on", true))
                        events.push_back ({ t, juce::MidiMessage::noteOn (1, (int) e["note"], (juce::uint8) (int) e.getProperty ("velocity", 100)) });
                    else
                        events.push_back ({ t, juce::MidiMessage::noteOff (1, (int) e["note"]) });
                }
        std::stable_sort (events.begin(), events.end(), [] (const TimedMidi& a, const TimedMidi& b) { return a.time < b.time; });
        const double bpm = opt ("--bpm").isNotEmpty() ? opt ("--bpm").getDoubleValue() : 120.0;
        const auto out = run (p, in, sr, in.getNumSamples() / sr + 1.0, bpm, events);
        const auto f = cwd.getChildFile (opt ("--out"));
        f.deleteFile();
        juce::WavAudioFormat wav;
        if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 32, {}, 0)); w != nullptr)
            w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        std::cout << "wrote " << f.getFullPathName() << std::endl;
        return 0;
    }

    if (opt ("--editor-check").isNotEmpty())
        return editorCheck();
    if (opt ("--snapshot").isNotEmpty())
    {
        fault::FaultProcessor p;
        if (opt ("--preset").isNotEmpty())
        {
            const auto& list = p.presetManager().presets();
            for (int i = 0; i < (int) list.size(); ++i)
                if (list[(size_t) i].name.equalsIgnoreCase (opt ("--preset")))
                {
                    juce::String err;
                    p.presetManager().load (i, err);
                }
        }
        const double seconds = opt ("--seconds").isNotEmpty() ? opt ("--seconds").getDoubleValue() : 3.0;
        if (opt ("--target").isNotEmpty() || opt ("--state").isNotEmpty()) setTargetState (p);
        // --state (the states sheet, B12): the target's state, then one change. 120 BPM: a bar is 2 s.
        const auto state = opt ("--state");
        auto& s = p.getApvts();
        const auto set = [&s] (const char* id, float v) { auto* q = s.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        std::function<void (double)> at;
        if (state == "micro") { set ("mode", 1); set ("bendOnMicro", 1); set ("bend", 0.6f); }
        if (state == "shared") set ("stereoMode", 1);
        if (state == "fast") { set ("clockSource", 0); set ("time", 0.9f); }
        if (state == "freeze") at = [set, done = false] (double t) mutable { if (! done && t >= 3.0) { set ("freeze", 1); done = true; } };
        if (state == "armed" || state == "playing")
        {
            set ("fillEvery", 0); set ("fillLength", 0);   // by hand, the last beat: pressed on a downbeat, it waits three beats
            at = [set, step = 0] (double t) mutable {
                if (step == 0 && t >= 4.0) { set ("fillTrigger", 1); step = 1; }
                else if (step == 1 && t >= 4.05) { set ("fillTrigger", 0); step = 2; }
            };
        }
        if (opt ("--frames").isNotEmpty())
        {   // A short film of the buffer view alone (transparent, 2x, 30 frames a second) after `seconds` of playing, for
            // tuning the screen's display effects outside the plug-in (lever-design phase 5, the hero screens).
            const auto dir = cwd.getChildFile (opt ("--frames"));
            dir.createDirectory();
            const int count = opt ("--count").isNotEmpty() ? opt ("--count").getIntValue() : 60;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto* fe = dynamic_cast<fault::FaultEditor*> (ed.get());
            juce::Component* view = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* ch : c.getChildren()) { if (dynamic_cast<fault::ui::BufferView*> (ch) != nullptr) view = ch; else find (*ch); }
            };
            find (*ed);
            if (view == nullptr) { std::cerr << "no buffer view" << std::endl; return 1; }
            int k = 0;
            double next = seconds;
            run (p, in, sr, seconds + count / 30.0 + 0.1, 120.0, {}, [&] (double t) {
                if (at) at (t);
                if (t < next || k >= count) return;
                fe->refreshNow();
                juce::Thread::sleep (33);   // the view's flashes and fades run on the wall clock
                const auto img = view->createComponentSnapshot (view->getLocalBounds(), true, 2.0f);
                const auto f = dir.getChildFile (juce::String::formatted ("frame-%03d.png", k));
                f.deleteFile();
                juce::FileOutputStream os (f);
                juce::PNGImageFormat().writeImageToStream (img, os);
                ++k; next += 1.0 / 30.0;
            });
            std::cout << "wrote " << k << " frames to " << dir.getFullPathName() << std::endl;
            return 0;
        }
        if (in.getNumSamples() > 0) run (p, in, sr, seconds, 120.0, {}, at);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* fe = dynamic_cast<fault::FaultEditor*> (ed.get());
        if (opt ("--scale").isNotEmpty()) fe->setScale (opt ("--scale").getIntValue());
        const auto tab = opt ("--tab").isNotEmpty() ? opt ("--tab") : opt ("--drawer");
        if (tab == "midi") fe->setBayTab (1);
        if (tab == "settings") fe->setBayTab (2);
        if (tab == "mod" || tab == "modulation") fe->setBayTab (0);
        if (opt ("--target").isNotEmpty() || opt ("--state").isNotEmpty()) { fe->presetLabel = "Short circuit"; fe->setBayTab (0); fe->setModTab (0); for (auto& [c, id] : fe->controls()) if (id == "break") fe->setHelpFrom (c); }
        for (int i = 0; i < 30; ++i) { fe->refreshNow(); juce::Thread::sleep (16); }   // let scopes and the view fill, flashes fade (half a second)
        if (opt ("--spotlight-check").isNotEmpty())
        {
            // As Live's Key Map / MIDI Map does it: set the value, no gesture. Then as the window does it.
            auto& sp = fe->getSpotlight();
            const auto hostSet = [&p] (const char* id, float v) {
                auto* q = p.getApvts().getParameter (id);
                q->setValue (v);
                q->sendValueChangedMessageToListeners (v);
            };
            int failures = 0;
            const auto expect = [&failures] (bool ok, const char* what) { std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl; failures += ok ? 0 : 1; };
            sp.poll();
            expect (sp.litCount() == 0, "nothing lit at rest");
            hostSet ("fillChance", 0.8f); sp.poll();
            expect (sp.litCount() == 1 && sp.newest() == "fillChance", "mapped Chance lights");
            auto* q = p.getApvts().getParameter ("bend");
            q->beginChangeGesture(); q->setValueNotifyingHost (0.9f); q->endChangeGesture(); sp.poll();
            expect (sp.newest() == "fillChance", "a drag in the window doesn't light");
            for (auto id : { "time", "repeats", "mix", "corrupt", "break", "fillAmount" }) hostSet (id, 0.3f);
            sp.poll();
            expect (sp.newest() == "fillChance", "a preset-sized jump doesn't light");
            hostSet ("envAttack", 0.7f); sp.poll();
            expect (sp.newest() == "envAttack", "a control on a hidden tab lights");
            hostSet ("fillLength", 0.0f); sp.poll();
            if (failures > 0) return 1;
        }
        const bool twice = opt ("--2x").isNotEmpty();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, twice ? 2.0f : 1.0f);
        const auto f = cwd.getChildFile (opt ("--snapshot"));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat png;
        png.writeImageToStream (img, os);
        std::cout << "wrote " << f.getFullPathName() << std::endl;
        return 0;
    }
    std::cerr << "usage: fault-presets --check --in in.wav [--out dir] | --snapshot ui.png --in in.wav [--preset name] [--tab modulation|midi|settings] [--2x] [--target] | --editor-check" << std::endl;
    return 1;
}
