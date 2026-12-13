#include "ui/BufferView.h"

namespace fault::ui
{
void BufferView::tick()
{
    const auto& st = engine.status();
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double dt = lastMs > 0.0 ? std::clamp ((now - lastMs) * 0.001, 0.0, 0.2) : 1.0 / 60.0;
    lastMs = now;
    lcd.advance (dt);

    wStart = st.windowStart.load (std::memory_order_relaxed);
    wLen = st.windowLength.load (std::memory_order_relaxed);
    written = (double) st.written.load (std::memory_order_relaxed);
    frozen = st.frozen.load (std::memory_order_relaxed);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        prevHead[ch] = head[ch];
        head[ch] = st.head[ch].load (std::memory_order_relaxed);
        speed[ch] = st.headSpeed[ch].load (std::memory_order_relaxed);
        duty[ch] = st.duty[ch].load (std::memory_order_relaxed);
        pieces[ch] = std::max (1, st.pieces[ch].load (std::memory_order_relaxed));
        slice[ch] = st.sliceIndex[ch].load (std::memory_order_relaxed);
        const auto j = st.jumps[ch].load (std::memory_order_relaxed);
        if (j != jumps[ch]) { jumpFlash[ch] = 1.0f; jumpFrom[ch] = prevHead[ch]; jumpTo[ch] = head[ch]; }
        jumps[ch] = j;
        jumpFlash[ch] *= (float) std::exp (-dt / 0.35);
    }
    const auto t = engine.ticksWritten();
    if (t != ticks) tickFlash = 1.0f;
    ticks = t;
    tickFlash *= (float) std::exp (-dt / 0.09);
    const auto c = st.clips.load (std::memory_order_relaxed);
    if (c != clips) clipFlash = 1.0f;
    clips = c;
    clipFlash = std::max (0.0f, clipFlash - (float) dt * 2.0f);

    // The readout: a new reading replaces the shown one only after that has been up 250 ms (B2).
    if (pendingWords.isNotEmpty() && pendingWords != shownWords && now - shownAtMs >= 250.0)
    {
        shownWords = pendingWords;
        shownAtMs = now;
    }
    wordsLive = now - newestAtMs < std::max (600.0, fadeSeconds * 250.0);

    // The view grows at once with the window and shrinks slowly, so the older audio stays visible (as a
    // ghost) for a moment when Time shrinks.
    if (wLen >= viewLen || viewLen <= 0.0) viewLen = wLen;
    else viewLen += (wLen - viewLen) * (1.0 - std::exp (-dt / 0.9));
    repaint();
}

// The readout's words for one voice (B2; wording drafted in wiki/redesign-brief.md section 6).
juce::String BufferView::words (const dsp::TickEvent& t, int v)
{
    juce::StringArray w;
    const auto b = t.bendMask[(size_t) v], k = t.breakMask[(size_t) v];
    const float oct = t.octaves[(size_t) v];
    const auto octText = [oct] (int n) { return (oct < 0.0f ? kMinus : juce::String()) + juce::String (n) + " OCT"; };
    if (b & (1 << dsp::bendReverse)) w.add ("REVERSE");
    if (b & (1 << dsp::bendTwoOctaves)) w.add (octText (2));
    else if (b & (1 << dsp::bendOctave)) w.add (octText (1));
    if (b & (1 << dsp::bendSlew)) w.add (oct < 0.0f ? "SLEW DOWN" : "SLEW UP");
    if (b & (1 << dsp::bendTapeStop)) w.add ("TAPE STOP");
    const int n = std::max (1, t.pieces[(size_t) v]);
    if (k & (1 << dsp::breakHalve)) w.add ("HALVE");
    if (k & (1 << dsp::breakJump)) w.add ("JUMP " + juce::String (t.slice[(size_t) v] + 1) + "/" + juce::String (n));
    if (k & (1 << dsp::breakSubdivide)) w.add (u8 ("SUBDIVIDE \xc3\x97") + juce::String (std::max (1, n / std::max (1, t.repeats))));
    if (k & (1 << dsp::breakAudioRate)) w.add ("AUDIO RATE");
    if (k & (1 << dsp::breakSilence)) w.add ("SILENCE");
    return w.joinIntoString (kDot);
}

void BufferView::addTick (const dsp::TickEvent& t)
{
    newestSample = std::max (newestSample, t.sample);
    newestAtMs = juce::Time::getMillisecondCounterHiRes();
    const double sr = std::max (1.0, engine.sampleRate());
    // Stamps fade over about 4 bars: 16 ticks of the current clock, between 1 and 10 s (B19).
    fadeSeconds = std::clamp (16.0 * t.period / sr, 1.0, 10.0);
    if (micro) return;
    for (int v = 0; v < 2; ++v)
    {
        const int n = std::max (1, t.pieces[(size_t) v]);
        const int sl = std::clamp (t.slice[(size_t) v], 0, n - 1);
        if (t.bendMask[(size_t) v] != 0) stamps.push_back ({ v, sl, n, true, t.sample });
        if (t.breakMask[(size_t) v] != 0) stamps.push_back ({ v, sl, n, false, t.sample });
    }
    while (stamps.size() > kMaxStamps) stamps.erase (stamps.begin());
    auto w = words (t, 0);
    if (const auto r = words (t, 1); r != w && r.isNotEmpty()) w = w.isEmpty() ? r : w;   // L first; R when L said nothing
    if (w.isNotEmpty()) pendingWords = w;
}

void BufferView::drawTape (juce::Graphics& g, juce::Rectangle<float> r)
{
    // The whole recording as a loop (B5): the write head goes round, stopping on Freeze; the window as a bracket.
    g.setColour (juce::Colour (0xff17181b));
    g.fillRoundedRectangle (r, 3.0f);
    const auto cap = (double) std::max<int64_t> (1, engine.buffer().capacity());
    const auto& ov = engine.overview();
    const int64_t held0 = ov.oldest(), heldN = ov.count();
    const double base = written - std::fmod (written, cap);
    const float mid = r.getCentreY(), half = r.getHeight() * 0.42f;
    float b4[4];
    g.setColour (juce::Colour (0xff5a5d62));
    for (int x = 0; x < (int) r.getWidth(); ++x)
    {
        double s = base + cap * (double) x / r.getWidth();
        if (s > written) s -= cap;
        if (s < 0.0) continue;
        const double e = s + cap / r.getWidth();
        auto k0 = std::max ((int64_t) (s / dsp::Overview::kBucket), held0), k1 = std::min ((int64_t) (e / dsp::Overview::kBucket), heldN - 1);
        float a = 0.0f;
        for (int64_t k = k0; k <= k1; k += std::max<int64_t> (1, (k1 - k0) / 24))
        {
            ov.bucket (k, b4);
            a = std::max ({ a, std::abs (b4[0]), std::abs (b4[1]), std::abs (b4[2]), std::abs (b4[3]) });
        }
        if (a > 0.0f) g.fillRect (r.getX() + (float) x, mid - a * half, 1.0f, std::max (1.0f, 2.0f * a * half));
    }
    const auto xOf = [&] (double s) { return r.getX() + (float) (std::fmod (std::max (0.0, s), cap) / cap) * r.getWidth(); };
    if (wLen > 1.0)
    {   // the window: one bracket, or two when it wraps round the loop's end
        const float a = xOf (wStart), b = xOf (wStart + wLen);
        g.setColour (juce::Colour (0xff8e939a));
        if (b >= a) g.drawRoundedRectangle (juce::Rectangle<float> (a, r.getY(), std::max (3.0f, b - a), r.getHeight()).reduced (0.5f), 3.0f, 1.0f);
        else
        {
            g.drawRoundedRectangle (juce::Rectangle<float> (a, r.getY(), r.getRight() - a, r.getHeight()).reduced (0.5f), 3.0f, 1.0f);
            g.drawRoundedRectangle (juce::Rectangle<float> (r.getX(), r.getY(), b - r.getX(), r.getHeight()).reduced (0.5f), 3.0f, 1.0f);
        }
    }
    g.setColour (colours::ochre);
    g.fillRect (xOf (written) - 1.0f, r.getY(), 2.0f, r.getHeight());
}

void BufferView::paint (juce::Graphics& g)
{
    lcd.paint (g, getLocalBounds(), 4.0f, [this] (juce::Graphics& c) { paintContent (c); });
}

void BufferView::paintContent (juce::Graphics& g)
{
    // Graphite (B11): the editor draws the well; this draws inside it, at the design's places (well-relative px): the
    // caption at the top left, the readout slot at the top right with the tick lamp, the window from y 74 to 304.
    // Part 2 of the build adds the tape strip, the readout's words and the stamps (B1-B9).
    const auto inner = juce::Rectangle<float> (16.0f, 74.0f, 764.0f, 230.0f);
    if (wLen < 2.0)
    {
        g.setColour (colours::dim);
        g.setFont (font (13.0f));
        g.drawText ("Waiting for the first tick", inner, juce::Justification::centred);
    }
    else
    {
        drawLane (g, inner.withHeight (112.0f), 0);
        drawLane (g, inner.withTrimmedTop (117.0f), 1);
        g.setColour (juce::Colour (0xff26282c));
        g.fillRect (inner.getX(), inner.getY() + 114.0f, inner.getWidth(), 1.0f);
    }
    // Break this bar (B9): armed, a dashed mark waiting at the right edge; playing, a flash across the slice it hits.
    if (fill == 1)
    {
        const auto r = juce::Rectangle<float> (766.5f, 76.5f, 11.0f, 225.0f);
        juce::Path p, d; p.addRoundedRectangle (r, 3.0f);
        const float dash[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (d, p, dash, 2);
        g.setColour (colours::brk.withAlpha (0.8f));
        g.fillPath (d);
    }
    else if (fill == 2 && wLen > 1.0)
    {
        const float pulse = 0.12f + 0.10f * (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.02);
        const double len = wLen / std::max (1, pieces[0]);
        const double viewEnd = wStart + wLen, viewStart = viewEnd - std::max (viewLen, wLen);
        const auto xOf = [&] (double s) { return inner.getX() + (float) ((s - viewStart) / (viewEnd - viewStart)) * inner.getWidth(); };
        const double a0 = wStart + len * std::clamp (slice[0], 0, pieces[0] - 1);
        g.setColour (colours::brk.withAlpha (pulse));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (a0), inner.getY(), xOf (a0 + len), inner.getBottom()));
    }

    // Caption: what the window is ("Buffer · 1/4 · 8 slices · unique dice").
    caption (g, clockText ? clockText() : juce::String ("Buffer"), 16.0f, 20.5f);
    // The readout (B2): the newest tick's words, held 250 ms; dimmed when nothing new has happened for a while; empty
    // and dimmed in Micro (B3, B4).
    {
        const auto f = mono (13.0f).withExtraKerningFactor (0.02f);
        const auto t = micro ? juce::String() : shownWords;
        textAt (g, t, 300.0f, 19.0f, 450.0f, f, colours::text.withAlpha (wordsLive ? 1.0f : 0.45f), juce::Justification::right);
    }
    drawTape (g, { 16.0f, 38.0f, 764.0f, 14.0f });
    caption (g, frozen ? "65 s tape" + kDot + "frozen" : "65 s tape" + kDot + "write head", 16.0f, 63.0f, 9.5f, frozen ? colours::ochre : colours::caption);
    if (clipFlash > 0.0f)
        textAt (g, "CLIP", 200.0f, 62.5f, 100.0f, capFont (9.5f), colours::ochre.withAlpha (std::min (1.0f, 2.0f * clipFlash)));
    // The tick lamp.
    g.setColour (colours::ochre.withAlpha (0.15f + 0.85f * tickFlash));
    g.fillEllipse (772.0f, 15.0f, 6.0f, 6.0f);
}

void BufferView::drawLane (juce::Graphics& g, juce::Rectangle<float> lane, int ch)
{
    const auto c = (size_t) ch;
    const double viewEnd = wStart + wLen, viewStart = viewEnd - std::max (viewLen, wLen);
    const double spp = (viewEnd - viewStart) / std::max (1.0f, lane.getWidth());
    const auto xOf = [&] (double s) { return lane.getX() + (float) ((s - viewStart) / spp); };
    const float mid = lane.getCentreY(), half = lane.getHeight() * 0.48f;

    // The active slice: a lighter band, flashing on a jump; silence hatched inside it.
    const double sliceLen = wLen / pieces[c];
    const double s0 = wStart + sliceLen * std::clamp (slice[c], 0, pieces[c] - 1), s1 = s0 + sliceLen;
    const auto band = juce::Rectangle<float>::leftTopRightBottom (xOf (s0), lane.getY(), std::max (xOf (s0) + 1.0f, xOf (s1)), lane.getBottom());
    g.setColour (colours::raised.interpolatedWith (colours::brk, 0.35f * jumpFlash[c]));
    g.fillRect (band);
    if (tickFlash > 0.01f)
    {
        g.setColour (colours::text.withAlpha (0.07f * tickFlash));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (wStart), lane.getY(), xOf (viewEnd), lane.getBottom()));
    }

    // Stamps (B8): each tick's slice in Bend violet or Break green, fading over about 4 bars; the newest on top.
    const double sr = std::max (1.0, engine.sampleRate());
    const double nowSample = (double) newestSample + (juce::Time::getMillisecondCounterHiRes() - newestAtMs) * 0.001 * sr * (newestAtMs > 0.0 ? 1.0 : 0.0);
    const auto stampAlpha = [&] (const Stamp& st) { return (float) std::clamp (1.0 - (nowSample - (double) st.sample) / (fadeSeconds * sr), 0.0, 1.0); };
    const auto stampRect = [&] (const Stamp& st) {
        const double len = wLen / st.pieces, a0 = wStart + len * st.slice;
        return juce::Rectangle<float>::leftTopRightBottom (std::max (lane.getX(), xOf (a0)), lane.getY(), std::min (lane.getRight(), std::max (xOf (a0) + 1.0f, xOf (a0 + len))), lane.getBottom());
    };
    // A slice hit again shows its newest stamp of each kind as a symbol, and one fill: the newest one's colour
    // (fresh over old, B19), never a pile of old ones mixing. A stamp over most of the window (an unsliced tick) is fainter.
    std::vector<const Stamp*> shown, fills;
    if (! micro)
        for (auto it = stamps.rbegin(); it != stamps.rend(); ++it)
        {
            if (it->ch != ch || stampAlpha (*it) <= 0.0f) continue;
            const auto same = [&] (const Stamp* o) { return o->pieces == it->pieces && o->slice == it->slice; };
            if (std::none_of (shown.begin(), shown.end(), [&] (const Stamp* o) { return same (o) && o->bend == it->bend; })) shown.push_back (&*it);
            if (std::none_of (fills.begin(), fills.end(), same)) fills.push_back (&*it);
        }
    std::reverse (shown.begin(), shown.end());
    std::reverse (fills.begin(), fills.end());
    for (const auto* st : fills)
    {
        const auto r = stampRect (*st);
        const float wide = r.getWidth() > lane.getWidth() * 0.5f ? 0.5f : 1.0f;
        g.setColour ((st->bend ? colours::bend : colours::brk).withAlpha (0.24f * wide * stampAlpha (*st)));
        g.fillRect (r);
    }

    // Waveform: min / max per pixel column from the overview. Older than the window: a ghost.
    const auto& ov = engine.overview();
    const int64_t held0 = ov.oldest(), heldN = ov.count();
    float b4[4];
    const int lo = ch == 0 ? 0 : 2;
    for (int x = 0; x < (int) lane.getWidth(); ++x)
    {
        const double a = viewStart + x * spp, b = a + spp;
        auto k0 = (int64_t) std::floor (a / dsp::Overview::kBucket), k1 = (int64_t) std::floor (b / dsp::Overview::kBucket);
        k0 = std::max (k0, held0);
        k1 = std::min (std::max (k1, k0), heldN - 1);
        if (k0 > k1) continue;
        float mn = 1.0f, mx = -1.0f;
        for (int64_t k = k0; k <= k1; k += std::max<int64_t> (1, (k1 - k0) / 48))   // at most ~48 reads a column
        {
            ov.bucket (k, b4);
            mn = std::min (mn, b4[lo]);
            mx = std::max (mx, b4[lo + 1]);
        }
        if (mx < mn) continue;
        const bool inWindow = a >= wStart - spp;
        g.setColour (inWindow ? colours::buffer.withAlpha (0.86f) : colours::buffer.withAlpha (0.22f));
        const float y0 = mid - std::clamp (mx, -1.0f, 1.0f) * half, y1 = mid - std::clamp (mn, -1.0f, 1.0f) * half;
        g.fillRect (lane.getX() + (float) x, y0, 1.0f, std::max (1.0f, y1 - y0));
    }

    // Silence in the active slice (the end of each repeat going forward, the start in reverse).
    if (duty[c] > 0.001f)
    {
        const bool rev = speed[c] < 0.0f;
        const double q0 = rev ? s0 : s1 - duty[c] * sliceLen, q1 = rev ? s0 + duty[c] * sliceLen : s1;
        auto hatch = juce::Rectangle<float>::leftTopRightBottom (xOf (q0), lane.getY(), xOf (q1), lane.getBottom());
        g.saveState();
        g.reduceClipRegion (hatch.toNearestInt());
        g.setColour (colours::corrupt.withAlpha (0.16f));
        g.fillRect (hatch);
        g.setColour (colours::corrupt.withAlpha (0.55f));
        for (float x = hatch.getX() - lane.getHeight(); x < hatch.getRight(); x += 7.0f)
            g.drawLine (x, lane.getBottom(), x + lane.getHeight(), lane.getY(), 1.0f);
        g.restoreState();
    }

    // Slice divisions; past 64 the slices are audio rate, so just say how many.
    g.setColour (colours::text.withAlpha (0.22f));
    if (pieces[c] <= 64)
        for (int k = 1; k < pieces[c]; ++k)
            g.drawVerticalLine ((int) xOf (wStart + sliceLen * k), lane.getY(), lane.getBottom());
    g.setColour (colours::text.withAlpha (0.45f));
    g.drawVerticalLine ((int) xOf (wStart), lane.getY(), lane.getBottom());   // window start (older audio to its left)

    // The stamps' symbols at the slice's top left: Bend an arc, Break three bars.
    for (const auto* stp : shown)
    {
                    const auto& st = *stp;
                    const float a = stampAlpha (st);
                    const auto r = stampRect (st);
                    if (r.getWidth() < 14.0f) continue;
                    const float sx = r.getX() + 8.0f + (st.bend ? 0.0f : 18.0f), sy = lane.getY() + 8.0f;   // both kinds: the arc, then the bars
                    g.setColour ((st.bend ? colours::bend : colours::brk).withAlpha (std::min (1.0f, 0.25f + a)));
                    if (st.bend)
                    {
                        juce::Path arc; arc.startNewSubPath (sx, sy + 10.0f); arc.quadraticTo (sx + 6.0f, sy - 2.0f, sx + 12.0f, sy + 10.0f);
                        g.strokePath (arc, juce::PathStrokeType (1.6f));
                    }
                    else
                        for (int k = 0; k < 3; ++k) g.fillRect (sx + 5.0f * (float) k - 0.8f, sy, 1.6f, 12.0f);
    }

    // The speed trail: the part of the playing slice the head has crossed, lit.
    {
        const float hx0 = xOf (head[c]), sx0 = band.getX(), sx1 = band.getRight();
        const auto trail = speed[c] < 0.0f ? juce::Rectangle<float>::leftTopRightBottom (std::max (hx0, sx0), lane.getY(), sx1, lane.getBottom())
                                           : juce::Rectangle<float>::leftTopRightBottom (sx0, lane.getY(), std::min (hx0, sx1), lane.getBottom());
        g.setColour (colours::text.withAlpha (0.10f));
        if (trail.getWidth() > 0.0f) g.fillRect (trail);
    }

    // Playhead, coloured by direction, with an arrow.
    const float hx = xOf (head[c]);
    const auto pc = speed[c] < 0.0f ? colours::reverse : colours::text;
    g.setColour (pc);
    g.drawLine (hx, lane.getY(), hx, lane.getBottom(), 1.6f);
    juce::Path arrow;
    const float d = speed[c] < 0.0f ? -6.0f : 6.0f;
    arrow.addTriangle (hx, lane.getY(), hx, lane.getY() + 8.0f, hx + d, lane.getY() + 4.0f);
    g.fillPath (arrow);

    // A jump: a dashed arc from where the head was to where it went, fading (Break green).
    if (jumpFlash[c] > 0.03f)
    {
        const float x0 = xOf (jumpFrom[c]), x1 = xOf (jumpTo[c]);
        if (std::abs (x1 - x0) > 6.0f)
        {
            juce::Path arc, dashed;
            arc.startNewSubPath (x0, lane.getY() + 16.0f);
            arc.quadraticTo ((x0 + x1) * 0.5f, lane.getY() - 2.0f, x1, lane.getY() + 8.0f);
            const float dash[] = { 5.0f, 4.0f };
            juce::PathStrokeType (1.6f).createDashedStroke (dashed, arc, dash, 2);
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (lane.toNearestInt());
            g.setColour (colours::brk.withAlpha (0.9f * jumpFlash[c]));
            g.fillPath (dashed);
            juce::Path tip; tip.addTriangle (x1, lane.getY() + 8.0f, x1 + (x1 > x0 ? -9.0f : 9.0f), lane.getY() + 3.0f, x1 + (x1 > x0 ? -9.0f : 9.0f), lane.getY() + 13.0f);
            g.fillPath (tip);
        }
    }
    textAt (g, ch == 0 ? "L" : "R", lane.getX() + 6.0f, lane.getY() + 10.5f, 20.0f, mono (10.0f), colours::dim);
}
} // namespace fault::ui
