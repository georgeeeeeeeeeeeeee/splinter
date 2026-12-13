// Splinter in Graphite (B11-B19). Layout, colours and text from design/splinter_build.py; see PluginEditor.h.
#include "plugin/PluginEditor.h"

#include "dsp/Corrupt/Corrupt.h"
#include "dsp/Params.h"

namespace fault
{
using namespace ui;

namespace
{
// The design's coordinates are on the plate, which sits at (28, 10) in the 1280 x 820 window.
constexpr float PX = 28.0f, PY = 10.0f;
juce::Rectangle<int> at (float x, float y, float w, float h) { return juce::Rectangle<float> (x + PX, y + PY, w, h).getSmallestIntegerContainer(); }

const char* const kBendZones[] = { "Off", "Reverse", "Octave", "Two octaves", "Slew", "Tape stop", "Everything" };
const char* const kBreakZones[] = { "Off", "Halve", "Jump", "Subdivide", "Audio rate", "Silence", "Everything" };
// What each zone adds, as the design words it ("Tape stop zone: reverse, octaves, slew, stops"). Zone 2 and 3 both
// add octaves, so the list names them once.
const char* const kBendAdds[] = { "", "reverse", "octaves", "", "slew", "stops", "" };
const char* const kBreakAdds[] = { "", "halve", "jump", "subdivide", "audio rate", "silence", "" };
// Host steps as note values (B18): ticks per beat 1/16 .. 8.
const char* const kStepNotes[] = { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/32" };

juce::String trimmed (float v, int places)   // "0.50" -> "0.5", "2.00" -> "2"
{
    auto s = juce::String (v, places);
    if (s.containsChar ('.')) s = s.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return s == "-0" ? juce::String ("0") : s;
}
juce::String signedText (float v, int places)   // a true minus, "+" for positive
{
    const auto s = juce::String (v, places);
    if (s.startsWithChar ('-')) return kMinus + s.substring (1);
    return (v > 0.0f ? "+" : "") + s;
}
juce::String pct (float v) { return juce::String (juce::roundToInt (v)) + "%"; }
juce::String dbText (float v) { return (std::abs (v) < 0.05f ? juce::String ("0.0") : signedText (v, 1)) + " dB"; }
juce::String msText (float v) { return v < 10.0f ? trimmed (v, 1) + " ms" : v < 1000.0f ? juce::String (juce::roundToInt (v)) + " ms" : trimmed (v / 1000.0f, 2) + " s"; }
juce::String hzOrSeconds (double s)
{
    if (s >= 1.0) return juce::String (s, 2) + " s";
    if (s >= 0.1) return juce::String (juce::roundToInt (s * 1000.0)) + " ms";
    return juce::String (1.0 / s, 1) + " Hz";
}
juce::String list (const char* const adds[], int zone)
{
    juce::StringArray a;
    for (int z = 1; z <= std::min (zone, 5); ++z) if (*adds[z] != 0) a.add (adds[z]);
    return a.joinIntoString (", ");
}
} // namespace

FaultEditor::FaultEditor (FaultProcessor& pr)
    : AudioProcessorEditor (pr), proc (pr), view (pr.engine())
{
    auto& s = pr.getApvts();
    const auto& st = pr.engine().status();
    addAndMakeVisible (faceComp);
    faceComp.setBounds (0, 0, kWidth, kHeight);
    faceComp.addAndMakeVisible (view);
    faceComp.addAndMakeVisible (presetBox);
    view.clockText = [this] { return bufferCaption(); };

    // Knobs. The six that modulation can reach show where it has taken them, and take dropped source chips.
    const auto modulatable = [this, &st] (Knob& k, dsp::ModDest d) {
        k.destination = (int) d;
        k.modulated = [&st, d] { return st.modulated[(size_t) d].load (std::memory_order_relaxed); };
        k.onAssign = [this] (int src, int dest) {
            if (proc.assignRoute (src, dest) < 0)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Routes full", "All 8 routes are in use: clear one in Modulation.");
        };
    };
    modulatable (knob ("time", "Time", 56, 92), dsp::ModDest::time);
    knobs.back()->valueText = [this] { return timeText(); };
    modulatable (knob ("repeats", "Repeats", 56, 92), dsp::ModDest::repeats);
    knobs.back()->valueText = [this] { return juce::String (juce::roundToInt (raw ("repeats"))); };
    modulatable (knob ("mix", "Mix", 56, 92), dsp::ModDest::mix);
    knobs.back()->valueText = [this] { return pct (raw ("mix")); };
    knob ("windowing", "Windowing", 36, 76).valueText = [this] { return trimmed (raw ("windowing"), raw ("windowing") < 10.0f ? 1 : 0) + "%"; };
    knob ("width", "Width", 36, 76).valueText = [this] { return pct (raw ("width")); };
    knob ("output", "Output", 36, 76).valueText = [this] { return dbText (raw ("output")); };
    bend = &knob ("bend", "Bend", 56, 80, false);
    brk = &knob ("break", "Break", 56, 80, false);
    corrupt = &knob ("corrupt", "Corrupt", 56, 80, false);
    modulatable (*bend, dsp::ModDest::bend);
    modulatable (*brk, dsp::ModDest::brk);
    modulatable (*corrupt, dsp::ModDest::corrupt);
    knob ("fillAmount", "Amount", 36, 60).valueText = [this] { return pct (raw ("fillAmount")); };
    knob ("fillChance", "Chance", 36, 60).valueText = [this] { return pct (raw ("fillChance")); };

    // Header
    mode = std::make_unique<Segments> (&p ("mode"));
    clock = std::make_unique<Segments> (&p ("clockSource"));
    freeze = std::make_unique<LampKey> (p ("freeze"), KeyFace { "Freeze", 12.5f, 19.5f, 29.0f });
    freeze->lampState = [&st] { return st.frozen.load (std::memory_order_relaxed); };   // a gate can freeze without the parameter
    reset = std::make_unique<PushKey> (KeyFace { "Reset", 12.5f });
    reset->onPress = [this] (bool down) { auto& q = p ("reset"); q.setValueNotifyingHost (down ? 1.0f : 0.0f); };
    lvrs::Spotlight::tag (*reset, "reset");
    for (juce::Component* c : { (juce::Component*) mode.get(), (juce::Component*) clock.get(), (juce::Component*) freeze.get(), (juce::Component*) reset.get() })
        faceComp.addAndMakeVisible (c);

    // Damage
    bendOn = std::make_unique<LampKey> (p ("bendOnMacro"), KeyFace { "On", 12.5f, 21.0f, 30.0f });
    breakOn = std::make_unique<LampKey> (p ("breakOnMacro"), KeyFace { "On", 12.5f, 21.0f, 30.0f });
    corruptType = std::make_unique<KeyRow> (p ("corruptType"), 50.0f, 2.4f, 12.0f);
    corruptType->items = { "Decim.", "Dropout", "Destroy", "DJ filt.", "Vinyl" };
    for (juce::Component* c : { (juce::Component*) bendOn.get(), (juce::Component*) breakOn.get(), (juce::Component*) corruptType.get() })
        faceComp.addAndMakeVisible (c);

    // Break this bar: the key (momentary, like Reset): lit while it plays, blinking while it waits for its place.
    fillKey = std::make_unique<PushKey> (KeyFace { "Break this bar", 14.5f, 32.0f, 42.0f });
    fillKey->onPress = [this] (bool down) {
        auto& q = p ("fillTrigger");
        if ((q.getValue() > 0.5f) != down) q.setValueNotifyingHost (down ? 1.0f : 0.0f);
    };
    fillKey->lampState = [&st] {
        const int f = st.fill.load (std::memory_order_relaxed);
        return f == 2 || (f == 1 && (juce::Time::getMillisecondCounter() / 150) % 2 == 0);
    };
    lvrs::Spotlight::tag (*fillKey, "fillTrigger");
    fillLength = std::make_unique<MenuField> (p ("fillLength"));
    fillEvery = std::make_unique<MenuField> (p ("fillEvery"));
    fillEvery->shownText = [] (int i) { return i == 0 ? juce::String ("By hand") : juce::String (params::kFillEvery[i].data()).fromFirstOccurrenceOf ("Every ", false, false); };
    for (juce::Component* c : { (juce::Component*) fillKey.get(), (juce::Component*) fillLength.get(), (juce::Component*) fillEvery.get() })
        faceComp.addAndMakeVisible (c);

    // Dice
    stereo = std::make_unique<Segments> (&p ("stereoMode"));
    noteToSpeed = std::make_unique<LampKey> (p ("noteToSpeed"), KeyFace { u8 ("Note\xe2\x86\x92speed"), 12.0f, 9.0f, 17.5f });
    seed = std::make_unique<SeedField> (p ("seed"));
    corruptSet = std::make_unique<Segments> (&p ("corruptSet"));
    for (juce::Component* c : { (juce::Component*) stereo.get(), (juce::Component*) noteToSpeed.get(), (juce::Component*) seed.get(), (juce::Component*) corruptSet.get() })
        faceComp.addAndMakeVisible (c);

    // The lower bay
    bayTabs = std::make_unique<Segments> (nullptr, 13.0f);
    bayTabs->items = { "Modulation", "MIDI", "Settings" };
    bayTabs->onPick = [this] (int t) { setBayTab (t); };
    faceComp.addAndMakeVisible (*bayTabs);
    // Modulation: Mod 1-4 and Env as words, the scope, each modulator's controls, Env's knobs, the routes.
    modTabs.names = { "Mod 1", "Mod 2", "Mod 3", "Mod 4", "Env" };
    modTabs.xs = { 10.5f, 67.0f, 126.5f, 185.5f, 245.5f };
    modTabs.onPick = [this] (int t) { setModTab (t); };
    faceComp.addAndMakeVisible (modTabs);
    faceComp.addAndMakeVisible (scope);
    modTabOnly = { &modTabs, &scope, &routeList };
    for (int m = 0; m < dsp::kNumModulators; ++m)
    {
        auto& set = modSets[(size_t) m];
        const juce::String id = "mod" + juce::String (m + 1);
        set.shape = std::make_unique<ShapeKeys> (p (id + "Shape"));
        set.polarity = std::make_unique<Segments> (&p (id + "Polarity"));
        set.polarity->items = { "Uni", "Bi" };
        set.rate = std::make_unique<Knob> (p (id + "Rate"), "Rate", 44, 90);
        set.phase = std::make_unique<Knob> (p (id + "Phase"), "Phase", 44, 90);
        set.phase->valueText = [this, id] { return juce::String (juce::roundToInt (raw ((id + "Phase").toRawUTF8()))) + u8 ("\xc2\xb0"); };
        // Rate: free in Hz, or synced to a note length. While synced the dial turns the length (its lowest step is
        // Free); a click on the value picks Free or a length from a menu.
        auto* rate = set.rate.get();
        rate->valueText = [this, id] {
            const int sync = juce::roundToInt (raw ((id + "Sync").toRawUTF8()));
            if (sync > 0) return juce::String (dsp::kSyncDivisions[(size_t) sync - 1].name) + " sync";
            const float hz = raw ((id + "Rate").toRawUTF8());
            return trimmed (hz, hz < 1.0f ? 3 : 2) + " Hz";
        };
        rate->onValueClick = [this, id, rate] {
            juce::PopupMenu menu;
            auto& sync = p (id + "Sync");
            const int cur = juce::roundToInt (sync.convertFrom0to1 (sync.getValue()));
            const auto names = sync.getAllValueStrings();
            for (int i = 0; i < names.size(); ++i)
                menu.addItem (names[i], true, i == cur, [&sync, i] { sync.beginChangeGesture(); sync.setValueNotifyingHost (sync.convertTo0to1 ((float) i)); sync.endChangeGesture(); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rate).withStandardItemHeight (22));
        };
        for (juce::Component* c : { (juce::Component*) set.shape.get(), (juce::Component*) set.polarity.get(), (juce::Component*) set.rate.get(), (juce::Component*) set.phase.get() })
            faceComp.addChildComponent (c);
    }
    for (auto [id, name] : { std::pair { "envAttack", "Attack" }, { "envRelease", "Release" }, { "envGain", "Gain" } })
    {
        auto& k = knob (id, name, 44, 90);
        envOnly.push_back (&k);
        k.setVisible (false);
    }
    knobs[knobs.size() - 3]->valueText = [this] { return msText (raw ("envAttack")); };
    knobs[knobs.size() - 2]->valueText = [this] { return msText (raw ("envRelease")); };
    knobs[knobs.size() - 1]->valueText = [this] { return dbText (raw ("envGain")); };
    for (int r = 0; r < dsp::kNumRoutes; ++r)
    {
        auto& row = routes[(size_t) r];
        const juce::String id = "route" + juce::String (r + 1);
        row.source = std::make_unique<MenuText> (p (id + "Source"), mono (12.5f));
        row.dest = std::make_unique<MenuText> (p (id + "Dest"), font (13.0f));
        row.depth = std::make_unique<DepthBar> (p (id + "Depth"), 280.0f);
        for (juce::Component* c : { (juce::Component*) row.source.get(), (juce::Component*) row.dest.get(), (juce::Component*) row.depth.get() })
            routeList.addAndMakeVisible (c);
        row.source->onPick = row.dest->onPick = [this] (int) { layoutRoutes(); };
    }
    faceComp.addAndMakeVisible (routeList);
    routeList.setInterceptsMouseClicks (false, true);

    // MIDI: the gate notes (click, then play a note), Gate Mode, the CC lanes (click, then move a controller).
    for (int g = 0; g < dsp::kNumGates; ++g)
    {
        gateKeys[(size_t) g] = std::make_unique<PushKey> (KeyFace { params::kGateNames[g].data(), 12.0f, 11.0f, 22.0f });
        gateKeys[(size_t) g]->onPress = [this, g] (bool down) { if (down) proc.learnGate.store (proc.learnGate.load() == g ? -1 : g); };
        gateKeys[(size_t) g]->lampState = [this, g] { return proc.learnGate.load() == g; };
        gateKeys[(size_t) g]->rightText = [this, g] {
            const int n = proc.gateNotes[(size_t) g].load();
            return proc.learnGate.load() == g ? u8 ("play\xe2\x80\xa6") : n < 0 ? juce::String ("none") : juce::MidiMessage::getMidiNoteName (n, true, true, 3);
        };
        faceComp.addChildComponent (*gateKeys[(size_t) g]);
        midiOnly.push_back (gateKeys[(size_t) g].get());
    }
    gateMode = std::make_unique<Segments> (&p ("gateMode"));
    faceComp.addChildComponent (*gateMode);
    midiOnly.push_back (gateMode.get());
    for (int c = 0; c < dsp::kNumCcLanes; ++c)
    {
        ccKeys[(size_t) c] = std::make_unique<PushKey> (KeyFace { "Lane " + juce::String (c + 1), 12.0f, 11.0f, 22.0f });
        ccKeys[(size_t) c]->rightText = [this, c] { return proc.learnCc.load() == c ? u8 ("move\xe2\x80\xa6") : "CC " + juce::String (proc.ccNumbers[(size_t) c].load()); };
        ccKeys[(size_t) c]->onPress = [this, c] (bool down) { if (down) proc.learnCc.store (proc.learnCc.load() == c ? -1 : c); };
        ccKeys[(size_t) c]->lampState = [this, c] { return proc.learnCc.load() == c; };
        ccPolarity[(size_t) c] = std::make_unique<Segments> (&p ("cc" + juce::String (c + 1) + "Polarity"));
        ccPolarity[(size_t) c]->items = { "Uni", "Bi" };
        faceComp.addChildComponent (*ccKeys[(size_t) c]);
        faceComp.addChildComponent (*ccPolarity[(size_t) c]);
        midiOnly.push_back (ccKeys[(size_t) c].get());
        midiOnly.push_back (ccPolarity[(size_t) c].get());
    }

    // Settings
    freezeMode = std::make_unique<Segments> (&p ("freezeButtonMode"));
    corruptAsReset = std::make_unique<LampKey> (p ("corruptAsReset"), KeyFace { "Corrupt gate resets", 12.0f, 11.0f, 22.0f });
    safetyClip = std::make_unique<LampKey> (p ("safetyClip"), KeyFace { "Output clip (0 dBFS)", 12.0f, 11.0f, 22.0f });
    restore = std::make_unique<PushKey> (KeyFace { "Restore defaults", 12.0f });
    restore->onPress = [this] (bool down) { if (! down) proc.restoreDefaults(); };
    for (juce::Component* c : { (juce::Component*) freezeMode.get(), (juce::Component*) corruptAsReset.get(), (juce::Component*) safetyClip.get(), (juce::Component*) restore.get() })
    {
        faceComp.addChildComponent (c);
        settingsOnly.push_back (c);
    }
    for (auto [id, name] : { std::pair { "bendAtten", "Bend atten" }, { "breakAtten", "Break atten" }, { "corruptAtten", "Corrupt atten" } })
    {
        auto& k = knob (id, name, 44, 90);
        k.valueText = [this, id] { return pct (raw (id)); };
        k.setVisible (false);
        settingsOnly.push_back (&k);
    }

    // The window size, at the right of the help line.
    sizeButton.onClick = [this] {
        juce::PopupMenu m;
        for (int pc : { 100, 125, 150, 200 })
            m.addItem (juce::String (pc) + "%", true, pc == scale, [this, pc] { setScale (pc); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sizeButton).withMinimumWidth (90).withStandardItemHeight (24));
    };
    sizeButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    faceComp.addAndMakeVisible (sizeButton);

    // ---- layout (the design's px, plate coordinates) ----
    presetBox.setBounds (at (256, 18, 170, 28));
    mode->setBounds (at (494, 18, 134, 28));
    clock->setBounds (at (700, 18, 170, 28));
    freeze->setBounds (at (934, 18, 80, 28));
    reset->setBounds (at (1022, 18, 60, 28));
    view.setBounds (at (24, 64, 796, 316));
    damageArea = at (836, 64, 364, 316);
    for (int i = 0; i < 3; ++i) (i == 0 ? bend : i == 1 ? brk : corrupt)->place (880 + PX, 134 + 74 * i + PY);
    bendOn->setBounds (at (1120, 106, 64, 26));
    breakOn->setBounds (at (1120, 180, 64, 26));
    corruptType->setBounds (at (926, 332, 260, 29));
    const auto place = [this] (const char* id, float cx, float cy) { for (auto& k : knobs) if (k->paramID() == id) k->place (cx + PX, cy + PY); };
    place ("time", 76, 456); place ("repeats", 172, 456); place ("mix", 268, 456);
    place ("windowing", 356, 455.5f); place ("width", 436, 455.5f); place ("output", 516, 455.5f);
    fillKey->setBounds (at (594, 432, 150, 40));
    fillLength->setBounds (at (646, 486, 98, 24));
    fillEvery->setBounds (at (646, 520, 98, 24));
    place ("fillAmount", 786, 450); place ("fillChance", 846, 450);
    stereo->setBounds (at (984, 433, 120, 26));
    noteToSpeed->setBounds (at (1112, 432, 88, 26));
    seed->setBounds (at (984, 470, 120, 26));
    corruptSet->setBounds (at (984, 508, 120, 26));
    plateArea = at (24, 398, 1176, 176);
    bayArea = at (24, 580, 1176, 172);
    bayTabs->setBounds (at (24, 590, 329, 30));
    modTabs.setBounds (at (370, 594, 300, 22));
    scope.setBounds (at (24, 636, 220, 110));
    for (auto& set : modSets)
    {
        set.shape->setBounds (at (264.5f, 654, 149, 55));
        set.polarity->setBounds (at (317, 716, 96, 24));
        set.rate->place (484 + PX, 661.5f + PY);
        set.phase->place (584 + PX, 661.5f + PY);
    }
    place ("envAttack", 324, 661.5f); place ("envRelease", 424, 661.5f); place ("envGain", 524, 661.5f);
    routeList.setBounds (at (690, 662, 510, 90));
    for (int g = 0; g < dsp::kNumGates; ++g) gateKeys[(size_t) g]->setBounds (at (24 + (float) (g % 4) * 128, 656 + (float) (g / 4) * 32, 122, 26));
    gateMode->setBounds (at (588, 720, 190, 24));
    for (int c = 0; c < dsp::kNumCcLanes; ++c)
    {
        ccKeys[(size_t) c]->setBounds (at (588 + (float) (c % 2) * 232, 656 + (float) (c / 2) * 32, 124, 26));   // "Lane 1 ... CC 1"
        ccPolarity[(size_t) c]->setBounds (at (718 + (float) (c % 2) * 232, 657 + (float) (c / 2) * 32, 96, 24));
    }
    freezeMode->setBounds (at (24, 656, 200, 26));
    place ("bendAtten", 300, 674); place ("breakAtten", 390, 674); place ("corruptAtten", 480, 674);
    corruptAsReset->setBounds (at (560, 656, 170, 26));
    safetyClip->setBounds (at (760, 656, 170, 26));
    restore->setBounds (at (1050, 656, 150, 26));
    helpArea = at (24, 760, 1176, 28);
    headerArea = at (0, 0, 1224, 60);
    sizeButton.setBounds (helpArea.withTrimmedLeft (helpArea.getWidth() - 62));
    layoutRoutes();

    buildHelp();
    for (auto& k : knobs) k->setLit (false);
    spotlight = std::make_unique<lvrs::Spotlight> (pr, faceComp);
    for (auto [glass, r] : { std::pair<lvrs::GlassLayer*, juce::Rectangle<int>> { &bufferGlass, at (24, 64, 796, 316) }, { &scopeGlass, at (24, 636, 220, 110) } })
    {   // the glass over each screen, above its live content, under the surface layer
        faceComp.addAndMakeVisible (*glass);
        glass->setScreen (r);
        glass->setAlwaysOnTop (true);
    }
    faceComp.addAndMakeVisible (surface);   // lever-design K36, over everything, takes no clicks
    surface.setBounds (0, 0, kWidth, kHeight);
    surface.setAlwaysOnTop (true);
    lvrs::LeverLook::styleSpotlight (spotlight->style, kFinish);
    spotlight->style.paintGlow = [this] (juce::Graphics& g, juce::Component& target, juce::Rectangle<float> area, float a) {
        if (auto* k = dynamic_cast<Knob*> (&target))   // a knob is lit as its dial (a ring round the knob)
            lvrs::LeverLook::spotlightGlow (g, k->slider, spotlight->getLocalArea (&k->slider, k->slider.getLocalBounds()).toFloat(), a, kFinish);
        else
            lvrs::LeverLook::spotlightGlow (g, target, area, a, kFinish);
    };
    spotlight->onReveal = [this] (const juce::String&, juce::Component& c) {   // a control on a hidden tab: show it
        const auto has = [&c] (const std::vector<juce::Component*>& v) { return std::find (v.begin(), v.end(), &c) != v.end(); };
        for (int m = 0; m < dsp::kNumModulators; ++m)
        {
            const auto& set = modSets[(size_t) m];
            if (&c == set.shape.get() || &c == set.polarity.get() || &c == set.rate.get() || &c == set.phase.get()) { setBayTab (0); setModTab (m); return; }
        }
        if (has (envOnly)) { setBayTab (0); setModTab (4); }
        else if (routeList.isParentOf (&c)) setBayTab (0);
        else if (has (midiOnly)) setBayTab (1);
        else if (has (settingsOnly)) setBayTab (2);
    };
    spotlight->setBounds (faceComp.getLocalBounds());
    faceComp.addAndMakeVisible (*spotlight);   // last, over everything
    setLookAndFeel (&knobLook());              // menus and tooltips in the Lever look
    tips = std::make_unique<juce::TooltipWindow> (&faceComp, 600);
    modSel = juce::jlimit (0, 4, (int) s.state.getProperty ("modTab", 0));
    setBayTab ((int) s.state.getProperty ("bayTab", 0));
    setScale ((int) s.state.getProperty ("uiScale", 100));
    startTimerHz (60);
}

FaultEditor::~FaultEditor()
{
    stopTimer();
    tips.reset();
    setLookAndFeel (nullptr);
}

Knob& FaultEditor::knob (const char* id, const char* name, int px, int width, bool text)
{
    knobs.push_back (std::make_unique<Knob> (p (id), name, px, width, text));
    faceComp.addAndMakeVisible (*knobs.back());
    return *knobs.back();
}

void FaultEditor::setScale (int percent)
{
    scale = (percent == 125 || percent == 150 || percent == 200) ? percent : 100;
    proc.getApvts().state.setProperty ("uiScale", scale, nullptr);   // a property of the saved state, not a parameter
    sizeButton.label = juce::String (scale) + "%";
    sizeButton.repaint();
    const float k = (float) scale / 100.0f;
    faceComp.setTransform (juce::AffineTransform::scale (k));
    setSize (juce::roundToInt ((float) kWidth * k), juce::roundToInt ((float) kHeight * k));
}

void FaultEditor::setBayTab (int t)
{
    bay = juce::jlimit (0, 2, t);
    proc.getApvts().state.setProperty ("bayTab", bay, nullptr);
    bayTabs->setSelected (bay);
    for (auto* c : modTabOnly) c->setVisible (bay == 0);
    for (auto* c : midiOnly) c->setVisible (bay == 1);
    for (auto* c : settingsOnly) c->setVisible (bay == 2);
    setModTab (modSel);
}

void FaultEditor::setModTab (int t)
{
    modSel = juce::jlimit (0, 4, t);
    proc.getApvts().state.setProperty ("modTab", modSel, nullptr);
    modTabs.chosen = modSel;
    modTabs.repaint();
    for (int m = 0; m < dsp::kNumModulators; ++m)
    {
        const bool show = bay == 0 && m == modSel;
        auto& set = modSets[(size_t) m];
        for (juce::Component* c : { (juce::Component*) set.shape.get(), (juce::Component*) set.polarity.get(), (juce::Component*) set.rate.get(), (juce::Component*) set.phase.get() })
            c->setVisible (show);
    }
    for (auto* c : envOnly) c->setVisible (bay == 0 && modSel == 4);
    faceComp.repaint (bayArea);
}

// Routes in use first, then one empty row to add; four show at a time and the wheel scrolls the rest.
void FaultEditor::layoutRoutes()
{
    std::vector<int> order;
    for (int r = 0; r < dsp::kNumRoutes; ++r) if (routes[(size_t) r].used()) order.push_back (r);
    for (int r = 0; r < dsp::kNumRoutes; ++r) if (! routes[(size_t) r].used()) { order.push_back (r); break; }
    routeScroll = juce::jlimit (0, std::max (0, (int) order.size() - 4), routeScroll);
    for (auto& row : routes) { row.source->setVisible (false); row.dest->setVisible (false); row.depth->setVisible (false); }
    for (int i = routeScroll; i < std::min ((int) order.size(), routeScroll + 4); ++i)
    {
        auto& row = routes[(size_t) order[(size_t) i]];
        const int y = (i - routeScroll) * 22 + 2;   // row centres 673.5 + 22 i (plate)
        row.source->setBounds (0, y, 64, 18);
        row.dest->setBounds (92, y, 78, 18);
        row.depth->setBounds (172, y, 338, 18);
        row.source->setVisible (true); row.dest->setVisible (true); row.depth->setVisible (true);
    }
    faceComp.repaint (bayArea);
}

std::vector<std::pair<juce::Component*, juce::String>> FaultEditor::controls() const
{
    std::vector<std::pair<juce::Component*, juce::String>> out;
    for (auto& k : knobs) out.emplace_back (k.get(), k->paramID());
    for (auto& set : modSets)
    {
        out.emplace_back (set.shape.get(), set.shape->paramID());
        out.emplace_back (set.polarity.get(), set.polarity->paramID());
        out.emplace_back (set.rate.get(), set.rate->paramID());
        out.emplace_back (set.phase.get(), set.phase->paramID());
    }
    for (auto* c : { mode.get(), clock.get(), stereo.get(), corruptSet.get(), gateMode.get(), freezeMode.get() }) out.emplace_back (c, c->paramID());
    for (auto& c : ccPolarity) out.emplace_back (c.get(), c->paramID());
    for (auto* c : { freeze.get(), bendOn.get(), breakOn.get(), noteToSpeed.get(), corruptAsReset.get(), safetyClip.get() }) out.emplace_back (c, c->paramID());
    // The On keys carry the other mode's toggle too (Reverse / Silence in Micro).
    const bool micro = raw ("mode") > 0.5f;
    out.emplace_back (bendOn.get(), micro ? "bendOnMacro" : "bendOnMicro");
    out.emplace_back (breakOn.get(), micro ? "breakOnMacro" : "breakOnMicro");
    out.emplace_back (corruptType.get(), corruptType->paramID());
    out.emplace_back (fillLength.get(), fillLength->paramID());
    out.emplace_back (fillEvery.get(), fillEvery->paramID());
    out.emplace_back (seed.get(), "seed");
    out.emplace_back (reset.get(), "reset");
    out.emplace_back (fillKey.get(), "fillTrigger");
    for (auto& r : routes)
    {
        out.emplace_back (r.source.get(), r.source->paramID());
        out.emplace_back (r.dest.get(), r.dest->paramID());
        out.emplace_back (r.depth.get(), r.depth->paramID());
    }
    return out;
}

// ---- text ------------------------------------------------------------------------------------------------------------
juce::String FaultEditor::stepText() const
{
    const int src = juce::roundToInt (raw ("clockSource"));
    const float t = raw ("time");
    if (src == 0) return hzOrSeconds (dsp::Clock::internalPeriodSeconds (t));
    const int stp = dsp::Clock::hostStep (t);
    return src == 1 ? juce::String (kStepNotes[stp]) : juce::String (dsp::Clock::kRateNames[(size_t) stp]) + " per pulse";
}

juce::String FaultEditor::timeText() const { return stepText(); }

juce::String FaultEditor::clockLine() const
{
    const int src = juce::roundToInt (raw ("clockSource"));
    return juce::String (src == 0 ? "Internal" : src == 1 ? "Host" : "Note") + kDot + stepText();
}

juce::String FaultEditor::bufferCaption() const
{
    const int n = std::max (1, juce::roundToInt (raw ("repeats")));
    return "Buffer" + kDot + stepText() + kDot + juce::String (n) + (n == 1 ? " slice" : " slices") + kDot + (raw ("stereoMode") > 0.5f ? "shared dice" : "unique dice");
}

juce::String FaultEditor::seedText() const
{
    const int v = seed->seed();
    return juce::String (v) + (v == 0 ? "  " + SeedField::words (0) : juce::String());
}

juce::String FaultEditor::damageValue (int row) const
{
    const bool micro = raw ("mode") > 0.5f;
    if (row == 0)
    {
        const float v = raw ("bend");
        return micro ? signedText (-3.0f + 6.0f * v, 2) + " oct" : juce::String (juce::roundToInt (v * 100.0f)) + "%";
    }
    if (row == 1) return juce::String (juce::roundToInt (raw ("break") * 100.0f)) + "%";
    const float v = raw ("corrupt");
    return v <= 0.0f ? juce::String ("Off") : juce::String (juce::roundToInt (v * 100.0f)) + "%";
}

// The meaning lines (B16): the zone tables in words, or (Micro) what the knob does directly.
juce::String FaultEditor::damageLine (int row) const
{
    const bool micro = raw ("mode") > 0.5f;
    if (row < 2)
    {
        const float v = raw (row == 0 ? "bend" : "break");
        if (micro)
        {
            if (row == 0)
                return "Plays at " + signedText (-3.0f + 6.0f * v, 2) + " octaves" + (raw ("bendOnMicro") > 0.5f ? ", reversed." : ".");
            if (raw ("breakOnMicro") > 0.5f) return "Silences " + juce::String (juce::roundToInt (v * 90.0f)) + "% of each slice.";
            const int n = std::max (1, juce::roundToInt (raw ("repeats")));
            return n <= 1 ? juce::String ("Traverse: with Repeats at 1 it plays straight through.")
                          : "Plays slice " + juce::String (std::min (n - 1, (int) std::floor (v * (float) n)) + 1) + " of " + juce::String (n) + ".";
        }
        float pos = 0.0f;
        const auto& t = proc.macroTables();
        const int z = dsp::MacroTables::zoneOf (row == 0 ? t.bendZoneStart : t.breakZoneStart, v, pos);
        if (raw (row == 0 ? "bendOnMacro" : "breakOnMacro") < 0.5f) return row == 0 ? "Off: press On to let the dice bend." : "Off: press On to let the dice break.";
        if (z == 0) return "Off. Turn it up to let the dice play.";
        const auto zone = juce::String (row == 0 ? kBendZones[z] : kBreakZones[z]);
        if (z == 6) return "Everything zone: every option, stacked.";
        return zone + " zone: " + list (row == 0 ? kBendAdds : kBreakAdds, z);
    }
    const float v = raw ("corrupt");
    const auto type = dsp::Corrupt::effectiveType ((dsp::CorruptType) juce::roundToInt (raw ("corruptType")),
                                                   raw ("corruptSet") > 0.5f ? dsp::CorruptSet::original3 : dsp::CorruptSet::all);
    const bool dj = type == dsp::CorruptType::djFilter;
    const juce::String off = dj ? " At the centre it is off." : " At 0 it is off.";
    if (dsp::Corrupt::isBypass (type, v)) return juce::String (dj ? "DJ filter" : juce::String (params::kCorruptTypes[(size_t) type].data())) + kDot + "off." + off;
    switch (type)
    {
        case dsp::CorruptType::decimate: return "Decimate" + kDot + "step " + juce::String (dsp::Corrupt::decimatePreset (v) + 1) + " of " + juce::String ((int) dsp::kDecimatePresets.size()) + "." + off;
        case dsp::CorruptType::dropout: return "Dropout" + kDot + (v < 0.5f ? "few, long gaps." : "many, short gaps.") + off;
        case dsp::CorruptType::destroy:
            return "Destroy" + kDot + (v <= 0.5f ? "drive +" + juce::String (juce::roundToInt (60.0f * v)) + " dB." : "clip and fold " + juce::String (juce::roundToInt ((v - 0.5f) * 200.0f)) + "%.") + off;
        case dsp::CorruptType::djFilter:
        {
            const double t = std::clamp ((std::abs (v - 0.5) - dsp::DjFilter::kDeadZone) / (0.5 - dsp::DjFilter::kDeadZone), 0.0, 1.0);
            const double hz = v < 0.5f ? 20000.0 * std::pow (50.0 / 20000.0, t) : 20.0 * std::pow (8000.0 / 20.0, t);
            return "DJ filter" + kDot + (v < 0.5f ? "low-pass " : "high-pass ") + (hz >= 1000.0 ? juce::String (hz / 1000.0, 1) + " kHz." : juce::String ((int) hz) + " Hz.") + off;
        }
        case dsp::CorruptType::vinyl: return "Vinyl" + kDot + "age " + juce::String (juce::roundToInt (v * 100.0f)) + "%." + off;
    }
    return {};
}

// ---- help ------------------------------------------------------------------------------------------------------------
void FaultEditor::buildHelp()
{
    const auto k = [this] (const char* id) -> juce::Component* { for (auto& x : knobs) if (x->paramID() == id) return x.get(); return nullptr; };
    const std::pair<juce::Component*, const char*> list[] = {
        { &presetBox, "Preset: pick a preset, or save your own." },
        { mode.get(), "Mode: Macro rolls dice for Bend and Break on every tick. Micro: Bend is speed, Break picks the slice or the silence." },
        { clock.get(), "Clock: Internal runs free (Time is the period); Host follows the tempo (Time picks a note value); Note: each Note-clock gate note is a pulse." },
        { freeze.get(), "Freeze: stop recording; the window keeps playing what's in the buffer." },
        { reset.get(), "Reset: re-sync the clock and capture a new window." },
        { &view, "Buffer: the window that's playing, left channel above right, with its slices and playheads." },
        { bend, "Bend: how far the dice bend speed and direction. Each zone adds one: reverse, octaves, slew, tape stops." },
        { brk, "Break: how often the dice cut the window up. Each zone adds one: halve, jump, subdivide, audio rate, silence." },   // the design's wording
        { corrupt, "Corrupt: how hard the Corrupt effect works. At 0 it is off." },
        { bendOn.get(), "On: let the Bend dice play. In Micro: Reverse." },
        { breakOn.get(), "On: let the Break dice play. In Micro: Silence (off: Traverse)." },
        { corruptType.get(), "Corrupt type: Decimate, Dropout, Destroy, DJ filter or Vinyl." },
        { k ("time"), "Time: the tick's length. Internal: 16 s to 80 Hz. Host: a note value locked to the bar." },
        { k ("repeats"), "Repeats: how many slices the window is cut into." },
        { k ("mix"), "Mix: dry to wet." },
        { k ("windowing"), "Windowing: a short fade at each slice edge, against clicks." },
        { k ("width"), "Width: stereo width. 50% is as recorded." },
        { k ("output"), "Output: level after everything." },
        { fillKey.get(), "Break this bar: waits for its place before the next bar line, glitches it, and lets go on the downbeat." },
        { fillLength.get(), "Length: how much breaks: the last beat, the last two, the whole bar or two bars." },
        { fillEvery.get(), "Every: by hand, or on its own at the end of every 2, 4, 8 or 16 bars, with the Chance." },
        { k ("fillAmount"), "Amount: how hard the bar breaks." },
        { k ("fillChance"), "Chance: on its own (Every), the chance each time that the bar breaks." },
        { stereo.get(), "Stereo: Unique gives each side its own dice; Shared gives both the same." },
        { noteToSpeed.get(), "Note to speed: a MIDI note's pitch sets the speed." },
        { seed.get(), "Seed: 0 rolls new dice each run; any other number repeats the same run. Drag or scroll; double-click for 0." },
        { corruptSet.get(), "Corrupt set: All five types, or the original three." },
        { bayTabs.get(), "Modulation, MIDI and Settings." },
        { &modTabs, "Mod 1 to 4 and the envelope follower." },
        { &scope, "Scope: the source moving." },
        { &routeList, "Routes: a source, where it goes, and how much. Drag the bar; double-click for 0." },
        { gateMode.get(), "Gates: Latching flips on each note; Momentary holds while the note is down." },
        { freezeMode.get(), "Freeze button: Latching flips on each press; Momentary holds while pressed." },
        { k ("bendAtten"), "Bend atten: how far modulation can move Bend." },
        { k ("breakAtten"), "Break atten: how far modulation can move Break." },
        { k ("corruptAtten"), "Corrupt atten: how far modulation can move Corrupt." },
        { corruptAsReset.get(), "Corrupt gate resets: the Corrupt gate note also resets the clock." },
        { safetyClip.get(), "Output clip: a soft clip at 0 dBFS." },
        { restore.get(), "Restore defaults: Windowing 2%, Output 0 dB, Bend / Break / Freeze off, Macro, Unique, latching, routes cleared." },
    };
    for (auto [c, t] : list) if (c != nullptr) helpFor[c] = t;
    for (int m = 0; m < dsp::kNumModulators; ++m)
    {
        const auto n = "Mod " + juce::String (m + 1);
        helpFor[modSets[(size_t) m].shape.get()] = "Shape: " + n + "'s wave: sine, triangle, saw, square, sample and hold, smooth random.";
        helpFor[modSets[(size_t) m].polarity.get()] = "Polarity: Uni moves up from zero; Bi moves both ways.";
        helpFor[modSets[(size_t) m].rate.get()] = "Rate: how fast, in Hz, or synced to a note value. Click the value to sync.";
        helpFor[modSets[(size_t) m].phase.get()] = "Phase: where in its cycle it starts.";
    }
    helpFor[envOnly[0]] = "Attack: how fast the envelope follower rises.";
    helpFor[envOnly[1]] = "Release: how fast it falls.";
    helpFor[envOnly[2]] = "Gain: the input level into the follower.";
    for (auto& g : gateKeys) helpFor[g.get()] = "Gate note: click, then play a note to make it this gate.";
    for (auto& c : ccKeys) helpFor[c.get()] = "CC lane: click, then move a controller to assign it.";
    for (auto& c : ccPolarity) helpFor[c.get()] = "Polarity: Uni moves up from zero; Bi moves both ways.";
}

void FaultEditor::updateHelp()
{
    juce::String t;
    for (auto* c = helpOver; c != nullptr && c != this; c = c->getParentComponent())
        if (auto it = helpFor.find (c); it != helpFor.end()) { t = it->second; break; }
    if (t != helpText) { helpText = t; faceComp.repaint (helpArea); }
}

// ---- presets ---------------------------------------------------------------------------------------------------------
void FaultEditor::presetMenu()
{
    auto& pm = proc.presetManager();
    juce::PopupMenu m;
    juce::String cat;
    juce::PopupMenu sub;
    const auto flush = [&] { if (cat.isNotEmpty()) m.addSubMenu (cat, sub); sub = {}; };
    for (int i = 0; i < (int) pm.presets().size(); ++i)
    {
        const auto& pr = pm.presets()[(size_t) i];
        if (pr.category != cat) { flush(); cat = pr.category; }
        sub.addItem (pr.name, true, i == pm.current(), [this, i] { juce::String err; proc.presetManager().load (i, err); });
    }
    flush();
    m.addSeparator();
    const int n = (int) pm.presets().size();
    const auto step = [this, n] (int d) {
        if (n == 0) return;
        const int cur = proc.presetManager().current();
        juce::String err;
        proc.presetManager().load (((cur < 0 ? (d > 0 ? -1 : 0) : cur) + d + n) % n, err);
    };
    m.addItem ("Next", [step] { step (1); });
    m.addItem ("Previous", [step] { step (-1); });
    m.addItem (u8 ("Save preset\xe2\x80\xa6"), [this] { savePreset(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBox).withMinimumWidth (presetBox.getWidth()).withStandardItemHeight (22));
}

void FaultEditor::savePreset()
{
    saveWindow = std::make_unique<juce::AlertWindow> ("Save preset", "Saved to " + PresetManager::userFolder().getFullPathName(), juce::MessageBoxIconType::NoIcon, this);
    saveWindow->addTextEditor ("name", proc.presetManager().currentName(), "Name");
    saveWindow->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int r) {
        if (r == 1 && saveWindow != nullptr)
        {
            juce::String err;
            if (! proc.presetManager().save (saveWindow->getTextEditorContents ("name"), err))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save", err);
        }
        saveWindow.reset();
    }), false);
}

void FaultEditor::PresetBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    display (g, r);
    const auto& pm = ed.proc.presetManager();
    const auto name = ed.presetLabel.isNotEmpty() ? ed.presetLabel : pm.currentName().isNotEmpty() ? pm.currentName() : juce::String ("Init");
    textAt (g, name, 11.0f, r.getCentreY(), r.getWidth() - 36.0f, mono (12.5f), colours::ochre);
    chevron (g, r);
}

void FaultEditor::SizeButton::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff2c2d31));
    g.fillRect (0.0f, 4.0f, 1.0f, (float) getHeight() - 8.0f);
    textAt (g, label, 12.0f, (float) getHeight() * 0.5f, 48.0f, mono (12.5f), isMouseOver() ? colours::text : colours::muted);
}

// ---- timer -----------------------------------------------------------------------------------------------------------
void FaultEditor::timerCallback()
{
    // New ticks from the engine, in order (dsp/TickTap.h); kept for the buffer view (no stamps in Micro).
    view.setMicro (raw ("mode") > 0.5f);
    tickTap.drain (proc.engine(), [this] (const fault::dsp::TickEvent& t) {
        recent.push_back (t);
        if (recent.size() > kTickHistory) recent.erase (recent.begin());
        view.addTick (t);
    });
    view.setFill (proc.engine().status().fill.load (std::memory_order_relaxed));
    {
        auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
        if (under != nullptr && (under == this || isParentOf (under))) helpOver = under == &sizeButton ? nullptr : under;
        updateHelp();
    }
    auto& s = proc.getApvts();
    const bool micro = raw ("mode") > 0.5f;
    // The On keys act on the current mode's toggle (DECISIONS D9): Reverse and Silence in Micro.
    bendOn->attach (p (micro ? "bendOnMicro" : "bendOnMacro"));
    breakOn->attach (p (micro ? "breakOnMicro" : "breakOnMacro"));
    bendOn->setText (micro ? "Reverse" : "On", micro ? 9.0f : 21.0f, micro ? 17.0f : 30.0f);
    breakOn->setText (micro ? "Silence" : "On", micro ? 9.0f : 21.0f, micro ? 17.0f : 30.0f);
    // Rate: the dial turns Sync while synced.
    for (int m = 0; m < dsp::kNumModulators; ++m)
    {
        const juce::String id = "mod" + juce::String (m + 1);
        modSets[(size_t) m].rate->attachTo (p (id + (s.getRawParameterValue (id + "Sync")->load() > 0.5f ? "Sync" : "Rate")));
    }
    for (auto& k : knobs) { k->refresh(); k->setLit (spotlight->isLit (k->paramID())); }
    for (auto& set : modSets) { set.rate->refresh(); set.phase->refresh(); set.rate->setLit (spotlight->isLit (set.rate->paramID())); }
    freeze->refresh();
    fillKey->refresh();
    for (auto& g : gateKeys) g->refresh();
    for (auto& c : ccKeys) c->refresh();
    fillKey->enabledLook = true;

    // The scope: the shown modulator, or the envelope follower.
    if (bay == 0)
    {
        const auto& st = proc.engine().status();
        const bool env = modSel == 4;
        const bool bi = ! env && s.getRawParameterValue ("mod" + juce::String (modSel + 1) + "Polarity")->load() > 0.5f;
        scope.push (st.sources[(size_t) (env ? (int) dsp::ModSource::env : (int) dsp::ModSource::mod1 + modSel)].load(), bi);
    }
    // MIDI: what arrived (the last three), the learn keys' notes.
    {
        std::array<MidiLogEvent, 64> ev;
        for (int n; (n = proc.popMidi (ev.data(), (int) ev.size())) > 0;)
            for (int i = 0; i < n; ++i)
            {
                const auto& e = ev[(size_t) i];
                juce::String line;
                switch (e.kind)
                {
                    case MidiLogEvent::Kind::noteOn: line << "note on  " << juce::MidiMessage::getMidiNoteName (e.data1, true, true, 3) << " vel " << e.data2; break;
                    case MidiLogEvent::Kind::noteOff: line << "note off " << juce::MidiMessage::getMidiNoteName (e.data1, true, true, 3); break;
                    case MidiLogEvent::Kind::cc: line << "CC " << e.data1 << " = " << e.data2; break;
                    case MidiLogEvent::Kind::pitchBend:
                    case MidiLogEvent::Kind::other: continue;
                }
                midiLines.add (line);
            }
        while (midiLines.size() > 3) midiLines.remove (0);
    }
    // Everything drawn live (Damage's text, the clock step, captions, the routes' count, the MIDI tab's text): repaint
    // when it changes.
    juce::String d = stepText() + "|" + clockLine() + "|" + presetLabel + proc.presetManager().currentName() + "|" + juce::String (bay) + juce::String (modSel);
    for (int r = 0; r < 3; ++r) d << "|" << damageValue (r) << damageLine (r);
    for (auto& r : routes) d << (r.used() ? "1" : "0");
    d << midiLines.joinIntoString (",");
    for (int g = 0; g < dsp::kNumGates; ++g) d << proc.gateNotes[(size_t) g].load();
    for (int c = 0; c < dsp::kNumCcLanes; ++c) d << proc.ccNumbers[(size_t) c].load();
    d << proc.learnGate.load() << proc.learnCc.load();
    if (d != shownDynamic)
    {
        shownDynamic = d;
        layoutRoutes();
        faceComp.repaint (headerArea);
        faceComp.repaint (damageArea);
        faceComp.repaint (bayArea);
        faceComp.repaint (helpArea);
        presetBox.repaint();
    }
    if (view.isVisible()) view.tick();
}

// ---- painting --------------------------------------------------------------------------------------------------------
void FaultEditor::paintFace (juce::Graphics& g)
{
    // The static layer, drawn once per pixel scale (window size x screen) so it stays sharp at every size.
    const float k = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (! cache.isValid() || ! juce::approximatelyEqual (k, cacheScale))
    {
        cacheScale = k;
        cache = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) kWidth * k), juce::roundToInt ((float) kHeight * k), true);
        juce::Graphics cg (cache);
        cg.addTransform (juce::AffineTransform::scale (k));
        drawStatic (cg);
    }
    g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / cacheScale));
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::translation (PX, PY));   // plate coordinates
    paintDynamic (g);
    paintBay (g);
    paintHelp (g);
}

void FaultEditor::drawStatic (juce::Graphics& g)
{
    using namespace lvrs;
    g.fillAll (colours::bg);
    {   // the rails, the plate and its edges
        static const juce::Image rl = image ("rail-left@2x.png"), rr = image ("rail-right@2x.png"), plate = image ("plate-graphite@2x.png");
        juce::Path l; l.addRoundedRectangle (10.0f, 10.0f, 18.0f, 800.0f, 4.0f, 4.0f, true, false, true, false);
        juce::Path r; r.addRoundedRectangle (1252.0f, 10.0f, 18.0f, 800.0f, 4.0f, 4.0f, false, true, false, true);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (l); drawImage (g, rl, { 10.0f, 10.0f, 18.0f, 800.0f }); }
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (r); drawImage (g, rr, { 1252.0f, 10.0f, 18.0f, 800.0f }); }
        drawImage (g, plate, { PX, PY, 1224.0f, 800.0f });
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRect (PX, PY, 1224.0f, 1.0f);
    }
    g.addTransform (juce::AffineTransform::translation (PX, PY));   // plate coordinates from here on

    // The wordmark (George's design): SPLINTER in three bands cut apart, the middle one shifted sideways.
    {
        const auto f = Type::barlow (20.0f, 600, 0.417f);
        const float top = 17.0f + (24.0f - f.getHeight()) * 0.5f;
        const float bands[3][3] = { { 0.0f, 10.5f, 0.0f }, { 11.5f, 14.2f, 3.0f }, { 15.2f, 24.0f, 0.0f } };
        for (auto& b : bands)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (juce::Rectangle<float> (0.0f, 17.0f + b[0], 240.0f, b[1] - b[0]).getSmallestIntegerContainer());
            engraved (g, "SPLINTER", 22.0f + b[2], top, 220.0f, f, juce::Justification::left, juce::Colour (0xffcfd2d6), kFinish);
        }
    }
    caption (g, "Preset", 204.0f, 33.5f);
    caption (g, "Mode", 450.0f, 33.5f);
    caption (g, "Clock", 654.0f, 33.5f);
    {   // the Aperture mark, sunk into graphite
        const auto t = juce::AffineTransform::scale (34.0f / 210.0f).translated (1166.0f, 20.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f)); g.fillPath (aperturePath(), t.translated (0.0f, -1.0f));
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillPath (aperturePath(), t.translated (0.0f, 1.0f));
        g.setColour (juce::Colour (0xff9a9ea5)); g.fillPath (aperturePath(), t);
    }
    // The buffer well, the Damage panel.
    well (g, { 24.0f, 64.0f, 796.0f, 316.0f });
    {
        const auto r = juce::Rectangle<float> (836.0f, 64.0f, 364.0f, 316.0f);
        g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (r.translated (0.0f, 1.0f).reduced (0.5f), 4.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        caption (g, "Damage", 852.0f, 84.5f);
        caption (g, "Corrupt type", 926.0f, 322.5f, 9.5f);
    }
    // The plates: one engraved panel split by seams.
    seamH (g, 24.0f, 396.0f, 1176.0f);
    seamV (g, 568.0f, 404.0f, 155.0f);
    seamV (g, 881.0f, 404.0f, 155.0f);
    caption (g, "Buffer", 28.0f, 417.5f);
    caption (g, "Break this bar", 594.0f, 417.5f);
    caption (g, "Length", 594.0f, 500.5f, 9.5f);
    caption (g, "Every", 594.0f, 532.5f, 9.5f);
    caption (g, "Dice", 898.0f, 417.5f);
    caption (g, "Stereo", 898.0f, 446.5f, 9.5f);
    caption (g, "Seed", 898.0f, 484.5f, 9.5f);
    caption (g, "Corrupt set", 898.0f, 522.5f, 9.5f);
    seamH (g, 24.0f, 576.0f, 1176.0f);
}

// Damage's text, the clock step (plate coordinates).
void FaultEditor::paintDynamic (juce::Graphics& g)
{
    textAt (g, stepText(), 878.0f, 32.0f, 60.0f, mono (13.0f), colours::muted);
    const char* names[] = { "Bend", "Break", "Corrupt" };
    const juce::Colour dots[] = { colours::bend, colours::brk, colours::corrupt };
    for (int i = 0; i < 3; ++i)
    {
        const float ky = 134.0f + 74.0f * (float) i;
        g.setColour (dots[i]);
        g.fillEllipse (925.5f, ky - 24.0f, 7.0f, 7.0f);
        const auto nf = font (14.0f);
        textAt (g, names[i], 940.0f, ky - 20.0f, 100.0f, nf, colours::text);
        textAt (g, damageValue (i), 940.0f + textWidth (nf, names[i]) + 8.0f, ky - 20.0f, 100.0f, font (12.5f), colours::keyText);
        // The meaning line: wrapped at 176 px, 16 px lines, two at most.
        const auto f = font (12.5f);
        juce::StringArray words; words.addTokens (damageLine (i), " ", "");
        juce::String line;
        float y = ky - 6.0f;
        int lines = 0;
        const auto flush = [&] { textAt (g, line, 926.0f, y + 8.0f, 200.0f, f, colours::meaning); y += 16.0f; line.clear(); ++lines; };
        for (const auto& w : words)
        {
            const auto next = line.isEmpty() ? w : line + " " + w;
            if (textWidth (f, next) > 176.0f && line.isNotEmpty() && lines < 1) flush(), line = w;
            else line = next;
        }
        if (line.isNotEmpty()) flush();
    }
}

void FaultEditor::paintBay (juce::Graphics& g)
{
    if (bay == 0)
    {
        well (g, { 24.0f, 636.0f, 220.0f, 110.0f });
        if (modSel < 4)
        {
            caption (g, "Shape", 264.0f, 646.5f, 9.5f);
            caption (g, "Polarity", 264.0f, 728.5f, 9.5f);
        }
        else
            caption (g, "Envelope follower", 264.0f, 646.5f, 9.5f);
        int used = 0;
        for (auto& r : routes) used += r.used() ? 1 : 0;
        caption (g, "Routes" + kDot + juce::String (used) + " of " + juce::String (dsp::kNumRoutes), 690.0f, 647.0f);
        // The arrows between source and destination, for the rows showing.
        for (auto& r : routes)
            if (r.source->isVisible())
            {
                const float cy = 662.0f + (float) r.source->getY() + 9.0f;
                juce::Path a; a.startNewSubPath (0, 5); a.lineTo (14, 5); a.startNewSubPath (10, 1); a.lineTo (14, 5); a.lineTo (10, 9);
                g.setColour (colours::caption);
                g.strokePath (a, juce::PathStrokeType (1.3f), juce::AffineTransform::translation (756.0f, cy - 6.0f));
            }
    }
    else if (bay == 1)
    {
        caption (g, "Gate notes (click, then play a note)", 24.0f, 646.5f, 9.5f);
        caption (g, "Gates", 528.0f, 732.0f, 9.5f);
        caption (g, "CC lanes (click, then move a controller)", 588.0f, 646.5f, 9.5f);
        caption (g, "MIDI in", 1064.0f, 646.5f, 9.5f);
        for (int i = 0; i < midiLines.size(); ++i)
            textAt (g, midiLines[i], 1064.0f, 666.0f + 16.0f * (float) i, 136.0f, mono (11.5f), colours::muted);
    }
    else
    {
        caption (g, "Freeze button", 24.0f, 646.5f, 9.5f);
        caption (g, "Attenuators", 264.0f, 646.5f, 9.5f);
        caption (g, "Corrupt gate", 560.0f, 646.5f, 9.5f);
        caption (g, "Output", 760.0f, 646.5f, 9.5f);
    }
}

void FaultEditor::paintHelp (juce::Graphics& g)
{
    // The control under the mouse: its name in ochre, then what it does. Then the clock and step.
    const auto r = helpArea.toFloat().translated (-PX, -PY);
    display (g, r);   // the help line's window: drawn live (a 9-slice drawn into the cached static layer came out blank)
    const auto f = mono (12.5f);
    if (helpText.isNotEmpty())
    {
        const auto name = helpText.upToFirstOccurrenceOf (": ", false, false);
        auto rest = helpText.fromFirstOccurrenceOf (": ", false, false);
        rest = rest.substring (0, 1).toUpperCase() + rest.substring (1);
        float x = r.getX() + 12.0f;
        textAt (g, name, x, r.getCentreY(), 200.0f, f, colours::ochre);
        x += textWidth (f, name) + 15.0f;
        textAt (g, rest, x, r.getCentreY(), r.getRight() - 240.0f - x, f, colours::muted);
    }
    const auto c = clockLine();
    const float right = (float) sizeButton.getX() - PX - 21.0f;
    textAt (g, c, right - textWidth (f, c) - 2.0f, r.getCentreY(), textWidth (f, c) + 4.0f, f, colours::muted, juce::Justification::right);
}
} // namespace fault
