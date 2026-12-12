#pragma once
// Splinter's controls in the Graphite look (B11, design/splinter_build.py). Each binds one parameter through a JUCE
// attachment and carries its Spotlight tag. Adapted from Scatter's Knob / Toggle / Chooser (the same family) and
// Splinter's first knob (the modulation ring, the drop target).
//
//   Knob        the Lever image knob (56 / 44 / 36 px), its name and value under it, the modulation ring
//   LampKey     a key with a lamp for a bool parameter (On, Freeze, Note->speed, Output clip ...)
//   PushKey     a momentary key (Reset, Break this bar) or a plain action key (Restore defaults)
//   Segments    equal segments in a sunk track (Mode, Clock, Stereo, Polarity, the bay's tabs ...)
//   KeyRow      a choice as separate keys (Corrupt type)
//   MenuField   a choice as a display window with a chevron, opening a menu (Length, Every)
//   MenuText    a choice as plain text that opens a menu (a route's source and destination)
//   SeedField   the Seed number in a display window: drag or wheel to change, double-click for 0
//   ShapeKeys   the six modulator shapes as keys with drawn icons
//   DepthBar    a route's depth: a centred bar to drag, its value at the right
//   TextTabs    tabs as words with an ochre underline (Mod 1-4, Env)
//   ScopeView   a rolling trace of a modulation source, the newest value as a dot

#include "ui/Spotlight.h"
#include "ui/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace fault::ui
{
inline juce::RangedAudioParameter& param (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    return *p;
}

// One Graphite look for every knob's dial (image body + pointer, hover and drag rings), menus and tooltips.
inline lvrs::LeverLook& knobLook()
{
    static lvrs::LeverLook look { kFinish };
    return look;
}

// ---- Knob ------------------------------------------------------------------------------------------------------------
class Knob final : public juce::Component, public juce::DragAndDropTarget
{
public:
    // The component's top is the top of the body image; it is `width` wide, centred on the knob. Under the body: the
    // name and the value (positions measured from George's design: the name's line centred 44.5 / 39 / 35 px below
    // the knob's centre, the value 16 px under it). showText (false): the dial alone (Damage draws its own text).
    Knob (juce::RangedAudioParameter& p, juce::String name, int knobPx, int width, bool showText = true)
        : title (std::move (name)), px (knobPx), boxW (width), texts (showText)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (kArcStart, kArcEnd, true);
        slider.getProperties().set (lvrs::LeverLook::kKnob, px);
        slider.setRepaintsOnMouseActivity (true);
        slider.setLookAndFeel (&knobLook());
        slider.setPopupMenuEnabled (false);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart = [this] { repaint(); };
        slider.onDragEnd = [this] { repaint(); };
        slider.setTitle (title);
        setTitle (title);
        addAndMakeVisible (slider);
        attachTo (p);
    }
    ~Knob() override { slider.setLookAndFeel (nullptr); }

    // Rebinds the dial (the Rate knob turns Sync while a modulator is synced).
    void attachTo (juce::RangedAudioParameter& p)
    {
        if (param == &p) return;
        attachment.reset();
        param = &p;
        lvrs::Spotlight::tag (*this, p.getParameterID());
        attachment = std::make_unique<juce::SliderParameterAttachment> (p, slider);
        slider.setDoubleClickReturnValue (true, (double) p.convertFrom0to1 (p.getDefaultValue()));
        repaint();
    }
    juce::RangedAudioParameter& parameter() const { return *param; }
    juce::String paramID() const { return param->getParameterID(); }
    const juce::String& name() const { return title; }
    int knobSize() const { return px; }
    int bodyPx() const { return (int) lvrs::LeverLook::bodySize (px); }
    float labelOffset() const { return px >= 56 ? 44.5f : px == 44 ? 38.0f : 34.5f; }
    int boxHeight() const { return texts ? bodyPx() / 2 + (int) std::ceil (labelOffset()) + 26 : bodyPx(); }
    // Centred on (cx, cy), in the parent's coordinates.
    void place (float cx, float cy)
    {
        const int b = bodyPx();
        setBounds (juce::roundToInt (cx) - boxW / 2, juce::roundToInt (cy) - b / 2, boxW, boxHeight());
    }

    std::function<juce::String()> valueText;              // default: the parameter's own text
    std::function<float()> modulated;                      // 0..1 position after modulation (nullptr = none)
    std::function<void (int source, int dest)> onAssign;   // a source chip was dropped here
    std::function<void()> onValueClick;                    // a click on the value line (the Rate knob's sync menu)
    int destination = 0;                                   // > 0: a modulation destination (ModDest)

    juce::String text() const { return valueText ? valueText() : param->getCurrentValueAsText(); }
    void setLit (bool b) { if (b != lit) { lit = b; repaint(); } }
    void refresh()
    {
        const float m = modulated ? modulated() : -1.0f;
        const auto t = text();
        if (std::abs (m - shownMod) > 0.002f || t != shownText) { shownMod = m; shownText = t; repaint(); }
    }

    void resized() override
    {
        const int b = bodyPx();
        slider.setBounds ((getWidth() - b) / 2, 0, b, b);
    }
    juce::Rectangle<int> valueArea() const
    {
        const float cy = (float) bodyPx() * 0.5f + labelOffset() + 16.0f;
        return juce::Rectangle<float> (0.0f, cy - 9.0f, (float) getWidth(), 18.0f).toNearestInt();
    }

    void paint (juce::Graphics& g) override
    {
        if (! texts) return;
        const float cy = (float) bodyPx() * 0.5f + labelOffset() - (bodyPx() % 2 == 1 ? 0.5f : 0.0f);
        label (g, title, 0.0f, cy, (float) getWidth());
        const auto c = (lit || slider.isMouseButtonDown()) ? colours::ochre : colours::text;
        textAt (g, text(), 0.0f, cy + 16.0f, (float) getWidth(), mono (12.5f), c, juce::Justification::centred);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        const auto b = slider.getBounds().toFloat();
        const auto c = b.getCentre();
        const float r = lvrs::LeverLook::ringRadius (px) + 3.0f;
        const float own = param->getValue();
        if (modulated && shownMod >= 0.0f && std::abs (shownMod - own) > 0.004f)
        {   // where modulation has taken it: a thin arc from the knob's own position, a dot at the end
            const float a = kArcStart + own * (kArcEnd - kArcStart), m = kArcStart + shownMod * (kArcEnd - kArcStart);
            juce::Path ring;
            ring.addCentredArc (c.x, c.y, r, r, 0.0f, std::min (a, m), std::max (a, m), true);
            g.setColour (colours::mod.withAlpha (0.8f));
            g.strokePath (ring, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.fillEllipse (c.x + std::sin (m) * r - 2.0f, c.y - std::cos (m) * r - 2.0f, 4.0f, 4.0f);
        }
        if (dropHover)
        {
            g.setColour (colours::ochre.withAlpha (0.8f));
            g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (c), 1.5f);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onValueClick && valueArea().contains (e.getPosition())) onValueClick();
    }

    bool isInterestedInDragSource (const SourceDetails& d) override { return destination > 0 && d.description.toString().startsWith ("src:"); }
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        dropHover = false;
        repaint();
        if (onAssign) onAssign (d.description.toString().fromFirstOccurrenceOf ("src:", false, false).getIntValue(), destination);
    }

    juce::Slider slider;

private:
    juce::RangedAudioParameter* param = nullptr;
    juce::String title;
    int px, boxW;
    bool texts, lit = false, dropHover = false;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    float shownMod = -1.0f;
    juce::String shownText;
};

// ---- keys ------------------------------------------------------------------------------------------------------------
// A key's face: its text left at textX (or centred when textX < 0), a lamp at lampX (none when lampX < 0).
struct KeyFace
{
    juce::String text;
    float fontSize = 12.5f, lampX = -1.0f, textX = -1.0f;
    void draw (juce::Graphics& g, juce::Rectangle<float> r, bool pressed, bool over, bool lampOn, juce::Colour textCol) const
    {
        key (g, r, pressed, over && ! pressed, false);
        if (lampX >= 0.0f) lamp (g, r.getX() + lampX, r.getCentreY(), lampOn);
        g.setColour (textCol);
        g.setFont (font (fontSize));
        if (textX >= 0.0f) g.drawText (text, r.withTrimmedLeft (textX), juce::Justification::centredLeft, false);
        else g.drawText (text, r, juce::Justification::centred, false);
    }
};

class LampKey final : public juce::Component
{
public:
    LampKey (juce::RangedAudioParameter& p, KeyFace f) : face (std::move (f)) { attach (p); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void attach (juce::RangedAudioParameter& p)
    {
        if (param == &p) return;
        param = &p;
        lvrs::Spotlight::tag (*this, p.getParameterID());
        attachment = std::make_unique<juce::ParameterAttachment> (p, [this] (float v) { on = v >= 0.5f; repaint(); });
        attachment->sendInitialUpdate();
        setTitle (p.getName (40));
    }
    juce::String paramID() const { return param->getParameterID(); }
    void setText (const juce::String& t, float lampX, float textX)
    {
        if (t == face.text && lampX == face.lampX && textX == face.textX) return;
        face.text = t; face.lampX = lampX; face.textX = textX; repaint();
    }
    std::function<bool()> lampState;   // default: the parameter
    bool isOn() const { return on; }
    void refresh() { if (lampState && lampState() != shownLamp) repaint(); }
    void paint (juce::Graphics& g) override
    {
        shownLamp = lampState ? lampState() : on;
        face.draw (g, getLocalBounds().toFloat(), false, isMouseOver(), shownLamp, colours::keyText);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { attachment->setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

private:
    KeyFace face;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool on = false, shownLamp = false;
};

// A momentary key: down / up go to onPress (true, false). lampState lights its lamp.
class PushKey final : public juce::Component
{
public:
    explicit PushKey (KeyFace f) : face (std::move (f)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void (bool down)> onPress;
    std::function<bool()> lampState;
    std::function<juce::String()> rightText;   // a value at the key's right (a gate's note, a lane's CC number); ochre while lit
    bool enabledLook = true;
    void refresh() { if ((lampState && lampState() != shownLamp) || (rightText && rightText() != shownRight)) repaint(); }
    void paint (juce::Graphics& g) override
    {
        shownLamp = lampState && lampState();
        face.draw (g, getLocalBounds().toFloat(), down, isMouseOver(), shownLamp, enabledLook ? colours::keyText : colours::keyDim);
        if (rightText)
        {
            shownRight = rightText();
            textAt (g, shownRight, 0.0f, (float) getHeight() * 0.5f, (float) getWidth() - 10.0f, mono (12.0f), shownLamp ? colours::ochre : colours::text, juce::Justification::right);
        }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); if (onPress) onPress (true); }
    void mouseUp (const juce::MouseEvent&) override { down = false; repaint(); if (onPress) onPress (false); }

private:
    KeyFace face;
    bool down = false, shownLamp = false;
    juce::String shownRight;
};

// ---- choices ---------------------------------------------------------------------------------------------------------
// The common part: a choice parameter (or, without one, get / set callbacks for editor state like the bay's tab).
class ChoiceControl : public juce::Component
{
public:
    explicit ChoiceControl (juce::RangedAudioParameter* p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        if (p != nullptr) attach (*p);
    }
    void attach (juce::RangedAudioParameter& p)
    {
        if (param == &p) return;
        param = &p;
        lvrs::Spotlight::tag (*this, p.getParameterID());
        attachment = std::make_unique<juce::ParameterAttachment> (p, [this] (float v) { chosen = juce::roundToInt (v); repaint(); });
        attachment->sendInitialUpdate();
        setTitle (p.getName (40));
    }
    juce::String paramID() const { return param != nullptr ? param->getParameterID() : juce::String(); }
    int selected() const { return chosen; }
    void choose (int i)
    {
        if (attachment != nullptr) { if (i != chosen) attachment->setValueAsCompleteGesture ((float) i); }
        else { chosen = i; repaint(); if (onPick) onPick (i); }
    }
    void setSelected (int i) { if (i != chosen) { chosen = i; repaint(); } }   // without a parameter
    std::function<void (int)> onPick;
    juce::StringArray items;   // the names shown (default: the parameter's choices)

protected:
    juce::StringArray names() const { return items.isEmpty() && param != nullptr ? param->getAllValueStrings() : items; }
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int chosen = 0;
};

class Segments final : public ChoiceControl
{
public:
    explicit Segments (juce::RangedAudioParameter* p, float fontSize = 12.5f) : ChoiceControl (p), size (fontSize) {}
    juce::Rectangle<float> segmentRect (int i) const
    {
        const auto a = getLocalBounds().toFloat().reduced (2.0f);
        const int n = std::max (1, names().size());
        const float w = (a.getWidth() - 2.0f * (float) (n - 1)) / (float) n;
        return { a.getX() + (float) i * (w + 2.0f), a.getY(), w, a.getHeight() };
    }
    void paint (juce::Graphics& g) override
    {
        track (g, getLocalBounds().toFloat());
        const auto n = names();
        g.setFont (font (size));
        for (int i = 0; i < n.size(); ++i)
        {
            const auto s = segmentRect (i);
            if (i == chosen) segment (g, s);
            g.setColour (i == chosen ? colours::text : colours::dim);
            g.drawText (n[i], s, juce::Justification::centred, false);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < names().size(); ++i)
            if (segmentRect (i).contains (e.position)) choose (i);
    }

private:
    float size;
};

// A choice as separate keys (w wide, gap apart): the chosen one pressed dark with ochre text.
class KeyRow final : public ChoiceControl
{
public:
    KeyRow (juce::RangedAudioParameter& p, float keyW, float gapW, float fontSize = 12.0f) : ChoiceControl (&p), w (keyW), gap (gapW), size (fontSize) {}
    juce::Rectangle<float> keyRect (int i) const { return { (float) i * (w + gap), 0.0f, w, (float) getHeight() }; }
    void paint (juce::Graphics& g) override
    {
        const auto n = names();
        for (int i = 0; i < n.size(); ++i)
            KeyFace { n[i], size }.draw (g, keyRect (i), i == chosen, over == i, false, keyText (i == chosen));
    }
    void mouseMove (const juce::MouseEvent& e) override { const int o = hit (e.position); if (o != over) { over = o; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { if (const int i = hit (e.position); i >= 0) choose (i); }

private:
    int hit (juce::Point<float> p) const { for (int i = 0; i < names().size(); ++i) if (keyRect (i).contains (p)) return i; return -1; }
    float w, gap, size;
    int over = -1;
};

// A choice in a display window with a chevron; a click opens the menu. shownText overrides the text in the window.
class MenuField final : public ChoiceControl
{
public:
    explicit MenuField (juce::RangedAudioParameter& p, float fontSize = 13.0f, float pad = 10.0f) : ChoiceControl (&p), size (fontSize), padX (pad) {}
    std::function<juce::String (int)> shownText;
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        display (g, r);
        const auto n = names();
        const auto t = shownText ? shownText (chosen) : n[chosen];
        textAt (g, t, r.getX() + padX, r.getCentreY(), r.getWidth() - padX - 24.0f, mono (size), colours::text);
        chevron (g, r);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        const auto n = names();
        for (int i = 0; i < n.size(); ++i) m.addItem (n[i], true, i == chosen, [this, i] { choose (i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()).withStandardItemHeight (22));
    }

private:
    float size, padX;
};

// A choice as plain text (a route's source or destination); a click opens the menu.
class MenuText final : public ChoiceControl
{
public:
    MenuText (juce::RangedAudioParameter& p, juce::Font f) : ChoiceControl (&p), fnt (f) {}
    void paint (juce::Graphics& g) override
    {
        const auto n = names();
        textAt (g, n[chosen], 0.0f, (float) getHeight() * 0.5f, (float) getWidth(), fnt, chosen == 0 ? colours::faint : (isMouseOver() ? colours::text : colours::label));
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        const auto n = names();
        for (int i = 0; i < n.size(); ++i) m.addItem (n[i], true, i == chosen, [this, i] { choose (i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (90).withStandardItemHeight (22));
    }

private:
    juce::Font fnt;
};

// ---- Seed ------------------------------------------------------------------------------------------------------------
class SeedField final : public juce::Component
{
public:
    explicit SeedField (juce::RangedAudioParameter& p)
        : param (p), attachment (p, [this] (float v) { value = juce::roundToInt (v); repaint(); })
    {
        lvrs::Spotlight::tag (*this, p.getParameterID());
        attachment.sendInitialUpdate();
        setTitle ("Seed");
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    int seed() const { return value; }
    // "0  new each run" (George's wording, B14), else the number.
    static juce::String words (int v) { return v == 0 ? juce::String ("new each run") : juce::String(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        display (g, r);
        const auto num = juce::String (value);
        textAt (g, num, r.getX() + 8.0f, r.getCentreY(), 80.0f, mono (13.0f), colours::text);
        if (value == 0)
            textAt (g, words (0), r.getX() + 8.0f + textWidth (mono (13.0f), num) + 9.0f, r.getCentreY(), 100.0f, font (12.0f), colours::dim);
    }
    void mouseDown (const juce::MouseEvent&) override { start = value; attachment.beginGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int v = juce::jlimit ((int) param.getNormalisableRange().start, (int) param.getNormalisableRange().end, start - e.getDistanceFromDragStartY() / 4);
        if (v != value) attachment.setValueAsPartOfGesture ((float) v);
    }
    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (0.0f); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (d != 0) attachment.setValueAsCompleteGesture ((float) juce::jlimit ((int) param.getNormalisableRange().start, (int) param.getNormalisableRange().end, value + d));
    }

private:
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    int value = 0, start = 0;
};

// ---- the modulator's shape keys -------------------------------------------------------------------------------------
class ShapeKeys final : public ChoiceControl
{
public:
    explicit ShapeKeys (juce::RangedAudioParameter& p) : ChoiceControl (&p) {}
    static constexpr float kW = 47.0f, kH = 26.0f, kGapX = 4.0f, kGapY = 3.0f;
    juce::Rectangle<float> keyRect (int i) const { return { (float) (i % 3) * (kW + kGapX), (float) (i / 3) * (kH + kGapY), kW, kH }; }
    // The six shapes in the parameter's order: sine, triangle, saw, square, S&H, smooth random (24 x 17 box).
    static juce::Path icon (int i)
    {
        juce::Path p;
        switch (i)
        {
            case 0: p.startNewSubPath (3, 9); p.cubicTo (6, 1, 9, 1, 12, 9); p.cubicTo (15, 17, 18, 17, 21, 9); break;
            case 1: p.startNewSubPath (3, 13); p.lineTo (8, 4); p.lineTo (12, 12); p.lineTo (16, 4); p.lineTo (21, 13); break;
            case 2: p.startNewSubPath (3, 13); p.lineTo (12, 4); p.lineTo (12, 13); p.lineTo (21, 4); break;
            case 3: p.startNewSubPath (3, 13); p.lineTo (3, 4); p.lineTo (12, 4); p.lineTo (12, 13); p.lineTo (21, 13); p.lineTo (21, 4); break;
            case 4: p.startNewSubPath (2, 12); p.lineTo (6, 12); p.lineTo (6, 6); p.lineTo (10, 6); p.lineTo (10, 12); p.lineTo (14, 12);
                    p.lineTo (14, 4); p.lineTo (18, 4); p.lineTo (18, 10); p.lineTo (22, 10); break;
            default: p.startNewSubPath (3, 10); p.cubicTo (6, 4, 9, 4, 12, 8); p.cubicTo (15, 12, 18, 6, 21, 8); break;
        }
        return p;
    }
    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < 6; ++i)
        {
            const auto r = keyRect (i);
            key (g, r, i == chosen, over == i && i != chosen);
            g.setColour (i == chosen ? colours::ochre : colours::label);
            g.strokePath (icon (i), juce::PathStrokeType (1.5f), juce::AffineTransform::translation (r.getCentreX() - 12.0f, r.getCentreY() - 7.0f));
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int o = hit (e.position); if (o != over) { over = o; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { if (const int i = hit (e.position); i >= 0) choose (i); }

private:
    int hit (juce::Point<float> p) const { for (int i = 0; i < 6; ++i) if (keyRect (i).contains (p)) return i; return -1; }
    int over = -1;
};

// ---- a route's depth ---------------------------------------------------------------------------------------------------
// The track (trackW wide, from x 0), a bar from its centre to the depth, the centre mark; the value right-aligned at
// the component's right edge. Drag across the track; double-click for 0.
class DepthBar final : public juce::Component
{
public:
    DepthBar (juce::RangedAudioParameter& p, float trackWidth)
        : param (p), trackW (trackWidth), attachment (p, [this] (float v) { depth = v; repaint(); })
    {
        lvrs::Spotlight::tag (*this, p.getParameterID());
        attachment.sendInitialUpdate();
        setTitle (p.getName (40));
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    }
    juce::String paramID() const { return param.getParameterID(); }
    static juce::String valueText (float d)
    {
        const int v = juce::roundToInt (d);
        return (v > 0 ? "+" : v < 0 ? kMinus : juce::String()) + juce::String (std::abs (v)) + "%";
    }
    void paint (juce::Graphics& g) override
    {
        const float cy = (float) getHeight() * 0.5f, cx = trackW * 0.5f, k = trackW / 200.0f;
        const auto t = juce::Rectangle<float> (0.0f, cy - 3.0f, trackW, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (t.translated (0.0f, 1.0f), 3.0f);
        g.setColour (juce::Colour (0xff111214)); g.fillRoundedRectangle (t, 3.0f);
        lvrs::insetShadow (g, t, 3.0f, juce::Colours::black.withAlpha (0.8f), 2, { 0, 1 });
        if (std::abs (depth) >= 0.5f)
        {
            g.setColour (colours::mod);
            g.fillRoundedRectangle (depth >= 0.0f ? cx : cx + depth * k, cy - 3.0f, std::abs (depth) * k, 6.0f, 3.0f);
        }
        g.setColour (juce::Colour (0xff55585e)); g.fillRect (cx - 0.5f, cy - 5.0f, 1.0f, 10.0f);
        textAt (g, valueText (depth), trackW, cy, (float) getWidth() - trackW, mono (12.5f), colours::label, juce::Justification::right);
    }
    void mouseDown (const juce::MouseEvent& e) override { attachment.beginGesture(); mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float d = juce::jlimit (-100.0f, 100.0f, (e.position.x - trackW * 0.5f) / (trackW / 200.0f));
        attachment.setValueAsPartOfGesture (std::round (d));
    }
    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (0.0f); }

private:
    juce::RangedAudioParameter& param;
    float trackW;
    juce::ParameterAttachment attachment;
    float depth = 0.0f;
};

// ---- tabs as words ---------------------------------------------------------------------------------------------------
class TextTabs final : public juce::Component
{
public:
    juce::StringArray names;
    std::vector<float> xs;   // each word's left edge
    int chosen = 0;
    std::function<void (int)> onPick;
    void paint (juce::Graphics& g) override
    {
        const auto f = font (13.0f);
        for (int i = 0; i < names.size(); ++i)
        {
            const float w = textWidth (f, names[i]);
            textAt (g, names[i], xs[(size_t) i], 9.5f, w + 4.0f, f, i == chosen ? colours::ochre : colours::keyText);
            if (i == chosen) { g.setColour (colours::ochre); g.fillRect (xs[(size_t) i], 18.0f, w, 2.0f); }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto f = font (13.0f);
        for (int i = 0; i < names.size(); ++i)
            if (e.position.x >= xs[(size_t) i] - 6.0f && e.position.x <= xs[(size_t) i] + textWidth (f, names[i]) + 6.0f)
            {
                chosen = i;
                repaint();
                if (onPick) onPick (i);
            }
    }
};

// ---- a source's rolling trace ---------------------------------------------------------------------------------------
class ScopeView final : public juce::Component
{
public:
    void push (float v, bool bipolarRange)
    {
        hist[(size_t) pos] = v;
        pos = (pos + 1) % (int) hist.size();
        bipolar = bipolarRange;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float lo = bipolar ? -1.0f : 0.0f, x0 = 12.0f, x1 = r.getWidth() - 19.0f, top = 19.0f, bot = r.getHeight() - 20.0f;
        const auto y = [&] (float v) { return bot - (std::clamp (v, lo, 1.0f) - lo) / (1.0f - lo) * (bot - top); };
        g.setColour (colours::line);
        g.fillRect (0.0f, std::round (y (bipolar ? 0.0f : 0.5f)), r.getWidth(), 1.0f);
        juce::Path path;
        const int n = (int) hist.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = x0 + (x1 - x0) * (float) i / (float) (n - 1);
            const float v = hist[(size_t) ((pos + i) % n)];
            if (i == 0) path.startNewSubPath (x, y (v)); else path.lineTo (x, y (v));
        }
        g.setColour (colours::label);
        g.strokePath (path, juce::PathStrokeType (1.4f));
        const float last = hist[(size_t) ((pos + n - 1) % n)];
        g.setColour (colours::ochre);
        g.fillEllipse (x1 - 3.5f, y (last) - 3.5f, 7.0f, 7.0f);
    }

private:
    std::array<float, 150> hist {};
    int pos = 0;
    bool bipolar = true;
};
} // namespace fault::ui
