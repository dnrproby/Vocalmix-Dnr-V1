#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"

// Informacion fija de cada efecto
struct FxInfo
{
    const char* name;
    juce::uint32 colour;
    const char* modes[5];
    int numModes;
    const char* knob1;
    const char* knob2;
    float mainMin, mainMax, mainDefault, k1Default, k2Default, mixDefault;
    bool synced; // true: el dial central es un indice de division
};

// Para efectos sincronizados "main" es el indice en esta tabla (en beats)
constexpr float kDivBeats[] = { 0.0625f, 0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
constexpr const char* kDivNames[] = { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1/1" };

inline const FxInfo& fxInfo (int i)
{
    static const FxInfo info[vm::kNumFx] = {
        { "THROW",   0xff00e5ff, { "TAPE", "ANALOG", "DIGITAL", "PHONE", "LO-FI" }, 5, "ECHOES", "SPACE",  2, 6, 4, 0.45f, 0.25f, 1.0f, true },
        { "REVERSE", 0xffff2a85, { "CLEAN", "DARK", "BRIGHT", "", "" },             3, "FADE",   "TONE",   3, 6, 4, 0.20f, 0.80f, 0.8f, true },
        { "STUTTER", 0xff39ff14, { "GATE", "SMOOTH", "ALTERNATE", "", "" },         3, "DECAY",  "PITCH",  0, 4, 2, 0.20f, 0.50f, 1.0f, true },
        { "TAPE",    0xff9d4edd, { "BRAKE", "VINYL", "SPIN", "", "" },              3, "BRAKE",  "WARBLE", 3, 6, 5, 0.35f, 0.20f, 1.0f, true },
        { "DEMON",   0xff00bbf9, { "DEEP", "GROWL", "ROBOT", "", "" },              3, "GROWL",  "DARK",  -12, 12, -12, 0.35f, 0.40f, 1.0f, false },
        { "DOUBLER", 0xfff72585, { "WIDE", "TIGHT", "CHORUS", "", "" },             3, "DETUNE", "SPREAD", 10, 30, 18, 0.48f, 0.80f, 0.5f, false } };
    return info[i];
}

inline juce::String paramId (int fx, const char* name) { return "fx" + juce::String (fx) + "_" + name; }

class VocalmixProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kPeaks = 1024;
    static constexpr int kNumPresets = 8;

    VocalmixProcessor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Vocalmix Dnr V1"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Regiones (hilo de interfaz)
    vm::RegionSet getRegions() const;
    void setRegions (const vm::RegionSet&);
    void pushUndo();
    void undo();
    void redo();

    float get (const juce::String& id) const;
    void set (const juce::String& id, float realValue);

    static const char* presetName (int);
    void loadPreset (int);
    juce::String stateToXml();
    bool stateFromXml (const juce::String&);

    juce::AudioProcessorValueTreeState apvts;

    // Datos para la interfaz (sin bloqueos)
    std::array<std::atomic<float>, kPeaks> peaks {};
    std::atomic<float> playhead { 0.0f }, outputPeak { 0.0f };
    std::atomic<int> beatsPerBar { 4 };
    int selectedFx = 0;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    vm::Engine engine;
    mutable juce::SpinLock regionLock;
    vm::RegionSet regions, audioRegions;
    std::vector<vm::RegionSet> undoStack, redoStack;

    struct FxPtrs { std::atomic<float>* on, *mix, *mode, *main, *feel, *k1, *k2, *level; };
    std::array<FxPtrs, vm::kNumFx> fxPtrs {};
    std::atomic<float>* pOut = nullptr, *pShape = nullptr, *pSolo = nullptr,
                      *pPlay = nullptr, *pLoop = nullptr, *pHost = nullptr;

    double internalBeats = 0.0, sr = 44100.0;
    float outGain = 1.0f, peakHold = 0.0f;
    int lastBin = -1;
};
