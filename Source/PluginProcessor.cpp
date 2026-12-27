#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout VocalmixProcessor::createLayout()
{
    APVTS::ParameterLayout layout;

    auto addFloat = [&] (const juce::String& id, const juce::String& name, float lo, float hi, float def, float step = 0.0f)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                    juce::NormalisableRange<float> (lo, hi, step), def));
    };
    auto addInt = [&] (const juce::String& id, const juce::String& name, int lo, int hi, int def)
    {
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def));
    };
    auto addBool = [&] (const juce::String& id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };

    for (int i = 0; i < vm::kNumFx; ++i)
    {
        const auto& f = fxInfo (i);
        const juce::String n (f.name);
        addBool  (paramId (i, "on"),    n + " On", true);
        addFloat (paramId (i, "mix"),   n + " Mix", 0.0f, 1.0f, f.mixDefault);
        addInt   (paramId (i, "mode"),  n + " Mode", 0, f.numModes - 1, 0);
        addFloat (paramId (i, "main"),  n + " Time", f.mainMin, f.mainMax, f.mainDefault, i == vm::Doubler ? 0.1f : 1.0f);
        addInt   (paramId (i, "feel"),  n + " Feel", 0, 2, 0);
        addFloat (paramId (i, "k1"),    n + " " + f.knob1, 0.0f, 1.0f, f.k1Default);
        addFloat (paramId (i, "k2"),    n + " " + f.knob2, 0.0f, 1.0f, f.k2Default);
        addFloat (paramId (i, "level"), n + " Level", -24.0f, 12.0f, 0.0f, 0.1f);
    }

    addFloat ("output", "Output", -24.0f, 12.0f, 0.0f, 0.1f);
    addInt   ("shape",  "Fade Shape", 0, 2, 0);
    addInt   ("solo",   "Wet Solo", -1, vm::kNumFx - 1, -1);
    addBool  ("play",   "Play", false);
    addBool  ("loop",   "Loop", true);
    addBool  ("host",   "To DAW", true);
    addBool  ("snap",   "Snap", true);
    return layout;
}

VocalmixProcessor::VocalmixProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VOCALMIX", createLayout())
{
    for (int i = 0; i < vm::kNumFx; ++i)
    {
        auto p = [&] (const char* n) { return apvts.getRawParameterValue (paramId (i, n)); };
        fxPtrs[(size_t) i] = { p ("on"), p ("mix"), p ("mode"), p ("main"), p ("feel"), p ("k1"), p ("k2"), p ("level") };
    }
    pOut = apvts.getRawParameterValue ("output");
    pShape = apvts.getRawParameterValue ("shape");
    pSolo = apvts.getRawParameterValue ("solo");
    pPlay = apvts.getRawParameterValue ("play");
    pLoop = apvts.getRawParameterValue ("loop");
    pHost = apvts.getRawParameterValue ("host");
}

void VocalmixProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.prepare (sampleRate);
    outGain = vm::dbToGain (pOut->load());
    lastBin = -1;
    internalBeats = 0.0;
}

bool VocalmixProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    const auto in = l.getMainInputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void VocalmixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || num == 0) return;
    if (getTotalNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, num);

    {
        const juce::SpinLock::ScopedTryLockType lock (regionLock);
        if (lock.isLocked()) audioRegions = regions;
    }

    double bpm = 120.0, ppq = 0.0;
    int bar = 4;
    bool hostPlaying = false;

    if (auto* ph = getPlayHead())
        if (auto info = ph->getPosition())
        {
            if (auto b = info->getBpm()) bpm = *b;
            if (auto ts = info->getTimeSignature())
                bar = juce::jmax (1, juce::roundToInt (ts->numerator * 4.0 / juce::jmax (1, ts->denominator)));
            if (auto q = info->getPpqPosition()) { ppq = *q; hostPlaying = info->getIsPlaying(); }
        }

    bpm = juce::jlimit (40.0, 300.0, bpm);
    beatsPerBar = bar;
    const double loopBeats = bar * vm::kBarsInLoop;
    const double perSample = bpm / (60.0 * sr);
    const bool followHost = pHost->load() > 0.5f && hostPlaying;
    const bool running = followHost || pPlay->load() > 0.5f;
    const bool loop = pLoop->load() > 0.5f;
    const double startBeats = followHost ? ppq : internalBeats;

    vm::EngineParams params;
    params.bpm = bpm;
    params.shape = (int) pShape->load();
    params.solo = (int) pSolo->load();

    for (int i = 0; i < vm::kNumFx; ++i)
    {
        const auto& q = fxPtrs[(size_t) i];
        auto& f = params.fx[(size_t) i];
        f.on = q.on->load() > 0.5f;
        f.mix = q.mix->load();
        f.mode = (int) q.mode->load();
        f.k1 = q.k1->load();
        f.k2 = q.k2->load();
        f.levelDb = q.level->load();
        f.main = q.main->load();
        if (fxInfo (i).synced)
        {
            const int feel = (int) q.feel->load();
            const float scale = feel == 1 ? 1.5f : (feel == 2 ? 2.0f / 3.0f : 1.0f);
            f.main = kDivBeats[juce::jlimit (0, 6, juce::roundToInt (f.main))] * scale;
        }
    }

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const float outTarget = vm::dbToGain (pOut->load());
    const float smooth = 1.0f - std::exp (-1.0f / (0.010f * (float) sr));

    for (int n = 0; n < num; ++n)
    {
        const double beats = startBeats + n * perSample;
        vm::Position position;
        double wrapped = std::fmod (beats, loopBeats);
        if (wrapped < 0.0) wrapped += loopBeats;
        position.pos = juce::jmin (0.999999f, (float) (wrapped / loopBeats));
        position.active = running && beats >= 0.0 && (loop || beats < loopBeats);

        const vm::Frame in { left[n], right[n] };
        if (running)
        {
            const int bin = juce::jlimit (0, kPeaks - 1, (int) (position.pos * kPeaks));
            const float a = juce::jmax (std::abs (in.l), std::abs (in.r));
            if (bin != lastBin) { peaks[(size_t) bin] = a; lastBin = bin; }
            else if (a > peaks[(size_t) bin].load (std::memory_order_relaxed)) peaks[(size_t) bin] = a;
            if (n == num - 1) playhead = position.pos;
        }

        const auto out = engine.process (in, audioRegions, params, position);
        outGain += smooth * (outTarget - outGain);
        left[n] = out.l * outGain;
        right[n] = out.r * outGain;
    }

    if (followHost) internalBeats = ppq + num * perSample;
    else if (running) internalBeats += num * perSample;

    peakHold = juce::jmax (buffer.getMagnitude (0, num), peakHold * 0.9f);
    outputPeak = peakHold;
}

vm::RegionSet VocalmixProcessor::getRegions() const
{
    const juce::SpinLock::ScopedLockType lock (regionLock);
    return regions;
}

void VocalmixProcessor::setRegions (const vm::RegionSet& r)
{
    const juce::SpinLock::ScopedLockType lock (regionLock);
    regions = r;
}

void VocalmixProcessor::pushUndo()
{
    undoStack.push_back (getRegions());
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void VocalmixProcessor::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back (getRegions());
    setRegions (undoStack.back());
    undoStack.pop_back();
}

void VocalmixProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (getRegions());
    setRegions (redoStack.back());
    redoStack.pop_back();
}

float VocalmixProcessor::get (const juce::String& id) const
{
    return apvts.getRawParameterValue (id)->load();
}

void VocalmixProcessor::set (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

juce::String VocalmixProcessor::stateToXml()
{
    auto state = apvts.copyState();
    const auto r = getRegions();
    juce::String text;
    for (int i = 0; i < r.count; ++i)
    {
        const auto& g = r.items[(size_t) i];
        text << g.fx << "," << g.start << "," << g.end << "," << g.fadeIn << "," << g.fadeOut << ";";
    }
    state.setProperty ("regions", text, nullptr);
    state.setProperty ("selected", selectedFx, nullptr);
    if (auto xml = state.createXml()) return xml->toString();
    return {};
}

bool VocalmixProcessor::stateFromXml (const juce::String& text)
{
    auto xml = juce::parseXML (text);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType().toString())) return false;
    auto state = juce::ValueTree::fromXml (*xml);

    vm::RegionSet r;
    for (const auto& item : juce::StringArray::fromTokens (state.getProperty ("regions").toString(), ";", ""))
    {
        const auto v = juce::StringArray::fromTokens (item, ",", "");
        if (v.size() != 5) continue;
        r.add ({ juce::jlimit (0, vm::kNumFx - 1, v[0].getIntValue()),
                 v[1].getFloatValue(), v[2].getFloatValue(), v[3].getFloatValue(), v[4].getFloatValue() });
    }
    selectedFx = juce::jlimit (0, vm::kNumFx - 1, (int) state.getProperty ("selected", 0));
    apvts.replaceState (state);
    setRegions (r);
    return true;
}

void VocalmixProcessor::getStateInformation (juce::MemoryBlock& data)
{
    const auto text = stateToXml();
    data.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
}

void VocalmixProcessor::setStateInformation (const void* data, int size)
{
    stateFromXml (juce::String::fromUTF8 (static_cast<const char*> (data), size));
}

const char* VocalmixProcessor::presetName (int i)
{
    static const char* names[kNumPresets] = { "Default Init", "Modern Trap Throw", "Reggaeton Vocal Chop",
        "Dark Demon Adlibs", "Tape Stop Transition", "Wide Pop Doubler", "Glitch Stutter Hook", "Lo-Fi Phone Echo" };
    return names[juce::jlimit (0, kNumPresets - 1, i)];
}

void VocalmixProcessor::loadPreset (int index)
{
    pushUndo();
    for (int i = 0; i < vm::kNumFx; ++i)
        for (const char* n : { "on", "mix", "mode", "main", "feel", "k1", "k2", "level" })
            if (auto* p = apvts.getParameter (paramId (i, n)))
                p->setValueNotifyingHost (p->getDefaultValue());
    set ("solo", -1.0f);
    set ("shape", 0.0f);
    set ("output", 0.0f);

    vm::RegionSet r;
    // posiciones en beats sobre 16 (4 compases de 4/4)
    auto area = [&] (int fx, float from, float to, float fadeIn = 0.0f, float fadeOut = 0.0f)
    {
        r.add ({ fx, from / 16.0f, to / 16.0f, fadeIn, fadeOut });
    };
    auto p = [&] (int fx, const char* n, float v) { set (paramId (fx, n), v); };

    switch (index)
    {
        case 1: area (vm::Throw, 3, 4); area (vm::Throw, 7, 8); area (vm::Throw, 15, 16);
                p (vm::Throw, "k1", 0.55f); p (vm::Throw, "k2", 0.7f); break;
        case 2: area (vm::Stutter, 3, 4); area (vm::Stutter, 7, 8); area (vm::Stutter, 11, 12); area (vm::Reverse, 14, 16);
                p (vm::Stutter, "main", 3); p (vm::Stutter, "k1", 0.1f); break;
        case 3: area (vm::Demon, 4, 8, 0.05f, 0.05f); area (vm::Demon, 12, 16, 0.05f, 0.05f);
                area (vm::Doubler, 4, 8); p (vm::Demon, "mode", 1); p (vm::Demon, "k1", 0.6f); break;
        case 4: area (vm::Tape, 14, 16); p (vm::Tape, "main", 5); break;
        case 5: area (vm::Doubler, 0, 16); p (vm::Doubler, "mix", 0.7f); p (vm::Doubler, "k2", 1.0f); break;
        case 6: area (vm::Stutter, 6, 7); area (vm::Stutter, 7, 8); area (vm::Stutter, 14, 16, 0.3f);
                p (vm::Stutter, "main", 1); p (vm::Stutter, "mode", 2); p (vm::Stutter, "k2", 0.75f); break;
        case 7: area (vm::Throw, 3, 4); area (vm::Throw, 11, 12);
                p (vm::Throw, "mode", 3); p (vm::Throw, "main", 3); p (vm::Throw, "feel", 1); p (vm::Throw, "k1", 0.6f); break;
        default: break;
    }
    setRegions (r);
}

juce::AudioProcessorEditor* VocalmixProcessor::createEditor() { return new VocalmixEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalmixProcessor(); }
