#include "Timeline.h"

Timeline::Timeline (VocalmixProcessor& p) : proc (p) { setWantsKeyboardFocus (true); }

float Timeline::snap (float pos) const
{
    if (proc.get ("snap") < 0.5f) return pos;
    const float grid = 0.25f / (float) (proc.beatsPerBar.load() * vm::kBarsInLoop); // 1/16
    return juce::jlimit (0.0f, 1.0f, std::round (pos / grid) * grid);
}

int Timeline::regionAt (const vm::RegionSet& r, juce::Point<float> pt) const
{
    if (! wave().contains (pt)) return -1;
    const float pos = toPos (pt.x);
    int found = -1;
    for (int i = 0; i < r.count; ++i)
    {
        const auto& g = r.items[(size_t) i];
        if (pos >= g.start && pos < g.end)
            if (found < 0 || g.fx == proc.selectedFx) found = i; // prioridad: efecto seleccionado
    }
    return found;
}

void Timeline::paint (juce::Graphics& g)
{
    const auto regions = proc.getRegions();
    const auto w = wave();
    const float width = (float) getWidth();
    const int shape = (int) proc.get ("shape");
    const int beats = proc.beatsPerBar.load() * vm::kBarsInLoop;

    // Regla y rejilla
    g.setFont (uiFont (10.0f));
    for (int b = 0; b <= beats; ++b)
    {
        const float x = toX ((float) b / (float) beats);
        const bool isBar = b % proc.beatsPerBar.load() == 0;
        g.setColour (col::border.withAlpha (isBar ? 1.0f : 0.4f));
        g.drawVerticalLine ((int) x, isBar ? 4.0f : 14.0f, w.getBottom());
        if (isBar && b < beats)
        {
            g.setColour (col::grey);
            g.drawText (juce::String (b / proc.beatsPerBar.load() + 1), (int) x + 4, 2, 24, 14, juce::Justification::left);
        }
    }

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (w.toNearestInt());

        for (int i = 0; i < regions.count; ++i)
        {
            const auto& r = regions.items[(size_t) i];
            const juce::Colour c (fxInfo (r.fx).colour);
            const juce::Rectangle<float> box (toX (r.start), w.getY() + 4.0f, toX (r.end) - toX (r.start), w.getHeight() - 8.0f);
            g.setColour (c.withAlpha (r.fx == proc.selectedFx ? 0.24f : 0.13f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (c);
            g.fillRect (box.withHeight (2.0f));
        }

        // Barras de la forma de onda, coloreadas por la region que las cubre
        for (float x = 0.0f; x < width; x += 6.0f)
        {
            const float pos = toPos (x + 1.5f);
            const int bin = juce::jlimit (0, VocalmixProcessor::kPeaks - 1, (int) (pos * VocalmixProcessor::kPeaks));
            const float h = juce::jmax (2.0f, std::sqrt (juce::jmin (1.0f, proc.peaks[(size_t) bin].load())) * w.getHeight() * 0.8f);
            juce::Colour c = col::grey.withAlpha (0.45f);
            for (int i = 0; i < regions.count; ++i)
            {
                const auto& r = regions.items[(size_t) i];
                if (pos >= r.start && pos < r.end) c = juce::Colour (fxInfo (r.fx).colour);
            }
            g.setColour (c);
            g.fillRoundedRectangle (x, w.getCentreY() - h * 0.5f, 3.0f, h, 1.5f);
        }

        // Curvas de fundido y tiradores del efecto seleccionado
        for (int i = 0; i < regions.count; ++i)
        {
            const auto& r = regions.items[(size_t) i];
            if (r.fx != proc.selectedFx) continue;
            const float x0 = toX (r.start), x1 = toX (r.end);
            const float top = w.getY() + 18.0f, bottom = w.getBottom() - 8.0f;
            juce::Path curve;
            for (int k = 0; k <= 80; ++k)
            {
                const float t = (float) k / 80.0f;
                const float pos = r.start + (r.end - r.start) * juce::jmin (t, 0.9999f);
                const float y = bottom - vm::regionGain (r, pos, shape) * (bottom - top);
                if (k == 0) curve.startNewSubPath (x0, y);
                else        curve.lineTo (x0 + (x1 - x0) * t, y);
            }
            g.setColour (col::white.withAlpha (0.85f));
            g.strokePath (curve, juce::PathStrokeType (1.5f));
            g.drawEllipse (x0 + (x1 - x0) * r.fadeIn - 4.0f, top - 4.0f, 8.0f, 8.0f, 1.5f);
            g.drawEllipse (x1 - (x1 - x0) * r.fadeOut - 4.0f, top - 4.0f, 8.0f, 8.0f, 1.5f);
        }
    }

    // Cabezal
    const float px = toX (proc.playhead.load());
    g.setColour (col::cyan);
    g.drawLine (px, 14.0f, px, lanes().getBottom(), 1.5f);
    juce::Path tri;
    tri.addTriangle (px - 5.0f, 8.0f, px + 5.0f, 8.0f, px, 17.0f);
    g.fillPath (tri);

    // Carriles de los 6 efectos
    const auto l = lanes();
    for (int fx = 0; fx < vm::kNumFx; ++fx)
    {
        const float y = l.getY() + (float) fx * 7.0f;
        g.setColour (col::background);
        g.fillRoundedRectangle (0.0f, y, width, 5.0f, 2.5f);
        g.setColour (juce::Colour (fxInfo (fx).colour));
        for (int i = 0; i < regions.count; ++i)
        {
            const auto& r = regions.items[(size_t) i];
            if (r.fx == fx) g.fillRoundedRectangle (toX (r.start), y, toX (r.end) - toX (r.start), 5.0f, 2.5f);
        }
    }

    // Minimapa
    const auto m = mini();
    g.setColour (col::background);
    g.fillRoundedRectangle (m, 6.0f);
    g.setColour (col::grey.withAlpha (0.6f));
    for (float x = 2.0f; x < width - 2.0f; x += 4.0f)
    {
        const int bin = juce::jlimit (0, VocalmixProcessor::kPeaks - 1, (int) (x / width * VocalmixProcessor::kPeaks));
        const float h = juce::jmax (1.0f, juce::jmin (1.0f, proc.peaks[(size_t) bin].load()) * (m.getHeight() - 16.0f));
        g.fillRect (x, m.getCentreY() - h * 0.5f - 3.0f, 2.0f, h);
    }
    for (int i = 0; i < regions.count; ++i)
    {
        const auto& r = regions.items[(size_t) i];
        g.setColour (juce::Colour (fxInfo (r.fx).colour));
        g.fillRect (r.start * width, m.getBottom() - 7.0f, (r.end - r.start) * width, 2.0f);
    }
    const juce::Rectangle<float> view (viewStart * width, m.getY(), viewLen * width, m.getHeight());
    g.setColour (col::cyan.withAlpha (0.1f));
    g.fillRoundedRectangle (view, 6.0f);
    g.setColour (col::cyan);
    g.drawRoundedRectangle (view.reduced (0.75f), 6.0f, 1.5f);
}

void Timeline::eraseAt (juce::Point<float> pt)
{
    auto r = proc.getRegions();
    const int i = regionAt (r, pt);
    if (i >= 0) { r.remove (i); proc.setRegions (r); }
}

void Timeline::clampView()
{
    viewLen = juce::jlimit (0.125f, 1.0f, viewLen);
    viewStart = juce::jlimit (0.0f, 1.0f - viewLen, viewStart);
}

void Timeline::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const auto pt = e.position;
    drag = None;
    active = -1;

    if (mini().contains (pt))
    {
        const float x = pt.x / (float) getWidth();
        if (std::abs (pt.x - (viewStart + viewLen) * (float) getWidth()) < 8.0f) drag = Zoom;
        else
        {
            if (x < viewStart || x > viewStart + viewLen) viewStart = x - viewLen * 0.5f;
            clampView();
            drag = Pan;
            grabView = x - viewStart;
        }
        repaint();
        return;
    }
    if (! wave().contains (pt)) return;

    auto r = proc.getRegions();
    int hit = regionAt (r, pt);

    if (tool == Erase) { proc.pushUndo(); drag = Erasing; eraseAt (pt); repaint(); return; }

    if (tool == Split)
    {
        const float cut = snap (toPos (pt.x));
        if (hit >= 0 && cut > r.items[(size_t) hit].start && cut < r.items[(size_t) hit].end)
        {
            proc.pushUndo();
            auto right = r.items[(size_t) hit];
            right.start = cut;
            right.fadeIn = 0.0f;
            r.items[(size_t) hit].end = cut;
            r.items[(size_t) hit].fadeOut = 0.0f;
            r.add (right);
            proc.setRegions (r);
            repaint();
        }
        return;
    }

    // En modo dibujo solo se editan las regiones del efecto seleccionado
    if (tool == Draw && hit >= 0 && r.items[(size_t) hit].fx != proc.selectedFx) hit = -1;

    if (hit < 0 && tool != Draw) return; // SELECT no crea regiones

    proc.pushUndo();
    if (hit >= 0)
    {
        active = hit;
        original = r.items[(size_t) hit];
        const float x0 = toX (original.start), x1 = toX (original.end);
        const float inX = x0 + (x1 - x0) * original.fadeIn, outX = x1 - (x1 - x0) * original.fadeOut;
        const bool topRow = std::abs (pt.y - (wave().getY() + 18.0f)) < 9.0f;

        if (topRow && std::abs (pt.x - inX) < 9.0f)       drag = FadeIn;
        else if (topRow && std::abs (pt.x - outX) < 9.0f) drag = FadeOut;
        else if (pt.x - x0 < 7.0f)                        drag = LeftEdge;
        else if (x1 - pt.x < 7.0f)                        drag = RightEdge;
        else                                              drag = Move;
        anchor = toPos (pt.x);
        if (onSelectFx) onSelectFx (original.fx);
    }
    else
    {
        anchor = snap (toPos (pt.x));
        if (r.add ({ proc.selectedFx, anchor, anchor, 0.0f, 0.0f }))
        {
            active = r.count - 1;
            drag = Create;
            proc.setRegions (r);
        }
    }
    repaint();
}

void Timeline::mouseDrag (const juce::MouseEvent& e)
{
    const float x = e.position.x / (float) getWidth();
    if (drag == Pan)  { viewStart = x - grabView;  clampView(); repaint(); return; }
    if (drag == Zoom) { viewLen = x - viewStart;   clampView(); repaint(); return; }
    if (drag == Erasing) { eraseAt (e.position); repaint(); return; }

    auto r = proc.getRegions();
    if (drag == None || active < 0 || active >= r.count) return;
    auto& g = r.items[(size_t) active];
    const float pos = toPos (e.position.x);
    const float len = juce::jmax (1.0e-5f, original.end - original.start);

    switch (drag)
    {
        case Create:    g.start = juce::jmin (anchor, snap (pos)); g.end = juce::jmax (anchor, snap (pos)); break;
        case Move:
        {
            const float start = juce::jlimit (0.0f, 1.0f - len, snap (original.start + pos - anchor));
            g.start = start;
            g.end = start + len;
            break;
        }
        case LeftEdge:  g.start = juce::jmax (0.0f, juce::jmin (snap (pos), g.end - 0.004f)); break;
        case RightEdge: g.end = juce::jmin (1.0f, juce::jmax (snap (pos), g.start + 0.004f)); break;
        case FadeIn:    g.fadeIn = juce::jlimit (0.0f, 1.0f - g.fadeOut, (pos - g.start) / len); break;
        case FadeOut:   g.fadeOut = juce::jlimit (0.0f, 1.0f - g.fadeIn, (g.end - pos) / len); break;
        default: break;
    }
    proc.setRegions (r);
    repaint();
}

void Timeline::mouseUp (const juce::MouseEvent&)
{
    if (drag == Create)
    {
        auto r = proc.getRegions();
        if (active >= 0 && active < r.count && r.items[(size_t) active].end - r.items[(size_t) active].start < 0.004f)
        {
            r.remove (active);
            proc.setRegions (r);
        }
    }
    drag = None;
    repaint();
}

void Timeline::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float under = toPos (e.position.x);
    viewLen = juce::jlimit (0.125f, 1.0f, viewLen * (wheel.deltaY > 0 ? 0.85f : 1.18f));
    viewStart = under - e.position.x / (float) getWidth() * viewLen;
    clampView();
    repaint();
}

bool Timeline::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::deleteKey && key != juce::KeyPress::backspaceKey) return false;
    auto r = proc.getRegions();
    if (active < 0 || active >= r.count) return false;
    proc.pushUndo();
    r.remove (active);
    active = -1;
    proc.setRegions (r);
    repaint();
    return true;
}
