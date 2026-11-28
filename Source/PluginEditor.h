#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class VoxContent;

// Contenedor redimensionable: la interfaz se dibuja a 1402 x 1122 y se escala.
class VoxDmntEditor : public juce::AudioProcessorEditor
{
public:
    explicit VoxDmntEditor (VoxDmntProcessor&);
    ~VoxDmntEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    VoxDmntProcessor& proc;
    std::unique_ptr<VoxContent> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxDmntEditor)
};
