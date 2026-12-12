#pragma once
// Splinter's look: the Lever family in Graphite (wiki/decisions.md B11-B19, wiki/redesign-brief.md,
// design/splinter_build.py). The shared parts (fonts, palette, knob images, engraving) come from
// third_party/lever-design/LeverLook.h; this file holds Splinter's drawing helpers, each ported from the design's CSS
// (key, seg, display, well ...), as Scatter's Theme.h does. The colour names of the first UI are kept so the buffer
// view's drawing reads the same; their values are now Graphite's.

#include "LeverLook.h"   // third_party/lever-design (a git submodule)

#include <juce_gui_basics/juce_gui_basics.h>

namespace fault::ui
{
inline constexpr auto kFinish = lvrs::Finish::Graphite;

namespace colours
{
inline const juce::Colour bg { 0xff121213 },              // round the plate
    panel { 0xff0d0e10 },                                  // the wells
    raised { 0xff1d1e21 }, line { 0xff2a2c30 },
    text { 0xffe4e6ea },                                   // values, selected text
    label { 0xffb4b8be },                                  // control names
    caption { 0xff8e939a },                                // group captions
    muted { 0xffa3a6ab },                                  // help line, clock step
    meaning { 0xff9a9ea5 },                                // Damage's meaning lines
    dim { 0xff7d828a }, faint { 0xff5e6268 },
    keyText { 0xffc9ccd1 }, keyDim { 0xff6f747b },
    ochre { 0xffd39a3f },                                  // state only: selection, lamps, Freeze (B15)
    bend { 0xff9d8fe0 }, brk { 0xff84c7a8 }, corrupt { 0xffe4e6ea },   // data colours (B15)
    buffer { 0xffb9bcc1 },                                 // the waveform
    mod { 0xffa9acb0 },                                    // modulation: route bars, the knob's modulation ring
    freeze { 0xffd39a3f }, reverse { 0xffe4e6ea };         // the playhead is white either way; its shape gives direction
} // namespace colours

// Text with non-ASCII characters (the middle dot, the arrow) from a UTF-8 literal.
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
inline const juce::String kMinus = juce::String::fromUTF8 ("\xe2\x88\x92"), kDot = juce::String::fromUTF8 (" \xc2\xb7 ");

// Barlow 500 (600 bold), Plex Mono 400 (500 medium), Barlow Condensed 600 spaced capitals.
inline juce::Font font (float size, bool bold = false, float kerning = 0.0f) { return lvrs::Type::barlow (size, bold ? 600 : 500, kerning); }
inline juce::Font mono (float size, bool medium = false) { return lvrs::Type::mono (size, medium ? 500 : 400); }
inline juce::Font capFont (float size = 10.5f) { return lvrs::Type::condensed (size, 600, 0.16f); }
inline float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

// Text whose line box is centred on cy (the design's divs: height 18, line-height 18).
inline void textAt (juce::Graphics& g, const juce::String& s, float x, float cy, float w, const juce::Font& f, juce::Colour c,
                    juce::Justification j = juce::Justification::left)
{
    g.setColour (c);
    lvrs::text (g, s, x, cy - f.getHeight() * 0.5f, w, f, j);
}

// An engraved group caption (spaced capitals), its line centred on cy.
inline void caption (juce::Graphics& g, const juce::String& s, float x, float cy, float size = 10.5f, juce::Colour c = colours::caption)
{
    const auto f = capFont (size);
    lvrs::engraved (g, s.toUpperCase(), x, cy - f.getHeight() * 0.5f - 1.0f, 400.0f, f, juce::Justification::left, c, kFinish);   // -1: as the design
}

// A control name, engraved (Barlow 500).
inline void label (juce::Graphics& g, const juce::String& s, float x, float cy, float w, float size = 13.0f,
                   juce::Justification j = juce::Justification::centred, juce::Colour c = colours::label)
{
    const auto f = font (size);
    lvrs::engraved (g, s, x, cy - f.getHeight() * 0.5f, w, f, j, c, kFinish);
}

// The first UI's caption call, kept for the buffer view: spaced capitals in r.
inline void drawCaption (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, juce::Colour c = colours::caption,
                         juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (capFont (10.5f));
    g.drawText (s.toUpperCase(), r, j, false);
}

// ---- surfaces (ported from splinter_build.py, as Scatter's) ---------------------------------------------------------
// A raised key; on = pressed dark (the selected one).
inline void key (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool over = false, bool down = false)
{
    juce::Path shape; shape.addRoundedRectangle (r, 3.0f);
    if (on || down)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff151618), 0, r.getY(), juce::Colour (0xff1d1e21), 0, r.getBottom(), false));
        g.fillPath (shape);
        lvrs::insetShadow (g, r, 3.0f, juce::Colours::black.withAlpha (0.85f), 3, { 0, 1 });
        return;
    }
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 2, { 0, 1 }).drawForPath (g, shape);
    g.setGradientFill (juce::ColourGradient (over ? juce::Colour (0xff45464b) : juce::Colour (0xff3d3e43), 0, r.getY(),
                                             over ? juce::Colour (0xff323338) : juce::Colour (0xff2c2d31), 0, r.getBottom(), false));
    g.fillPath (shape);
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (shape);
    g.setColour (juce::Colours::white.withAlpha (0.13f)); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f);
    if (over) { g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f); }
}
inline juce::Colour keyText (bool on, bool enabled = true) { return on ? colours::ochre : enabled ? colours::keyText : colours::keyDim; }

// The sunk track a segmented switch sits in, and its raised selected segment.
inline void track (juce::Graphics& g, juce::Rectangle<float> r)
{
    lvrs::recess (g, r, 4.0f, juce::Colour (0xff141517), juce::Colour (0xff141517), juce::Colours::black.withAlpha (0.8f), 3, 1, 0.07f);
}
inline void segment (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Path shape; shape.addRoundedRectangle (r, 2.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 2, { 0, 1 }).drawForPath (g, shape);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45464b), 0, r.getY(), juce::Colour (0xff34353a), 0, r.getBottom(), false));
    g.fillPath (shape);
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (shape);
    g.setColour (juce::Colours::white.withAlpha (0.14f)); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
}

// A dark well (the buffer, the scope) and a display window (preset, menus, seed, help line).
inline void well (juce::Graphics& g, juce::Rectangle<float> r)
{
    lvrs::recess (g, r, 4.0f, juce::Colour (0xff131416), juce::Colour (0xff0d0e10), juce::Colours::black.withAlpha (0.9f), 10, 3, 0.07f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
}
inline void display (juce::Graphics& g, juce::Rectangle<float> r)
{
    lvrs::recess (g, r, 3.0f, juce::Colour (0xff0f1012), juce::Colour (0xff16171a), juce::Colours::black.withAlpha (0.9f), 4, 2, 0.07f);
}
// The chevron at a display's right edge (a menu).
inline void chevron (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Path p; p.startNewSubPath (0.9f, 1.0f); p.lineTo (4.5f, 5.0f); p.lineTo (8.1f, 1.0f);
    g.setColour (juce::Colour (0xff7c7f85));
    g.strokePath (p, juce::PathStrokeType (1.4f), juce::AffineTransform::translation (r.getRight() - 20.0f, r.getCentreY() - 3.0f));
}

// A lamp: lit ochre with a glow, or a dark socket.
inline void lamp (juce::Graphics& g, float cx, float cy, bool on)
{
    const auto r = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ cx, cy });
    if (on)
    {
        juce::Path p; p.addEllipse (r);
        lvrs::glow (g, p, colours::ochre.withAlpha (0.8f), 6);
        g.setColour (colours::ochre); g.fillEllipse (r);
        return;
    }
    g.setColour (juce::Colour (0xff141517)); g.fillEllipse (r);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawEllipse (r.reduced (0.5f), 1.0f);
}

// A seam: a dark line and a faint light one beside it (vertical) or below it (horizontal).
inline void seamV (juce::Graphics& g, float x, float y, float h)
{
    g.setColour (juce::Colour (0xff151618)); g.fillRect (x, y, 1.0f, h);
    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRect (x + 1.0f, y, 1.0f, h);
}
inline void seamH (juce::Graphics& g, float x, float y, float w)
{
    g.setColour (juce::Colour (0xff151618)); g.fillRect (x, y, w, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRect (x, y + 1.0f, w, 1.0f);
}

// The knob arc: 270 degrees, JUCE angles (0 = 12 o'clock, clockwise).
inline constexpr float kArcStart = juce::MathConstants<float>::pi * 1.25f, kArcEnd = juce::MathConstants<float>::pi * 2.75f;
} // namespace fault::ui
