#include "SynthVoice.h"

//==============================================================================
void SynthVoice::setCurrentPlaybackSampleRate (double newRate)
{
    juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);

    for (auto& e : env)
        e.setSampleRate (newRate);

    const juce::dsp::ProcessSpec spec { newRate, 512u, 1u };
    for (auto& f : filter)
        f.prepare (spec);
}

//==============================================================================
void SynthVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int pitchWheel)
{
    noteHz       = (float) juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    noteVelocity = velocity;
    keyTrack     = (float) (midiNoteNumber - 60) / 60.0f;
    bendNorm     = ((float) pitchWheel - 8192.0f) / 8192.0f;

    for (auto& o : osc) o.reset();
    fmOsc.reset();
    for (auto& l : lfo) l.reset();
    for (auto& f : filter) f.reset();

    lfoValue.fill (0.0f);
    envValue.fill (0.0f);

    updateControlRate();   // make sure ADSR params are valid before noteOn

    for (auto& e : env)
        e.noteOn();
}

void SynthVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        for (auto& e : env)
            e.noteOff();
    }
    else
    {
        for (auto& e : env)
            e.reset();

        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int newValue)
{
    bendNorm = ((float) newValue - 8192.0f) / 8192.0f;
}

void SynthVoice::controllerMoved (int controllerNumber, int newValue)
{
    if (controllerNumber == 1)   // mod wheel
        modWheel = (float) newValue / 127.0f;
}

//==============================================================================
void SynthVoice::updateControlRate()
{
    const double sr = getSampleRate();

    // ---- Envelopes ----------------------------------------------------------
    for (size_t e = 0; e < (size_t) kNumEnvs; ++e)
    {
        const auto& p = params.env[e];
        env[e].setParameters ({ p.attack->load(), p.decay->load(), p.sustain->load(), p.release->load() });
    }

    // ---- LFOs ----------------------------------------------------------------
    for (size_t l = 0; l < (size_t) kNumLfos; ++l)
    {
        lfo[l].setRate (params.lfo[l].rate->load(), sr);
        lfoShape[l] = (int) params.lfo[l].shape->load();
    }

    // ---- Modulation matrix ---------------------------------------------------
    for (size_t s = 0; s < (size_t) kNumSlots; ++s)
    {
        matrix.slots[s].source = (int) params.slot[s].source->load();
        matrix.slots[s].dest   = (int) params.slot[s].dest->load();
        matrix.slots[s].amount = params.slot[s].amount->load();
    }

    std::array<float, NumSources> sources {};
    sources[SrcLfo1]     = lfoValue[0];
    sources[SrcLfo2]     = lfoValue[1];
    sources[SrcEnv2]     = envValue[1];
    sources[SrcEnv3]     = envValue[2];
    sources[SrcVelocity] = noteVelocity;
    sources[SrcKeyTrack] = keyTrack;
    sources[SrcModWheel] = modWheel;

    matrix.process (sources);

    // ---- Pitch bend (separate up / down range in semitones) ---------------------
    const float bendSemis = bendNorm * (bendNorm >= 0.0f ? params.bendUp->load()
                                                         : params.bendDown->load());

    // ---- Oscillators: pitch / pulse width / level / pan --------------------------
    for (size_t o = 0; o < (size_t) kNumOscs; ++o)
    {
        const auto& p = params.osc[o];
        const int oi = (int) o;

        oscWave[o] = (int) p.wave->load();

        const float semis = p.octave->load() * 12.0f
                          + p.semi->load()
                          + p.fine->load() * 0.01f
                          + (matrix.get (DstOsc1Pitch + oi) + matrix.get (DstAllPitch)) * kPitchModSemitones
                          + bendSemis;

        oscFreq[o] = noteHz * std::pow (2.0f, semis / 12.0f);
        osc[o].setFrequency (oscFreq[o], sr);

        oscPw[o] = juce::jlimit (0.05f, 0.95f, p.pw->load() + matrix.get (DstOsc1PW + oi) * kPwModRange);

        const float level = juce::jlimit (0.0f, 1.0f,  p.level->load() + matrix.get (DstOsc1Level + oi));
        const float pan   = juce::jlimit (-1.0f, 1.0f, p.pan->load()   + matrix.get (DstOsc1Pan + oi));

        // constant-power pan
        const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        oscGainL[o] = level * std::cos (angle);
        oscGainR[o] = level * std::sin (angle);
    }

    // ---- Osc 1 sync (master: Osc 2) and Osc 2 FM (modulator: silent sine) ----------
    syncAmount = params.syncAmount->load();
    fmDepth    = params.fmAmount->load();
    fmOsc.setFrequency (oscFreq[1] * params.fmRatio->load(), sr);

    // ---- Filter ---------------------------------------------------------------
    const int ft = (int) params.filterType->load();
    const auto type = ft == 1 ? juce::dsp::StateVariableTPTFilterType::highpass
                    : ft == 2 ? juce::dsp::StateVariableTPTFilterType::bandpass
                              : juce::dsp::StateVariableTPTFilterType::lowpass;

    float cutoff = params.filterCutoff->load() * std::pow (2.0f, matrix.get (DstCutoff) * kCutoffModOctaves);
    cutoff = juce::jlimit (20.0f, juce::jmin (20000.0f, 0.45f * (float) sr), cutoff);

    const float reso = juce::jlimit (0.0f, 1.0f, params.filterReso->load() + matrix.get (DstResonance));
    const float q    = 0.707f * std::pow (18.0f, reso);   // ~0.7 .. ~12.7

    for (auto& f : filter)
    {
        f.setType (type);
        f.setCutoffFrequency (cutoff);
        f.setResonance (q);
    }

    // ---- Amp -------------------------------------------------------------------
    ampGain = juce::jlimit (0.0f, 2.0f, 1.0f + matrix.get (DstAmp));
}

//==============================================================================
void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    float* left  = output.getWritePointer (0, startSample);
    float* right = output.getNumChannels() > 1 ? output.getWritePointer (1, startSample) : nullptr;

    int done = 0;
    while (done < numSamples)
    {
        const int n = juce::jmin (kControlRate, numSamples - done);
        updateControlRate();

        for (int i = 0; i < n; ++i)
        {
            // modulators advance every sample
            const float ampEnv = env[0].getNextSample();
            envValue[1] = env[1].getNextSample();
            envValue[2] = env[2].getNextSample();
            lfoValue[0] = lfo[0].next (lfoShape[0]);
            lfoValue[1] = lfo[1].next (lfoShape[1]);

            // FM: silent sine modulator phase-modulates Osc 2 (offset in cycles)
            const float fmOffset = fmDepth > 0.0f ? fmDepth * fmOsc.next (Oscillator::Sine) : 0.0f;

            float s[kNumOscs];
            s[1] = osc[1].next (oscWave[1], oscPw[1], fmOffset);
            s[0] = osc[0].next (oscWave[0], oscPw[0]);
            s[2] = osc[2].next (oscWave[2], oscPw[2]);

            // Hard sync: whenever Osc 2 completes a cycle, pull Osc 1's phase back
            // (Osc 2's own timing is unaffected by FM, so sync stays stable)
            if (syncAmount > 0.0f && osc[1].hasWrapped())
                osc[0].syncReset (syncAmount);

            float l = 0.0f, r = 0.0f;
            for (size_t o = 0; o < (size_t) kNumOscs; ++o)
            {
                l += s[o] * oscGainL[o];
                r += s[o] * oscGainR[o];
            }

            // filter
            l = filter[0].processSample (0, l);
            r = filter[1].processSample (0, r);

            const float g = ampEnv * ampGain * noteVelocity * kVoiceGain;

            if (right != nullptr)
            {
                left[done + i]  += l * g;
                right[done + i] += r * g;
            }
            else
            {
                left[done + i] += 0.5f * (l + r) * g;
            }
        }

        done += n;

        if (! env[0].isActive())
        {
            clearCurrentNote();
            break;
        }
    }
}
