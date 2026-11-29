#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include "DspFx.h"
#include "Params.h"

class VoxDmntProcessor : public juce::AudioProcessor
{
public:
    VoxDmntProcessor();
    ~VoxDmntProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VOX DMNT"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Presets de fabrica (Key y Scale no se tocan salvo includeKey)
    void applyPreset (int index, bool includeKey = false);

    juce::AudioProcessorValueTreeState apvts;

    // ---- datos para la interfaz (escritos por el hilo de audio, leidos por el editor)
    static constexpr int waveSize = 600;
    std::atomic<float> wave[waveSize];
    std::atomic<int>   wavePos { 0 };
    std::atomic<float> uiDetected { -1.0f };   // tono detectado (MIDI) o -1
    std::atomic<float> uiOutput   { -1.0f };   // tono corregido (MIDI) o -1
    std::atomic<float> uiTarget   { -1.0f };   // nota objetivo (MIDI) o -1
    std::atomic<int>   uiAutoKey  { -1 };      // tonalidad detectada (modo AUTO)
    std::atomic<int>   uiAutoScale { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Smooth
    {
        float v = 0.0f;
        float next (float target, float c) { v += (target - v) * c; return v; }
    };

    float P (int i) const { return raw[i]->load(); }

    double sr = 44100.0;
    double bpm = 140.0;
    int halfWindow = 750;
    std::atomic<float>* raw[vp::NUM_PARAMS] {};

    // cadena: NR -> TUNE -> R-VOX -> EQ -> COMP -> DE-ESS -> AIR -> DOUBLER -> CHORUS -> DELAY -> REVERB -> MIX -> LIMITER
    vox::NoiseRemover nr;
    vox::AutoTune tune;
    vox::RVox rvox;
    vox::Eq4 eq;
    vox::Compressor comp;
    vox::DeEsser deess;
    vox::Air air;
    vox::Doubler dbl;
    vox::Chorus chorus;
    vox::StereoDelay delay;
    vox::Reverb reverb;
    vox::Limiter limiter;

    std::vector<float> dryRing[2];
    int dryW = 0, dryDelay = 0;

    enum { B_RV, B_EQ, B_COMP, B_DS, B_AIR, B_DBL, B_CHO, B_DLY, B_VERB, NUM_B };
    Smooth bl[NUM_B];
    Smooth sDblMix, sChoMix, sDlyMix, sVerbMix, sMix, sIn, sOut, sLimGain;

    float wavePeak = 0.0f;
    int waveCount = 0, waveStep = 490;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxDmntProcessor)
};
