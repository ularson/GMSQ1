#include "PluginProcessor.h"
#include "PluginEditor.h"

TriSynthProcessor::TriSynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout()),
      params (apvts)
{
    synth.addSound (new SynthSound());

    for (int i = 0; i < kMaxVoices; ++i)
        synth.addVoice (new SynthVoice (params, i));
}

void TriSynthProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    lastMaster = params.master->load();
}

bool TriSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TriSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();

    // merge notes played on the on-screen keyboard into the incoming MIDI
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    const float master = params.master->load();
    buffer.applyGainRamp (0, buffer.getNumSamples(), lastMaster, master);
    lastMaster = master;
}

juce::AudioProcessorEditor* TriSynthProcessor::createEditor()
{
    return new TriSynthEditor (*this);
}

void TriSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TriSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TriSynthProcessor();
}
