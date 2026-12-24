#pragma once

#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

class PpmVuEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit PpmVuEditor (PpmVuProcessor&);
    ~PpmVuEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    // No component takes the keyboard focus by itself: only a click on the name field does.
    std::unique_ptr<juce::ComponentTraverser> createFocusTraverser() override;

private:
    class Background;
    class Live;

    void timerCallback() override;
    void commitName();

    PpmVuProcessor& proc;
    std::unique_ptr<Background> background;
    std::unique_ptr<Live> live;
    juce::TextEditor nameBox;
    juce::TooltipWindow tooltipWindow { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PpmVuEditor)
};
