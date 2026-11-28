#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Look "jarabe oscuro": violeta profundo, brillo magenta, perillas con arco luminoso.
class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

class VoxDmntEditor : public juce::AudioProcessorEditor
{
public:
    explicit VoxDmntEditor (VoxDmntProcessor&);
    ~VoxDmntEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    VoxDmntProcessor& proc;
    VoxLookAndFeel laf;

    juce::Slider knobs[vp::NUM_PARAMS];
    juce::ToggleButton toggles[vp::NUM_PARAMS];
    juce::ComboBox combos[vp::NUM_PARAMS];
    std::unique_ptr<APVTS::SliderAttachment> sliderAtt[vp::NUM_PARAMS];
    std::unique_ptr<APVTS::ButtonAttachment> buttonAtt[vp::NUM_PARAMS];
    std::unique_ptr<APVTS::ComboBoxAttachment> comboAtt[vp::NUM_PARAMS];

    juce::Rectangle<int> panelBounds[vp::numModules];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxDmntEditor)
};
