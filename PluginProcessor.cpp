#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout BalloonCatAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "drive", 1 }, "Drive",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.3f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "power", 1 }, "Cat Mode", true));

    return { params.begin(), params.end() };
}

BalloonCatAudioProcessor::BalloonCatAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    driveParam = apvts.getRawParameterValue ("drive");
    powerParam = apvts.getRawParameterValue ("power");
}

bool BalloonCatAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void BalloonCatAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (1, samplesPerBlock);

    oversampler.initProcessing ((size_t) maxBlock);
    oversampler.reset();

    const int latency = (int) std::round (oversampler.getLatencyInSamples());
    setLatencySamples (latency);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    dryDelay.prepare (spec);
    dryDelay.setDelay ((float) latency);
    dryDelay.reset();

    dryBuffer.setSize (2, maxBlock);
    dryBuffer.clear();

    driveSmooth.reset (sampleRate * 2.0, 0.03);
    driveSmooth.setCurrentAndTargetValue (driveParam->load());

    mixSmooth.reset (sampleRate, 0.02);
    mixSmooth.setCurrentAndTargetValue (powerParam->load() > 0.5f ? 1.0f : 0.0f);

    // DC blocker around 15 Hz
    dcR = 1.0f - (juce::MathConstants<float>::twoPi * 15.0f / (float) sampleRate);
    dcR = juce::jlimit (0.9f, 0.9999f, dcR);
    for (int i = 0; i < 2; ++i) { dcX[i] = 0.0f; dcY[i] = 0.0f; }
}

void BalloonCatAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    driveSmooth.setTargetValue (driveParam->load());
    mixSmooth.setTargetValue (powerParam->load() > 0.5f ? 1.0f : 0.0f);

    for (int s = 0; s < n; s += maxBlock)
        processChunk (buffer, s, juce::jmin (maxBlock, n - s));
}

void BalloonCatAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int len)
{
    juce::dsp::AudioBlock<float> full (buffer);
    auto block = full.getSubBlock ((size_t) start, (size_t) len);
    const int numCh = juce::jmin (2, (int) block.getNumChannels());

    // 1) Keep a latency-aligned dry copy
    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* src = buffer.getReadPointer (ch, start);
        float* d = dryBuffer.getWritePointer (ch);
        for (int i = 0; i < len; ++i)
        {
            dryDelay.pushSample (ch, src[i]);
            d[i] = dryDelay.popSample (ch);
        }
    }

    // 2) Distortion at 2x oversampling
    auto up = oversampler.processSamplesUp (block);
    const size_t upN = up.getNumSamples();

    float* ptr[2] { nullptr, nullptr };
    for (int ch = 0; ch < numCh; ++ch)
        ptr[ch] = up.getChannelPointer ((size_t) ch);

    for (size_t i = 0; i < upN; ++i)
    {
        const float d = driveSmooth.getNextValue();
        const float pre  = std::exp (d * 4.8354f);          // 0..+42 dB
        const float post = std::exp (-d * 1.3815f);         // 0..-12 dB make-up
        const float bias = 0.08f + 0.25f * d;                // asymmetry = even harmonics
        const float biasOffset = std::tanh (bias);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float x = ptr[ch][i] * pre;
            ptr[ch][i] = (std::tanh (x + bias) - biasOffset) * post;
        }
    }

    oversampler.processSamplesDown (block);

    // 3) DC block, bypass crossfade, meter
    float peak = 0.0f;
    for (int i = 0; i < len; ++i)
    {
        const float m = mixSmooth.getNextValue();

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* w = buffer.getWritePointer (ch, start);
            const float x = w[i];
            const float y = x - dcX[ch] + dcR * dcY[ch];
            dcX[ch] = x;
            dcY[ch] = y;

            const float out = dryBuffer.getSample (ch, i) * (1.0f - m) + y * m;
            w[i] = out;
            peak = juce::jmax (peak, std::abs (out));
        }
    }

    const float prev = outLevel.load();
    if (peak > prev)
        outLevel.store (peak);
}

juce::AudioProcessorEditor* BalloonCatAudioProcessor::createEditor()
{
    return new BalloonCatAudioProcessorEditor (*this);
}

void BalloonCatAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BalloonCatAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BalloonCatAudioProcessor();
}
