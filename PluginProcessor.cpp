#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace pd
{
    void Biquad::setLowpass (double sampleRate, double freq, double q)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
        const double c = std::cos (w0), s = std::sin (w0);
        const double alpha = s / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 - c) * 0.5) / a0;
        b1 = (1.0 - c) / a0;
        b2 = b0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void Biquad::setHighpass (double sampleRate, double freq, double q)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
        const double c = std::cos (w0), s = std::sin (w0);
        const double alpha = s / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 + c) * 0.5) / a0;
        b1 = -(1.0 + c) / a0;
        b2 = b0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }
}

namespace
{
    juce::ParameterID pid (const char* id) { return juce::ParameterID (juce::String (id), 1); }

    juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
    juce::String msText (float v, int)      { return juce::String (v, 1) + " ms"; }
    juce::String widthText (float v, int)   { return juce::String (v, 2); }
    juce::String dbText (float v, int)
    {
        if (v <= -59.95f) return "-inf dB";
        return juce::String (v, 1) + " dB";
    }
    juce::String hzText (float v, int)
    {
        if (v >= 1000.0f)
            return juce::String (v / 1000.0f, v >= 10000.0f ? 0 : 1) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }

    float dbToGainOrZero (float db)
    {
        return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db);
    }

    // Butterworth 4th order = two biquads with these Q values (24 dB/oct)
    constexpr double kQ1 = 0.5411961;
    constexpr double kQ2 = 1.3065630;
}

juce::AudioProcessorValueTreeState::ParameterLayout PDelayProcessor::createLayout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::mix), "Mix",
                NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                Attr().withStringFromValueFunction (percentText)));

    layout.add (std::make_unique<AudioParameterChoice> (pid (pd::ids::mode), "Mode",
                StringArray { "Stereo", "Mono" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (pid (pd::ids::base), "Base",
                StringArray { "Musical", "Time" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (pid (pd::ids::lenLNote), "Length L (note)",
                pd::kNoteNames, pd::kDefaultNote));
    layout.add (std::make_unique<AudioParameterChoice> (pid (pd::ids::lenRNote), "Length R (note)",
                pd::kNoteNames, pd::kDefaultNote));

    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::lenLMs), "Length L (ms)",
                NormalisableRange<float> (1.0f, 2000.0f, 0.1f, 0.4f), 250.0f,
                Attr().withStringFromValueFunction (msText)));
    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::lenRMs), "Length R (ms)",
                NormalisableRange<float> (1.0f, 2000.0f, 0.1f, 0.4f), 250.0f,
                Attr().withStringFromValueFunction (msText)));

    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::feedback), "Feedback",
                NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -9.0f,
                Attr().withStringFromValueFunction (dbText)));
    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::saturation), "Saturation",
                NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                Attr().withStringFromValueFunction (percentText)));
    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::width), "Width",
                NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
                Attr().withStringFromValueFunction (widthText)));

    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::highpass), "Highpass",
                NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.3f), 20.0f,
                Attr().withStringFromValueFunction (hzText)));
    layout.add (std::make_unique<AudioParameterFloat> (pid (pd::ids::lowpass), "Lowpass",
                NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.3f), 20000.0f,
                Attr().withStringFromValueFunction (hzText)));

    return layout;
}

PDelayProcessor::PDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pMix        = apvts.getRawParameterValue (pd::ids::mix);
    pMode       = apvts.getRawParameterValue (pd::ids::mode);
    pBase       = apvts.getRawParameterValue (pd::ids::base);
    pLenLNote   = apvts.getRawParameterValue (pd::ids::lenLNote);
    pLenRNote   = apvts.getRawParameterValue (pd::ids::lenRNote);
    pLenLMs     = apvts.getRawParameterValue (pd::ids::lenLMs);
    pLenRMs     = apvts.getRawParameterValue (pd::ids::lenRMs);
    pFeedback   = apvts.getRawParameterValue (pd::ids::feedback);
    pSaturation = apvts.getRawParameterValue (pd::ids::saturation);
    pWidth      = apvts.getRawParameterValue (pd::ids::width);
    pHighpass   = apvts.getRawParameterValue (pd::ids::highpass);
    pLowpass    = apvts.getRawParameterValue (pd::ids::lowpass);
}

bool PDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void PDelayProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    // Longest delay: 1/1D (6 beats) at 30 BPM = 12 s, plus a little headroom
    bufSize = (int) std::ceil (sr * 12.5) + 4;
    writePos = 0;
    needsDelayInit = true;
    lastHp = lastLp = -1.0f;
    hpWasOn = lpWasOn = false;

    envAttack  = 1.0f - std::exp (-1.0f / (0.003f * (float) sr));
    envRelease = 1.0f - std::exp (-1.0f / (0.150f * (float) sr));

    for (auto& c : ch)
    {
        c.buf.assign ((size_t) bufSize, 0.0f);
        for (auto& f : c.hp) f.reset();
        for (auto& f : c.lp) f.reset();
        c.delay.reset (sr, 0.05);
        c.delay.setCurrentAndTargetValue (1.0f);
        c.inE = c.outE = 0.0f;
    }

    mixS.reset (sr, 0.02);   mixS.setCurrentAndTargetValue (pMix->load() * 0.01f);
    fbS.reset (sr, 0.02);    fbS.setCurrentAndTargetValue (dbToGainOrZero (pFeedback->load()));
    satS.reset (sr, 0.03);   satS.setCurrentAndTargetValue (pSaturation->load() * 0.01f);
    widthS.reset (sr, 0.02); widthS.setCurrentAndTargetValue (pWidth->load());
}

inline float PDelayProcessor::saturate (Channel& c, float x, float sat)
{
    if (sat <= 0.0005f)
        return x;

    // Fade the effect in over the first part of the slider so 0 % is exactly clean
    const float amount = juce::jmin (1.0f, sat * 8.0f);
    const float drive = 1.0f + sat * 11.0f;
    const float y = std::tanh (x * drive);

    // Auto gain: keep the loudness of the saturated signal matched to the input
    const float xx = x * x, yy = y * y;
    c.inE  += (xx > c.inE  ? envAttack : envRelease) * (xx - c.inE);
    c.outE += (yy > c.outE ? envAttack : envRelease) * (yy - c.outE);

    float g = std::sqrt ((c.inE + 1.0e-9f) / (c.outE + 1.0e-9f));
    g = juce::jlimit (0.05f, 8.0f, g);

    const float sy = y * g;
    return x + (sy - x) * amount;
}

void PDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumChannels() < 2 || bufSize == 0)
        return;

    const int numSamples = buffer.getNumSamples();

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;
    bpm = juce::jlimit (30.0, 999.0, bpm);

    const bool mono = pMode->load() > 0.5f;
    const bool timeBase = pBase->load() > 0.5f;

    auto delaySamplesFor = [&] (std::atomic<float>* note, std::atomic<float>* ms) -> float
    {
        double s;
        if (timeBase)
        {
            s = (double) ms->load() * 0.001 * sr;
        }
        else
        {
            const int idx = juce::jlimit (0, pd::kNumNotes - 1, (int) std::lround (note->load()));
            s = (60.0 / bpm) * (double) pd::kNoteQuarters[idx] * sr;
        }
        return (float) juce::jlimit (1.0, (double) (bufSize - 2), s);
    };

    const float dL = delaySamplesFor (pLenLNote, pLenLMs);
    const float dR = mono ? dL : delaySamplesFor (pLenRNote, pLenRMs);

    if (needsDelayInit)
    {
        ch[0].delay.setCurrentAndTargetValue (dL);
        ch[1].delay.setCurrentAndTargetValue (dR);
        needsDelayInit = false;
    }
    else
    {
        ch[0].delay.setTargetValue (dL);
        ch[1].delay.setTargetValue (dR);
    }

    // EQ (24 dB/oct high and low pass), bypassed at the extremes
    const float hpFreq = juce::jlimit (20.0f, 20000.0f, pHighpass->load());
    const float lpFreq = juce::jlimit (20.0f, 20000.0f, pLowpass->load());
    const bool hpOn = hpFreq > 20.5f;
    const bool lpOn = lpFreq < 19990.0f;
    const double nyq = sr * 0.45;

    if (hpOn)
    {
        if (! hpWasOn) { for (auto& c : ch) for (auto& f : c.hp) f.reset(); lastHp = -1.0f; }
        if (hpFreq != lastHp)
        {
            for (auto& c : ch)
            {
                c.hp[0].setHighpass (sr, juce::jmin ((double) hpFreq, nyq), kQ1);
                c.hp[1].setHighpass (sr, juce::jmin ((double) hpFreq, nyq), kQ2);
            }
            lastHp = hpFreq;
        }
    }
    hpWasOn = hpOn;

    if (lpOn)
    {
        if (! lpWasOn) { for (auto& c : ch) for (auto& f : c.lp) f.reset(); lastLp = -1.0f; }
        if (lpFreq != lastLp)
        {
            for (auto& c : ch)
            {
                c.lp[0].setLowpass (sr, juce::jmin ((double) lpFreq, nyq), kQ1);
                c.lp[1].setLowpass (sr, juce::jmin ((double) lpFreq, nyq), kQ2);
            }
            lastLp = lpFreq;
        }
    }
    lpWasOn = lpOn;

    mixS.setTargetValue (pMix->load() * 0.01f);
    fbS.setTargetValue (dbToGainOrZero (pFeedback->load()));
    satS.setTargetValue (pSaturation->load() * 0.01f);
    widthS.setTargetValue (pWidth->load());

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    constexpr float halfPi = 1.57079633f;

    for (int s = 0; s < numSamples; ++s)
    {
        const float dryL = l[s];
        const float dryR = r[s];

        float in[2] = { dryL, dryR };
        if (mono)
            in[0] = in[1] = 0.5f * (dryL + dryR);

        const float mixV = mixS.getNextValue();
        const float fb   = fbS.getNextValue();
        const float sat  = satS.getNextValue();
        const float wid  = widthS.getNextValue();

        float wet[2];

        for (int c = 0; c < 2; ++c)
        {
            auto& C = ch[c];
            const float d = C.delay.getNextValue();

            float rp = (float) writePos - d;
            if (rp < 0.0f) rp += (float) bufSize;
            int i0 = (int) rp;
            const float fr = rp - (float) i0;
            if (i0 >= bufSize) i0 -= bufSize;
            int i1 = i0 + 1;
            if (i1 >= bufSize) i1 = 0;

            float x = C.buf[(size_t) i0] * (1.0f - fr) + C.buf[(size_t) i1] * fr;

            if (hpOn) x = C.hp[1].process (C.hp[0].process (x));
            if (lpOn) x = C.lp[1].process (C.lp[0].process (x));

            x = saturate (C, x, sat);

            C.buf[(size_t) writePos] = in[c] + x * fb;
            wet[c] = x;
        }

        if (++writePos >= bufSize)
            writePos = 0;

        float wL = wet[0], wR = wet[1];
        if (! mono)
        {
            const float mid  = 0.5f * (wet[0] + wet[1]);
            const float side = 0.5f * (wet[0] - wet[1]) * juce::jmax (0.0f, 1.0f + wid);
            wL = mid + side;
            wR = mid - side;
        }

        const float dryG = std::cos (mixV * halfPi);
        const float wetG = std::sin (mixV * halfPi);

        l[s] = dryL * dryG + wL * wetG;
        r[s] = dryR * dryG + wR * wetG;
    }
}

juce::AudioProcessorEditor* PDelayProcessor::createEditor()
{
    return new PDelayEditor (*this);
}

void PDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PDelayProcessor();
}
