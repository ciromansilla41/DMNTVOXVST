#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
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

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Smooth
    {
        float v = 0.0f;
        float next (float target, float c) { v += (target - v) * c; return v; }
    };

    float P (int i) const { return raw[i]->load(); }

    double sr = 44100.0;
    std::atomic<float>* raw[vp::NUM_PARAMS] {};

    // modulos
    vox::PitchShifter shifter[2];
    vox::PitchDetector detector;
    vox::Gate gate;
    vox::Biquad hp[2], mud[2], air[2];
    vox::Compressor comp;
    vox::DeEsser deess;
    vox::TiltLowpass toneLp[2];
    vox::ModDelay voices[2][2];
    vox::StereoDelay delay;
    vox::Reverb reverb;
    vox::Limiter limiter;

    // estado de afinacion
    float corrTarget = 0.0f, corrSm = 0.0f, shiftSm = 0.0f;
    int unvoicedHops = 0;

    Smooth blend[vp::numModules];
    Smooth sDrive, sDouble, sDlyMix, sVerbMix, sLimGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxDmntProcessor)
};
