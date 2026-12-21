#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

// Calibration:
//   PPM  : IEC 60268-10 Type IIa (BBC PPM 4). 0 dBu = PPM 4 = -18 dBFS, +16 dBu = -2 dBFS.
//   VU   : 0 VU = +4 dBu = -14 dBFS.
namespace Calib
{
    constexpr float dbuOffsetFromDbfs = 18.0f;   // dBu = dBFS + 18
    constexpr float vuRefDbu          = 4.0f;    // 0 VU
    constexpr float autoTargetDbu     = 16.0f;   // Auto target for the PPM peak
    constexpr float minDb             = -120.0f;
}

class PpmVuProcessor : public juce::AudioProcessor
{
public:
    PpmVuProcessor();
    ~PpmVuProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PPM VU Meter"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void updateTrackProperties (const TrackProperties& properties) override;

    // ---- parameters
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioParameterFloat* gainParam = nullptr;   // dB, -24 .. +24
    float getGainDb() const { return gainParam->get(); }
    void  setGainDb (float db);
    void  resetGain() { setGainDb (0.0f); }

    // ---- meters (pre-gain values; the UI adds the current gain)
    float getPpmPreDbu() const  { return ppmPreDbu.load(); }
    float getMaxPreDbu() const  { return maxPreDbu.load(); }
    float getVuPreDbu() const   { return vuPreDbu.load(); }
    void  resetMax()            { maxPreDbu.store (Calib::minDb); }

    // ---- auto gain
    bool autoGain();                 // this instance, false if no signal was seen yet
    static int autoGainAll();        // every instance in this process, returns how many were set

    // ---- track name
    juce::String getDisplayName() const;
    bool  isManualName() const;
    void  setManualName (const juce::String& newName);
    void  useDawName();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // IEC IIa PPM
    float ppmAttackCoef = 0.0f, ppmReleaseCoef = 0.0f;
    float ppmEnv = 0.0f;
    // VU (300 ms)
    float vuCoef = 0.0f;
    float vuEnv = 0.0f;

    std::atomic<float> ppmPreDbu { Calib::minDb };
    std::atomic<float> maxPreDbu { Calib::minDb };
    std::atomic<float> vuPreDbu  { Calib::minDb };

    float lastGainLin = 1.0f;

    mutable juce::CriticalSection nameLock;
    juce::String dawName { "Track" };
    juce::String manualName;
    bool manual = false;

    static juce::CriticalSection& registryLock();
    static std::vector<PpmVuProcessor*>& registry();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PpmVuProcessor)
};
