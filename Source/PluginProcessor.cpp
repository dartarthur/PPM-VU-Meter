#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr const char* kGainId = "gain";
}

juce::CriticalSection& PpmVuProcessor::registryLock()
{
    static juce::CriticalSection cs;
    return cs;
}

std::vector<PpmVuProcessor*>& PpmVuProcessor::registry()
{
    static std::vector<PpmVuProcessor*> r;
    return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout PpmVuProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kGainId, 1 }, "Gain",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

PpmVuProcessor::PpmVuProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    gainParam = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (kGainId));

    const juce::ScopedLock sl (registryLock());
    registry().push_back (this);
}

PpmVuProcessor::~PpmVuProcessor()
{
    const juce::ScopedLock sl (registryLock());
    auto& r = registry();
    r.erase (std::remove (r.begin(), r.end(), this), r.end());
}

bool PpmVuProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void PpmVuProcessor::prepareToPlay (double sampleRate, int)
{
    const float fs = (float) sampleRate;

    // IEC 60268-10 Type IIa: a 10 ms tone burst reads about -2 dB below the steady value;
    // the return is 24 dB in 2.8 s. The attack acts on the rectified signal, so the time
    // constant is tuned with a model: 3 ms gives -2.2 dB for a 10 ms burst.
    const float tauAttack = 0.003f;
    ppmAttackCoef  = 1.0f - std::exp (-1.0f / (tauAttack * fs));
    const float releaseDbPerSec = 24.0f / 2.8f;
    ppmReleaseCoef = std::pow (10.0f, -releaseDbPerSec / 20.0f / fs);

    // VU: 99 % in 300 ms  ->  tau of about 65 ms
    vuCoef = 1.0f - std::exp (-1.0f / (0.065f * fs));

    ppmEnv = 0.0f;
    vuEnv = 0.0f;
    ppmPreDbu.store (Calib::minDb);
    vuPreDbu.store (Calib::minDb);
    lastGainLin = juce::Decibels::decibelsToGain (getGainDb());
}

void PpmVuProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int n = buffer.getNumSamples();

    // Meters read the signal BEFORE the gain; the UI adds the gain (the meters are linear).
    // Channels are linked: the louder one counts.
    float env = ppmEnv, vu = vuEnv;
    const float vuScale = 1.1107f;   // mean-abs -> RMS for a sine (pi / (2 sqrt 2))

    for (int i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            x = juce::jmax (x, std::abs (buffer.getReadPointer (ch)[i]));

        if (x > env) env += (x - env) * ppmAttackCoef;
        else         env *= ppmReleaseCoef;

        vu += (x * vuScale - vu) * vuCoef;
    }

    if (! std::isfinite (env)) env = 0.0f;
    if (! std::isfinite (vu))  vu = 0.0f;
    ppmEnv = env;
    vuEnv = vu;

    // +0.22 dB: the attack lag makes a steady 1 kHz tone read that much below its peak
    const float ppmDbu = env > 1.0e-6f ? juce::Decibels::gainToDecibels (env) + Calib::dbuOffsetFromDbfs + 0.22f : Calib::minDb;
    const float vuDbu  = vu  > 1.0e-6f ? juce::Decibels::gainToDecibels (vu)  + Calib::dbuOffsetFromDbfs : Calib::minDb;
    ppmPreDbu.store (ppmDbu);
    vuPreDbu.store (vuDbu);
    if (ppmDbu > maxPreDbu.load())
        maxPreDbu.store (ppmDbu);

    // Gain (ramped over the block to avoid zipper noise)
    const float g = juce::Decibels::decibelsToGain (getGainDb());
    buffer.applyGainRamp (0, n, lastGainLin, g);
    lastGainLin = g;
}

void PpmVuProcessor::setGainDb (float db)
{
    db = juce::jlimit (-24.0f, 24.0f, db);
    gainParam->beginChangeGesture();
    gainParam->setValueNotifyingHost (gainParam->convertTo0to1 (db));
    gainParam->endChangeGesture();
}

bool PpmVuProcessor::autoGain()
{
    const float mx = maxPreDbu.load();
    if (mx < -60.0f)
        return false;
    setGainDb (std::round ((Calib::autoTargetDbu - mx) * 10.0f) / 10.0f);
    return true;
}

int PpmVuProcessor::autoGainAll()
{
    std::vector<PpmVuProcessor*> copy;
    {
        const juce::ScopedLock sl (registryLock());
        copy = registry();
    }
    int count = 0;
    for (auto* p : copy)
        if (p->autoGain())
            ++count;
    return count;
}

// ---------------------------------------------------------------- track name

void PpmVuProcessor::updateTrackProperties (const TrackProperties& properties)
{
    if (properties.name.isNotEmpty())
    {
        const juce::ScopedLock sl (nameLock);
        dawName = properties.name;
    }
}

juce::String PpmVuProcessor::getDisplayName() const
{
    const juce::ScopedLock sl (nameLock);
    return manual ? manualName : dawName;
}

bool PpmVuProcessor::isManualName() const
{
    const juce::ScopedLock sl (nameLock);
    return manual;
}

void PpmVuProcessor::setManualName (const juce::String& newName)
{
    const juce::ScopedLock sl (nameLock);
    if (newName.trim().isEmpty())
    {
        manual = false;
        return;
    }
    manualName = newName;
    manual = true;
}

void PpmVuProcessor::useDawName()
{
    const juce::ScopedLock sl (nameLock);
    manual = false;
}

// ---------------------------------------------------------------- state

void PpmVuProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (nameLock);
        state.setProperty ("manual", manual, nullptr);
        state.setProperty ("manualName", manualName, nullptr);
    }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PpmVuProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid())
        {
            {
                const juce::ScopedLock sl (nameLock);
                manual = (bool) state.getProperty ("manual", false);
                manualName = state.getProperty ("manualName", "").toString();
            }
            apvts.replaceState (state);
        }
    }
}

juce::AudioProcessorEditor* PpmVuProcessor::createEditor()
{
    return new PpmVuEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PpmVuProcessor();
}
