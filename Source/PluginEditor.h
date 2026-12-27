#pragma once
#include "Timeline.h"

using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

// Boton con icono vectorial y/o texto
class IconButton : public juce::Button
{
public:
    enum Icon { None, Pencil, Marquee, Scissors, Eraser, Undo, Redo, Play, Loop, Save, Dots };
    IconButton (const juce::String& text, Icon i) : juce::Button (text), icon (i) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    Icon icon;
};

// Interruptor tipo pildora
class Pill : public juce::Button
{
public:
    Pill() : juce::Button ("ON") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

class EffectCard : public juce::Component
{
public:
    EffectCard (VocalmixProcessor&, int fx);
    void paint (juce::Graphics&) override;
    void resized() override { knob.setBounds (8, 82, 66, 66); }
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick (fx); }
    std::function<void (int)> onClick;
private:
    VocalmixProcessor& proc;
    int fx;
    juce::Slider knob;
    std::unique_ptr<SliderAttachment> attachment;
};

// Contenido dibujado a 1150 x 640; el editor lo escala
class MainView : public juce::Component, private juce::Timer
{
public:
    explicit MainView (VocalmixProcessor&);
    ~MainView() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum Tab { Presets = 0, Edit, More };
    void timerCallback() override;
    void selectFx (int);
    void setTab (int);
    void refresh();
    void showShapeMenu();
    void showMainMenu();
    void saveFile();
    void loadFile();
    void clearAll (int onlyFx);
    void step (int direction);
    juce::String mainText() const;

    VocalmixProcessor& proc;
    Timeline timeline;
    int tab = Edit;

    juce::Slider output { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    IconButton save { "", IconButton::Save }, menu { "", IconButton::Dots };
    IconButton toolButtons[4] { { "", IconButton::Pencil }, { "", IconButton::Marquee },
                                { "", IconButton::Scissors }, { "", IconButton::Eraser } };
    IconButton clear { "CLEAR", IconButton::None }, undo { "", IconButton::Undo }, redo { "", IconButton::Redo },
               play { "PLAY", IconButton::Play }, loop { "LOOP", IconButton::Loop },
               host { "TO DAW", IconButton::None }, snapButton { "SNAP", IconButton::None },
               shape { "... SHAPE", IconButton::None };
    std::unique_ptr<ButtonAttachment> playAtt, loopAtt, hostAtt, snapAtt, onAtt;
    std::unique_ptr<SliderAttachment> outputAtt, mainAtt, k1Att, k2Att, levelAtt;

    juce::OwnedArray<EffectCard> cards;

    juce::TextButton tabs[3], modes[4], moreModes { "MORE" }, feels[3], solo { "WET SOLO" },
                     minus { "-" }, plus { "+" }, presets[VocalmixProcessor::kNumPresets],
                     savePreset { "SAVE PRESET FILE" }, loadPresetButton { "LOAD PRESET FILE" },
                     clearFx { "CLEAR THIS EFFECT" }, fadeShape { "FADE SHAPE" };
    Pill on;
    juce::Slider hero { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Slider macro[3];
    std::unique_ptr<juce::FileChooser> chooser;
};

class VocalmixEditor : public juce::AudioProcessorEditor
{
public:
    explicit VocalmixEditor (VocalmixProcessor&);
    ~VocalmixEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (col::background); }
    void resized() override;
private:
    VocalmixLook look;
    MainView view;
};
