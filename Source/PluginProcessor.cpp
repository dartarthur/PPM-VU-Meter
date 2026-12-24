#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr const char* kGainId = "gain";

    // Second-order VU movement: damping 0.8 gives 1.5 % overshoot, and this natural
    // frequency makes the step response cross 99 % after 300 ms.
    constexpr double kVuZeta  = 0.8;
    constexpr double kVuOmega = 13.102;
    constexpr double kPi      = 3.14159265358979323846;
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
        juce::NormalisableRange<float> (-Calib::gainRangeDb, Calib::gainRangeDb, 0.1f), 0.0f,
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

    vuDt = 1.0 / sampleRate;
    vuK  = kVuOmega * kVuOmega;
    vuC  = 2.0 * kVuZeta * kVuOmega;

    ppmEnv = 0.0f;
    vuY = vuV = 0.0;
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
    float env = ppmEnv;
    double y = vuY, v = vuV;
    const double vuScale = kPi / 2.0;   // mean of |sine| -> peak of the sine

    for (int i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            x = juce::jmax (x, std::abs (buffer.getReadPointer (ch)[i]));

        if (x > env) env += (x - env) * ppmAttackCoef;
        else         env *= ppmReleaseCoef;

        // VU movement: y'' = w^2 (in - y) - 2 z w y'
        const double in = (double) x * vuScale;
        v += (vuK * (in - y) - vuC * v) * vuDt;
        y += v * vuDt;
    }

    if (! std::isfinite (env)) env = 0.0f;
    if (! std::isfinite (y) || ! std::isfinite (v)) { y = 0.0; v = 0.0; }
    ppmEnv = env;
    vuY = y;
    vuV = v;

    // +0.22 dB: the attack lag makes a steady 1 kHz tone read that much below its peak
    const float ppmDbu = env > 1.0e-6f ? juce::Decibels::gainToDecibels (env) + Calib::dbuOffsetFromDbfs + 0.22f : Calib::minDb;
    const float vuDbu  = y > 1.0e-6 ? juce::Decibels::gainToDecibels ((float) y) + Calib::dbuOffsetFromDbfs : Calib::minDb;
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
    db = juce::jlimit (-Calib::gainRangeDb, Calib::gainRangeDb, db);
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

int PpmVuProcessor::resetMaxAll()
{
    std::vector<PpmVuProcessor*> copy;
    {
        const juce::ScopedLock sl (registryLock());
        copy = registry();
    }
    for (auto* p : copy)
        p->resetMax();
    return (int) copy.size();
}

int PpmVuProcessor::resetGainAll()
{
    std::vector<PpmVuProcessor*> copy;
    {
        const juce::ScopedLock sl (registryLock());
        copy = registry();
    }
    for (auto* p : copy)
        p->resetGain();
    return (int) copy.size();
}

// ---------------------------------------------------------------- track name

juce::String PpmVuProcessor::getTrackName() const
{
    const juce::ScopedLock sl (nameLock);
    return trackName;
}

void PpmVuProcessor::setTrackName (const juce::String& newName)
{
    const juce::ScopedLock sl (nameLock);
    trackName = newName;
}

// ---------------------------------------------------------------- state

void PpmVuProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("trackName", getTrackName(), nullptr);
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
            setTrackName (state.getProperty ("trackName", "").toString());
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
