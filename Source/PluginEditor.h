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

private:
    class Background;
    class Live;

    void timerCallback() override;
    void commitName();

    PpmVuProcessor& proc;
    std::unique_ptr<Background> background;
    std::unique_ptr<Live> live;
    juce::TextEditor nameBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PpmVuEditor)
};
