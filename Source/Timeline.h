#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"

// Forma de onda, regiones, carriles y minimapa
class Timeline : public juce::Component
{
public:
    enum Tool { Draw = 0, Select, Split, Erase };

    explicit Timeline (VocalmixProcessor&);
    void setTool (Tool t) { tool = t; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    std::function<void (int)> onSelectFx;

private:
    enum Drag { None, Create, Move, LeftEdge, RightEdge, FadeIn, FadeOut, Erasing, Pan, Zoom };

    juce::Rectangle<float> wave() const { return { 0.0f, 22.0f, (float) getWidth(), (float) getHeight() - 132.0f }; }
    juce::Rectangle<float> lanes() const { return { 0.0f, wave().getBottom() + 8.0f, (float) getWidth(), 42.0f }; }
    juce::Rectangle<float> mini() const { return { 0.0f, (float) getHeight() - 50.0f, (float) getWidth(), 50.0f }; }
    float toX (float pos) const { return (pos - viewStart) / viewLen * (float) getWidth(); }
    float toPos (float x) const { return juce::jlimit (0.0f, 1.0f, viewStart + x / (float) getWidth() * viewLen); }
    float snap (float pos) const;
    int regionAt (const vm::RegionSet&, juce::Point<float>) const;
    void eraseAt (juce::Point<float>);
    void clampView();

    VocalmixProcessor& proc;
    Tool tool = Draw;
    Drag drag = None;
    int active = -1;
    float anchor = 0.0f, grabView = 0.0f, viewStart = 0.0f, viewLen = 1.0f;
    vm::Region original;
};
