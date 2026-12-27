#include "PluginEditor.h"

void IconButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool toggled = getToggleState();
    const auto text = getButtonText();
    const bool square = text.isEmpty();

    if (toggled || over || (square && icon != Undo && icon != Redo))
    {
        g.setColour (col::border.withAlpha (toggled ? 0.9f : 0.45f));
        g.fillRoundedRectangle (r, 6.0f);
    }
    if (toggled)
    {
        g.setColour (col::cyan);
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
    }

    const bool hasIcon = icon != None;
    auto box = square ? r.withSizeKeepingCentre (16.0f, 16.0f)
                      : juce::Rectangle<float> (6.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f);
    const float x = box.getX(), y = box.getY(), s = box.getWidth();
    juce::Path p;
    g.setColour (toggled ? col::cyan : col::white.withAlpha (0.8f));

    switch (icon)
    {
        case Pencil:   p.startNewSubPath (x, y + s); p.lineTo (x + s * 0.1f, y + s * 0.65f); p.lineTo (x + s * 0.75f, y);
                       p.lineTo (x + s, y + s * 0.25f); p.lineTo (x + s * 0.35f, y + s * 0.9f); p.closeSubPath(); break;
        case Marquee:  for (int i = 0; i < 4; ++i)
                       {
                           const float o = s * 0.28f * (float) i;
                           p.addRectangle (x + o, y, s * 0.14f, 1.0f); p.addRectangle (x + o, y + s, s * 0.14f, 1.0f);
                           p.addRectangle (x, y + o, 1.0f, s * 0.14f); p.addRectangle (x + s, y + o, 1.0f, s * 0.14f);
                       } break;
        case Scissors: p.addEllipse (x, y + s * 0.65f, s * 0.3f, s * 0.3f); p.addEllipse (x + s * 0.7f, y + s * 0.65f, s * 0.3f, s * 0.3f);
                       p.startNewSubPath (x + s * 0.25f, y + s * 0.7f); p.lineTo (x + s * 0.85f, y);
                       p.startNewSubPath (x + s * 0.75f, y + s * 0.7f); p.lineTo (x + s * 0.15f, y); break;
        case Eraser:   p.startNewSubPath (x, y + s * 0.65f); p.lineTo (x + s * 0.6f, y); p.lineTo (x + s, y + s * 0.4f);
                       p.lineTo (x + s * 0.45f, y + s); p.lineTo (x + s * 0.3f, y + s); p.closeSubPath(); break;
        case Undo:
        case Redo:     p.addCentredArc (x + s * 0.5f, y + s * 0.55f, s * 0.38f, s * 0.38f, 0.0f, -1.6f, 2.4f, true);
                       p.startNewSubPath (x, y + s * 0.3f); p.lineTo (x + s * 0.12f, y + s * 0.6f); p.lineTo (x + s * 0.4f, y + s * 0.5f);
                       if (icon == Redo) p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, x + s * 0.5f, 0.0f));
                       break;
        case Play:     p.addTriangle (x + 2.0f, y, x + 2.0f, y + s, x + s, y + s * 0.5f); break;
        case Loop:     p.addRoundedRectangle (x, y + 2.0f, s, s - 4.0f, 3.0f); break;
        case Save:     p.addRoundedRectangle (x, y, s, s, 2.0f); p.addEllipse (x + s * 0.32f, y + s * 0.2f, s * 0.36f, s * 0.36f);
                       p.addCentredArc (x + s * 0.5f, y + s, s * 0.32f, s * 0.32f, 0.0f, -1.55f, 1.55f, true); break;
        case Dots:     for (int i = 0; i < 3; ++i) g.fillEllipse (x + (float) i * 6.0f, y + 6.0f, 3.0f, 3.0f); break;
        case None:     break;
    }
    g.strokePath (p, juce::PathStrokeType (1.4f));

    if (! square)
    {
        g.setColour (toggled ? col::white : col::grey);
        g.setFont (uiFont (11.0f, true));
        g.drawText (text, getLocalBounds().withTrimmedLeft (hasIcon ? 20 : 0), juce::Justification::centred);
    }
}

void Pill::paintButton (juce::Graphics& g, bool, bool)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::white);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("ON", r.removeFromLeft (22.0f), juce::Justification::centredLeft);
    r = r.withSizeKeepingCentre (30.0f, 16.0f);
    g.setColour (getToggleState() ? col::cyan : col::border);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::white);
    g.fillEllipse (getToggleState() ? r.getRight() - 14.0f : r.getX() + 2.0f, r.getY() + 2.0f, 12.0f, 12.0f);
}

EffectCard::EffectCard (VocalmixProcessor& p, int f) : proc (p), fx (f),
    knob (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
{
    knob.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (fxInfo (fx).colour));
    knob.onValueChange = [this] { repaint(); };
    addAndMakeVisible (knob);
    attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId (fx, "mix"), knob);
}

void EffectCard::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const juce::Colour c (fxInfo (fx).colour);
    drawPanel (g, r);
    if (proc.selectedFx == fx)
    {
        g.setColour (c);
        g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 1.8f);
    }
    g.setColour (col::white);
    g.setFont (uiFont (13.0f, true));
    g.drawText (fxInfo (fx).name, 14, 12, getWidth() - 40, 18, juce::Justification::left);

    const int n = proc.getRegions().countFor (fx);
    g.setColour (col::grey);
    g.setFont (uiFont (10.0f));
    g.drawText (juce::String (n) + (n == 1 ? " AREA" : " AREAS"), 14, 31, 80, 14, juce::Justification::left);
    g.drawText ("MIX", 76, 100, 44, 12, juce::Justification::left);
    g.setColour (col::white);
    g.setFont (uiFont (15.0f, true));
    g.drawText (juce::String (juce::roundToInt (knob.getValue() * 100.0)) + "%", 76, 114, 46, 18, juce::Justification::left);
    g.setColour (c.withAlpha (proc.get (paramId (fx, "on")) > 0.5f ? 1.0f : 0.25f));
    g.fillEllipse ((float) getWidth() - 26.0f, 14.0f, 13.0f, 13.0f);
}

MainView::MainView (VocalmixProcessor& p) : proc (p), timeline (p)
{
    addAndMakeVisible (timeline);
    timeline.onSelectFx = [this] (int fx) { selectFx (fx); };

    for (auto* c : { (juce::Component*) &output, (juce::Component*) &save, (juce::Component*) &menu,
                     (juce::Component*) &clear, (juce::Component*) &undo, (juce::Component*) &redo,
                     (juce::Component*) &play, (juce::Component*) &loop, (juce::Component*) &host,
                     (juce::Component*) &snapButton, (juce::Component*) &shape, (juce::Component*) &solo,
                     (juce::Component*) &on, (juce::Component*) &moreModes, (juce::Component*) &hero,
                     (juce::Component*) &minus, (juce::Component*) &plus, (juce::Component*) &savePreset,
                     (juce::Component*) &loadPresetButton, (juce::Component*) &clearFx, (juce::Component*) &fadeShape })
        addAndMakeVisible (c);

    outputAtt = std::make_unique<SliderAttachment> (proc.apvts, "output", output);
    output.onValueChange = [this] { repaint(); };

    for (int i = 0; i < 4; ++i)
    {
        addAndMakeVisible (toolButtons[i]);
        toolButtons[i].onClick = [this, i]
        {
            timeline.setTool ((Timeline::Tool) i);
            for (int k = 0; k < 4; ++k) toolButtons[k].setToggleState (k == i, juce::dontSendNotification);
        };
    }
    toolButtons[0].setToggleState (true, juce::dontSendNotification);

    for (auto* b : { &play, &loop, &host, &snapButton }) b->setClickingTogglesState (true);
    playAtt = std::make_unique<ButtonAttachment> (proc.apvts, "play", play);
    loopAtt = std::make_unique<ButtonAttachment> (proc.apvts, "loop", loop);
    hostAtt = std::make_unique<ButtonAttachment> (proc.apvts, "host", host);
    snapAtt = std::make_unique<ButtonAttachment> (proc.apvts, "snap", snapButton);

    clear.onClick = [this] { clearAll (-1); };
    clearFx.onClick = [this] { clearAll (proc.selectedFx); };
    undo.onClick = [this] { proc.undo(); repaint(); };
    redo.onClick = [this] { proc.redo(); repaint(); };
    shape.onClick = [this] { showShapeMenu(); };
    fadeShape.onClick = [this] { showShapeMenu(); };
    save.onClick = [this] { saveFile(); };
    savePreset.onClick = [this] { saveFile(); };
    loadPresetButton.onClick = [this] { loadFile(); };
    menu.onClick = [this] { showMainMenu(); };

    for (int i = 0; i < vm::kNumFx; ++i)
    {
        auto* card = cards.add (new EffectCard (proc, i));
        card->onClick = [this] (int fx) { selectFx (fx); };
        addAndMakeVisible (card);
    }

    const char* tabNames[3] = { "PRESETS", "EDIT", "MORE" };
    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setButtonText (tabNames[i]);
        tabs[i].onClick = [this, i] { setTab (i); };
        addAndMakeVisible (tabs[i]);
    }

    for (int i = 0; i < 4; ++i)
    {
        modes[i].onClick = [this, i] { proc.set (paramId (proc.selectedFx, "mode"), (float) i); refresh(); };
        addAndMakeVisible (modes[i]);
    }
    moreModes.onClick = [this]
    {
        juce::PopupMenu m;
        const int fx = proc.selectedFx;
        for (int i = 0; i < fxInfo (fx).numModes; ++i)
            m.addItem (i + 1, fxInfo (fx).modes[i], true, (int) proc.get (paramId (fx, "mode")) == i);
        juce::Component::SafePointer<MainView> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (moreModes), [safe, fx] (int result)
        {
            if (safe != nullptr && result > 0) { safe->proc.set (paramId (fx, "mode"), (float) (result - 1)); safe->refresh(); }
        });
    };

    const char* feelNames[3] = { "NOTE", "DOTTED", "TRIPLET" };
    for (int i = 0; i < 3; ++i)
    {
        feels[i].setButtonText (feelNames[i]);
        feels[i].onClick = [this, i] { proc.set (paramId (proc.selectedFx, "feel"), (float) i); refresh(); };
        addAndMakeVisible (feels[i]);
    }

    for (int i = 0; i < VocalmixProcessor::kNumPresets; ++i)
    {
        presets[i].setButtonText (VocalmixProcessor::presetName (i));
        presets[i].onClick = [this, i] { proc.loadPreset (i); repaint(); };
        addAndMakeVisible (presets[i]);
    }

    solo.onClick = [this]
    {
        const bool isSolo = (int) proc.get ("solo") == proc.selectedFx;
        proc.set ("solo", isSolo ? -1.0f : (float) proc.selectedFx);
        refresh();
    };

    hero.setName ("hero");
    hero.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    hero.onValueChange = [this] { repaint(); };
    minus.onClick = [this] { step (-1); };
    plus.onClick = [this] { step (1); };

    for (auto& m : macro)
    {
        m.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        m.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        m.onValueChange = [this] { repaint(); };
        addAndMakeVisible (m);
    }

    selectFx (proc.selectedFx);
    startTimerHz (30);
}

MainView::~MainView() { stopTimer(); }

void MainView::selectFx (int fx)
{
    proc.selectedFx = fx;
    onAtt.reset(); mainAtt.reset(); k1Att.reset(); k2Att.reset(); levelAtt.reset();

    onAtt = std::make_unique<ButtonAttachment> (proc.apvts, paramId (fx, "on"), on);
    mainAtt = std::make_unique<SliderAttachment> (proc.apvts, paramId (fx, "main"), hero);
    k1Att = std::make_unique<SliderAttachment> (proc.apvts, paramId (fx, "k1"), macro[0]);
    k2Att = std::make_unique<SliderAttachment> (proc.apvts, paramId (fx, "k2"), macro[1]);
    levelAtt = std::make_unique<SliderAttachment> (proc.apvts, paramId (fx, "level"), macro[2]);

    const juce::Colour c (fxInfo (fx).colour);
    hero.setColour (juce::Slider::rotarySliderFillColourId, c);
    macro[0].setColour (juce::Slider::rotarySliderFillColourId, c);
    macro[1].setColour (juce::Slider::rotarySliderFillColourId, c);
    macro[2].setColour (juce::Slider::rotarySliderFillColourId, col::magenta);
    refresh();
}

void MainView::setTab (int t) { tab = t; refresh(); }

void MainView::refresh()
{
    const int fx = proc.selectedFx;
    const auto& info = fxInfo (fx);
    const bool edit = tab == Edit;
    const int mode = (int) proc.get (paramId (fx, "mode"));
    const int feel = (int) proc.get (paramId (fx, "feel"));

    for (int i = 0; i < 3; ++i) tabs[i].setToggleState (i == tab, juce::dontSendNotification);
    for (int i = 0; i < 4; ++i)
    {
        modes[i].setVisible (edit && i < info.numModes);
        if (i < info.numModes) modes[i].setButtonText (info.modes[i]);
        modes[i].setToggleState (i == mode, juce::dontSendNotification);
    }
    moreModes.setVisible (edit && info.numModes > 4);
    moreModes.setToggleState (mode >= 4, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i)
    {
        feels[i].setVisible (edit && info.synced);
        feels[i].setToggleState (i == feel, juce::dontSendNotification);
    }
    for (auto* c : { (juce::Component*) &solo, (juce::Component*) &on, (juce::Component*) &hero,
                     (juce::Component*) &minus, (juce::Component*) &plus,
                     (juce::Component*) &macro[0], (juce::Component*) &macro[1], (juce::Component*) &macro[2] })
        c->setVisible (edit);
    for (auto& b : presets) b.setVisible (tab == Presets);
    savePreset.setVisible (tab == Presets);
    loadPresetButton.setVisible (tab == Presets);
    clearFx.setVisible (tab == More);
    fadeShape.setVisible (tab == More);
    solo.setToggleState ((int) proc.get ("solo") == fx, juce::dontSendNotification);
    repaint();
}

void MainView::timerCallback()
{
    // tambien refleja cambios hechos por automatizacion o al cargar el proyecto
    refresh();
}

void MainView::step (int direction)
{
    const double amount = proc.selectedFx == vm::Doubler ? 1.0 : juce::jmax (1.0, hero.getInterval());
    hero.setValue (hero.getValue() + direction * amount, juce::sendNotificationSync);
}

juce::String MainView::mainText() const
{
    const int fx = proc.selectedFx;
    const double v = hero.getValue();
    if (fx == vm::Demon)   return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v));
    if (fx == vm::Doubler) return juce::String (juce::roundToInt (v)) + " ms";
    return kDivNames[juce::jlimit (0, 6, juce::roundToInt (v))];
}

void MainView::clearAll (int onlyFx)
{
    proc.pushUndo();
    auto r = proc.getRegions();
    for (int i = r.count - 1; i >= 0; --i)
        if (onlyFx < 0 || r.items[(size_t) i].fx == onlyFx) r.remove (i);
    proc.setRegions (r);
    repaint();
}

void MainView::showShapeMenu()
{
    juce::PopupMenu m;
    const int current = (int) proc.get ("shape");
    const char* names[3] = { "Linear", "Exponential", "S-Curve" };
    for (int i = 0; i < 3; ++i) m.addItem (i + 1, names[i], true, current == i);
    juce::Component::SafePointer<MainView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int result)
    {
        if (safe != nullptr && result > 0) safe->proc.set ("shape", (float) (result - 1));
    });
}

void MainView::showMainMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Save preset file...");
    m.addItem (2, "Load preset file...");
    m.addItem (3, "Reset window size");
    juce::Component::SafePointer<MainView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menu), [safe] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1) safe->saveFile();
        if (result == 2) safe->loadFile();
        if (result == 3)
            if (auto* editor = safe->findParentComponentOfClass<juce::AudioProcessorEditor>())
                editor->setSize (1150, 640);
    });
}

void MainView::saveFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Save preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.vocalmix");
    juce::Component::SafePointer<MainView> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe != nullptr && file != juce::File())
                file.withFileExtension ("vocalmix").replaceWithText (safe->proc.stateToXml());
        });
}

void MainView::loadFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.vocalmix");
    juce::Component::SafePointer<MainView> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe != nullptr && file.existsAsFile())
            {
                safe->proc.pushUndo();
                if (safe->proc.stateFromXml (file.loadFileAsString())) safe->selectFx (safe->proc.selectedFx);
            }
        });
}

void MainView::resized()
{
    output.setBounds (905, 28, 110, 20);
    save.setBounds (1074, 20, 34, 34);
    menu.setBounds (1112, 20, 34, 34);

    for (int i = 0; i < 4; ++i) toolButtons[i].setBounds (46 + i * 36, 90, 32, 32);
    clear.setBounds (330, 94, 62, 24);
    undo.setBounds (396, 94, 26, 24);
    redo.setBounds (424, 94, 26, 24);
    play.setBounds (456, 94, 62, 24);
    loop.setBounds (522, 94, 62, 24);
    host.setBounds (588, 94, 58, 24);
    snapButton.setBounds (650, 94, 48, 24);
    shape.setBounds (702, 94, 68, 24);

    timeline.setBounds (44, 130, 728, 330);
    for (int i = 0; i < cards.size(); ++i) cards[i]->setBounds (30 + i * 127, 482, 122, 150);

    // Inspector: x 800..1140
    for (int i = 0; i < 3; ++i) tabs[i].setBounds (816 + i * 104, 100, 100, 28);
    solo.setBounds (960, 144, 92, 24);
    on.setBounds (1062, 144, 62, 24);
    for (int i = 0; i < 4; ++i) modes[i].setBounds (816 + i * 62, 180, 62, 28);
    moreModes.setBounds (1064, 180, 60, 28);
    for (int i = 0; i < 3; ++i) feels[i].setBounds (828 + i * 96, 226, 90, 24);
    hero.setBounds (875, 256, 190, 190);
    minus.setBounds (940, 410, 28, 26);
    plus.setBounds (972, 410, 28, 26);
    for (int i = 0; i < 3; ++i) macro[i].setBounds (826 + i * 104, 490, 72, 72);

    for (int i = 0; i < VocalmixProcessor::kNumPresets; ++i) presets[i].setBounds (826, 150 + i * 42, 288, 34);
    savePreset.setBounds (826, 500, 288, 34);
    loadPresetButton.setBounds (826, 540, 288, 34);
    clearFx.setBounds (826, 160, 288, 34);
    fadeShape.setBounds (826, 202, 288, 34);
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (col::background);

    // Logo y titulo
    g.setGradientFill (juce::ColourGradient (col::cyan, 30.0f, 0.0f, col::magenta, 66.0f, 0.0f, false));
    const float bars[6] = { 8, 14, 10, 18, 28, 12 };
    for (int i = 0; i < 6; ++i) g.fillRoundedRectangle (30.0f + (float) i * 6.0f, 52.0f - bars[i], 3.5f, bars[i], 1.5f);
    g.setColour (col::white);
    g.setFont (uiFont (26.0f, true));
    g.drawText ("Vocalmix Dnr V1", 76, 20, 300, 36, juce::Justification::centredLeft);

    g.setColour (col::grey);
    g.setFont (uiFont (10.0f));
    g.drawText ("OUT", 868, 28, 30, 20, juce::Justification::centredRight);
    g.setColour (col::cyan.withAlpha (0.8f));
    g.fillRect (911.0f, 49.0f, 98.0f * juce::jlimit (0.0f, 1.0f, proc.outputPeak.load()), 2.0f);
    g.setColour (col::white);
    g.setFont (uiFont (14.0f));
    g.drawText (juce::String (output.getValue(), 1) + " dB", 1016, 28, 56, 20, juce::Justification::centred);

    drawPanel (g, { 30.0f, 80.0f, 756.0f, 392.0f });
    drawPanel (g, { 800.0f, 80.0f, 340.0f, 552.0f });

    const int fx = proc.selectedFx;
    const auto& info = fxInfo (fx);
    g.setColour (col::white);
    g.setFont (uiFont (17.0f, true));

    if (tab == Edit)
    {
        g.drawText (info.name, 818, 144, 130, 24, juce::Justification::centredLeft);
        drawPanel (g, { 812.0f, 218.0f, 316.0f, 250.0f });
        g.setColour (col::white);
        g.setFont (uiFont (36.0f, true));
        g.drawText (mainText(), 875, 318, 190, 44, juce::Justification::centred);
        g.setColour (col::grey);
        g.setFont (uiFont (10.0f, true));
        const char* label = fx == vm::Demon ? "SEMITONES" : (fx == vm::Doubler ? "HAAS" : "TIME");
        g.drawText (label, 875, 364, 190, 14, juce::Justification::centred);
        const juce::String lo = info.synced ? juce::String (kDivNames[(int) info.mainMin]) : juce::String ((int) info.mainMin);
        const juce::String hi = info.synced ? juce::String (kDivNames[(int) info.mainMax]) : juce::String ((int) info.mainMax);
        g.drawText (lo, 830, 420, 50, 16, juce::Justification::centred);
        g.drawText (hi, 1062, 420, 50, 16, juce::Justification::centred);

        const char* names[3] = { info.knob1, info.knob2, "LEVEL" };
        for (int i = 0; i < 3; ++i)
        {
            const int x = 812 + i * 107;
            drawPanel (g, { (float) x, 480.0f, 100.0f, 140.0f });
            g.setColour (col::grey);
            g.setFont (uiFont (10.0f, true));
            g.drawText (names[i], x, 570, 100, 14, juce::Justification::centred);
            juce::String value = i == 2 ? juce::String (macro[i].getValue(), 1) + " dB"
                                        : juce::String (juce::roundToInt (macro[i].getValue() * 100.0)) + "%";
            if (fx == vm::Doubler && i == 0) value = juce::String (juce::roundToInt (macro[i].getValue() * 25.0)) + " ct";
            if (fx == vm::Stutter && i == 1) value = juce::String (juce::roundToInt ((macro[i].getValue() - 0.5) * 200.0)) + "%";
            g.setColour (col::white);
            g.setFont (uiFont (16.0f, true));
            g.drawText (value, x, 590, 100, 20, juce::Justification::centred);
        }
    }
    else if (tab == More)
    {
        g.setColour (col::grey);
        g.setFont (uiFont (12.0f));
        g.drawFittedText ("Draw: drag to create or edit areas of the selected effect.\n"
                          "Select: move any area. Delete removes it.\n"
                          "Split: click to cut. Eraser: drag to remove.\n"
                          "Mouse wheel: zoom. Drag the mini-map to scroll.",
                          826, 260, 288, 120, juce::Justification::topLeft, 8);
    }
}

VocalmixEditor::VocalmixEditor (VocalmixProcessor& p) : juce::AudioProcessorEditor (p), view (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (view);
    view.setBounds (0, 0, 1150, 640); // lienzo de diseno
    setResizable (true, true);
    setResizeLimits (920, 512, 1840, 1024);
    getConstrainer()->setFixedAspectRatio (1150.0 / 640.0);
    setSize (1150, 640);
}

VocalmixEditor::~VocalmixEditor() { setLookAndFeel (nullptr); }

void VocalmixEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / 1150.0f, (float) getHeight() / 640.0f);
    view.setTransform (juce::AffineTransform::scale (scale));
}
