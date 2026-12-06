#include "PluginProcessor.h"
#include "PluginEditor.h"

GmSq1Processor::GmSq1Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout()),
      params (apvts)
{
    synth.addSound (new SynthSound());

    for (int i = 0; i < kMaxVoices; ++i)
        synth.addVoice (new SynthVoice (params, i, lfoClock));
}

void GmSq1Processor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    arp.prepare (sampleRate);
    lastMaster = params.master->load();
}

bool GmSq1Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GmSq1Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();

    // arpeggiator: rewrites the incoming MIDI (pass-through when it is off)
    Arpeggiator::Settings a;
    a.enabled = params.arpOn->load() > 0.5f;
    a.mode    = (int) params.arpMode->load();
    a.octaves = (int) params.arpOctaves->load();
    a.beats   = arpRateBeats ((int) params.arpRate->load());
    a.gate    = params.arpGate->load();
    a.bpm     = params.arpTempo->load();

    if (params.arpSync->load() > 0.5f)           // follow the host tempo when there is one
        if (auto* ph = getPlayHead())
            if (auto position = ph->getPosition())
                if (auto bpm = position->getBpm())
                    a.bpm = *bpm;

    arp.process (midi, buffer.getNumSamples(), a);

    // Mono + Legato = Minimoog-style single voice with last-note priority
    // With Mono on, the Voices setting becomes the number of unison voices (detuned except the first)
    synth.setMode (params.mono->load() > 0.5f, params.legato->load() > 0.5f, (int) params.voices->load());

    // advance the free-running LFO clock (voices use it when an LFO's Reset is off)
    {
        const double sr = juce::jmax (1.0, getSampleRate());
        for (size_t l = 0; l < (size_t) kNumLfos; ++l)
        {
            const double ph = (double) lfoClock.phase[l]
                            + (double) params.lfo[l].rate->load() * (double) buffer.getNumSamples() / sr;
            lfoClock.phase[l] = (float) (ph - std::floor (ph));
        }
    }

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    const float master = params.master->load();
    buffer.applyGainRamp (0, buffer.getNumSamples(), lastMaster, master);
    lastMaster = master;
}

juce::AudioProcessorEditor* GmSq1Processor::createEditor()
{
    return new GmSq1Editor (*this);
}

void GmSq1Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GmSq1Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GmSq1Processor();
}
