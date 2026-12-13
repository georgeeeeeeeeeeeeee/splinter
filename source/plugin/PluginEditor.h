#pragma once
// Splinter's editor in the Lever look, Graphite (wiki/decisions.md B11-B19, wiki/redesign-brief.md; the target is
// design/target.html, made by design/splinter_build.py from George's design). 1280 x 820 at 100 %, scaled as a whole to
// 125 / 150 / 200 % from the help line (saved as "uiScale"). Everything sits in one face; its static layer (plate,
// rails, engraving, wells) is cached per pixel scale.
//
// Every parameter has one control, each tagged for Spotlight (controls() lists them):
// - Header: Preset, Mode (Macro / Micro), Clock (Internal / Host / Note) and its step, Freeze, Reset.
// - The buffer well (ui/BufferView). The Damage panel: Bend, Break, Corrupt with their meaning lines (B16), On keys
//   (Reverse / Silence in Micro, the Micro toggles), Corrupt type.
// - Plates: BUFFER Time, Repeats, Mix; Windowing, Width, Output. BREAK THIS BAR the key, Length, Every, Amount,
//   Chance. DICE Stereo, Note->speed, Seed, Corrupt set.
// - The lower bay (state "bayTab"): Modulation (Mod 1-4 and Env, state "modTab"; routes), MIDI (gate notes, Gate Mode,
//   CC lanes, MIDI in), Settings (Freeze button, attenuators, Corrupt gate resets, Output clip, Restore defaults).
// - The help line: the hovered control's name in ochre and its help, the clock and step, the window size.
// Reads the engine only through atomics, at 60 fps.

#include "plugin/PluginProcessor.h"
#include "dsp/TickTap.h"
#include "ui/BufferView.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

namespace fault
{
class FaultEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kWidth = 1280, kHeight = 820;
    explicit FaultEditor (FaultProcessor&);
    ~FaultEditor() override;
    void paint (juce::Graphics&) override {}   // the face covers the window
    void resized() override {}

    void setScale (int percent);   // 100, 125, 150 or 200; kept with the plug-in's state
    void setBayTab (int tab);      // 0 Modulation, 1 MIDI, 2 Settings; kept with the state
    void setModTab (int tab);      // 0-3 Mod 1-4, 4 Env; kept with the state
    int bayTab() const { return bay; }
    int modTab() const { return modSel; }

    // For tests and the snapshot tool.
    void refreshNow() { timerCallback(); }
    lvrs::Spotlight& getSpotlight() { return *spotlight; }
    std::vector<std::pair<juce::Component*, juce::String>> controls() const;   // every parameter control and its parameter
    juce::String damageLine (int row) const;   // 0 Bend, 1 Break, 2 Corrupt: the meaning line (B16)
    juce::String damageValue (int row) const;
    juce::String stepText() const;             // the clock step as shown (B18)
    juce::String seedText() const;             // the Seed field's words (B14)
    juce::String helpLine() const { return helpText; }
    void setHelpFrom (juce::Component* c) { helpOver = c; updateHelp(); }
    juce::String presetLabel;                  // non-empty: shown in place of the preset's name (the target snapshot)
    juce::Component& face() { return faceComp; }

    // The ticks seen since the editor opened, newest last, at most kTickHistory (the buffer view's stamps read these;
    // buffer view plan Phase 0, 12 Dec 2026). Filled by the timer from the engine's tick ring, without locks.
    static constexpr size_t kTickHistory = 64;
    const std::vector<fault::dsp::TickEvent>& recentTicks() const noexcept { return recent; }

private:
    struct Face final : public juce::Component, public juce::DragAndDropContainer
    {
        explicit Face (FaultEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintFace (g); }
        FaultEditor& ed;
    } faceComp { *this };
    lvrs::GlassLayer bufferGlass, scopeGlass;   // screens.md layer 4 over the live buffer view and scope
    lvrs::SurfaceLayer surface;   // K36: the falloff and grain over the whole face, last and on top
    // The preset window: the name in ochre and a chevron; a click opens the list (and Save, Previous, Next).
    struct PresetBox final : public juce::Component
    {
        explicit PresetBox (FaultEditor& e) : ed (e) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTitle ("Preset"); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { ed.presetMenu(); }
        FaultEditor& ed;
    } presetBox { *this };
    struct SizeButton final : public juce::Component
    {
        juce::String label { "100%" };
        std::function<void()> onClick;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
    } sizeButton;
    // A modulator's controls (one set each, shown on its sub-tab).
    struct ModSet
    {
        std::unique_ptr<ui::ShapeKeys> shape;
        std::unique_ptr<ui::Segments> polarity;
        std::unique_ptr<ui::Knob> rate, phase;
    };
    // A route row: source, destination, depth.
    struct RouteRow
    {
        std::unique_ptr<ui::MenuText> source, dest;
        std::unique_ptr<ui::DepthBar> depth;
        bool used() const { return source->selected() != 0 || dest->selected() != 0; }
    };

    void timerCallback() override;
    void paintFace (juce::Graphics&);
    void drawStatic (juce::Graphics&);
    void paintDynamic (juce::Graphics&);
    void paintBay (juce::Graphics&);
    void paintHelp (juce::Graphics&);
    void layoutRoutes();
    void buildHelp();
    void updateHelp();
    void presetMenu();
    void savePreset();
    ui::Knob& knob (const char* id, const char* name, int px, int width, bool text = true);
    float raw (const char* id) const { return proc.getApvts().getRawParameterValue (id)->load(); }
    juce::String timeText() const, clockLine() const, bufferCaption() const;
    juce::RangedAudioParameter& p (const juce::String& id) { return ui::param (proc.getApvts(), id); }

    FaultProcessor& proc;
    ui::BufferView view;
    std::vector<std::unique_ptr<ui::Knob>> knobs;
    ui::Knob *bend = nullptr, *brk = nullptr, *corrupt = nullptr;
    std::unique_ptr<ui::Segments> mode, clock, stereo, corruptSet, gateMode, freezeMode, bayTabs;
    std::unique_ptr<ui::LampKey> freeze, bendOn, breakOn, noteToSpeed, corruptAsReset, safetyClip;
    std::unique_ptr<ui::PushKey> reset, fillKey, restore;
    std::unique_ptr<ui::KeyRow> corruptType;
    std::unique_ptr<ui::MenuField> fillLength, fillEvery;
    std::unique_ptr<ui::SeedField> seed;
    ui::TextTabs modTabs;
    ui::ScopeView scope;
    std::array<ModSet, dsp::kNumModulators> modSets;
    std::array<RouteRow, dsp::kNumRoutes> routes;
    juce::Component routeList;
    int routeScroll = 0;
    std::array<std::unique_ptr<ui::PushKey>, dsp::kNumGates> gateKeys;
    std::array<std::unique_ptr<ui::PushKey>, dsp::kNumCcLanes> ccKeys;
    std::array<std::unique_ptr<ui::Segments>, dsp::kNumCcLanes> ccPolarity;
    std::vector<juce::Component*> modTabOnly, envOnly, midiOnly, settingsOnly;
    juce::StringArray midiLines;

    std::map<juce::Component*, juce::String> helpFor;
    juce::String helpText;
    juce::Component* helpOver = nullptr;
    juce::Rectangle<int> helpArea, damageArea, plateArea, bayArea, headerArea;
    juce::String shownDynamic;
    juce::Image cache;
    float cacheScale = 0.0f;
    int scale = 100, bay = 0, modSel = 0;
    std::unique_ptr<lvrs::Spotlight> spotlight;   // shows what Key Map / MIDI Map / automation is moving
    std::unique_ptr<juce::TooltipWindow> tips;
    std::unique_ptr<juce::AlertWindow> saveWindow;
    fault::dsp::TickTap tickTap;
    std::vector<fault::dsp::TickEvent> recent;
};
} // namespace fault
