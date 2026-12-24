#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

// Calibration:
//   PPM  : IEC 60268-10 Type IIa (BBC PPM 4). 0 dBu = PPM 4 = -18 dBFS, +16 dBu = -2 dBFS.
//   VU   : 0 VU = +4 dBu = -14 dBFS. A steady sine whose peak is -14 dBFS reads 0 VU, which is
//          also +4 dBu on the PPM, so both meters agree on steady tones.
namespace Calib
{
    constexpr float dbuOffsetFromDbfs = 18.0f;   // dBu = dBFS + 18
    constexpr float vuRefDbu          = 4.0f;    // 0 VU
    constexpr float autoTargetDbu     = 16.0f;   // Auto target for the PPM peak
    constexpr float gainRangeDb       = 12.0f;   // Gain: -12 .. +12 dB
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

    // ---- parameters
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioParameterFloat* gainParam = nullptr;   // dB, -12 .. +12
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

    // ---- "Reset All": every instance in this process, returns how many instances there are
    static int resetMaxAll();        // clears the PPM Max hold
    static int resetGainAll();       // Gain back to 0 dB

    // ---- track name (typed by the user, saved with the project)
    juce::String getTrackName() const;
    void setTrackName (const juce::String& newName);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // IEC IIa PPM
    float ppmAttackCoef = 0.0f, ppmReleaseCoef = 0.0f;
    float ppmEnv = 0.0f;

    // VU: second-order movement, 99 % in 300 ms, about 1.5 % overshoot (ANSI C16.5 / IEC 60268-17)
    double vuK = 0.0, vuC = 0.0, vuDt = 0.0;
    double vuY = 0.0, vuV = 0.0;

    std::atomic<float> ppmPreDbu { Calib::minDb };
    std::atomic<float> maxPreDbu { Calib::minDb };
    std::atomic<float> vuPreDbu  { Calib::minDb };

    float lastGainLin = 1.0f;

    mutable juce::CriticalSection nameLock;
    juce::String trackName;

    static juce::CriticalSection& registryLock();
    static std::vector<PpmVuProcessor*>& registry();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PpmVuProcessor)
};
