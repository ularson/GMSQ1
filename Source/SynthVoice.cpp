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
    noteNumber   = midiNoteNumber;
    targetNote   = glideNote = (float) midiNoteNumber;
    noteVelocity = velocity;
    keyTrack     = (float) (midiNoteNumber - 60) / 60.0f;
    bendNorm     = ((float) pitchWheel - 8192.0f) / 8192.0f;

    for (auto& o : osc) o.reset();
    fmOsc.reset();
    for (size_t l = 0; l < (size_t) kNumLfos; ++l)      // Reset on: start at 0, off: join the free-running clock
        lfo[l].reset (params.lfo[l].reset->load() > 0.5f ? 0.0 : (double) lfoClock.phase[l]);

    for (auto& f : filter) f.reset();

    lfoValue.fill (0.0f);
    envValue.fill (0.0f);

    updateControlRate();   // make sure ADSR params are valid before noteOn

    for (auto& e : env)
        e.noteOn();
}

void SynthVoice::changeNote (int midiNoteNumber, float velocity, bool retrigger)
{
    noteNumber = midiNoteNumber;
    targetNote = (float) midiNoteNumber;      // glideNote follows it (instantly if Glide = 0)
    keyTrack   = (float) (midiNoteNumber - 60) / 60.0f;

    if (retrigger)
    {
        noteVelocity = velocity;

        for (size_t l = 0; l < (size_t) kNumLfos; ++l)
            if (params.lfo[l].reset->load() > 0.5f)
                lfo[l].reset();

        for (auto& e : env) e.noteOn();       // restarts the attack from the current level
    }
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

    // ---- Glide (portamento): exponential approach to the target note -----------------
    const float glideTime = params.glide->load();
    if (glideTime < 0.001f)
        glideNote = targetNote;
    else
        glideNote += (targetNote - glideNote) * (1.0f - std::exp (-(float) kControlRate / (glideTime * (float) sr)));

    noteHz = 440.0f * std::pow (2.0f, (glideNote - 69.0f) / 12.0f);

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
    for (size_t d = 0; d < (size_t) NumDests; ++d)
        for (size_t s = 0; s < (size_t) NumSources; ++s)
            matrix.amount[d][s] = params.mod[d][s]->load();

    std::array<float, NumSources> sources {};
    sources[SrcEnv1]     = envValue[kFilterEnv];
    sources[SrcEnv2]     = envValue[kModEnv];
    sources[SrcLfo1]     = lfoValue[0];
    sources[SrcLfo2]     = lfoValue[1];
    sources[SrcVelocity] = noteVelocity;
    sources[SrcKeyTrack] = keyTrack;
    sources[SrcModWheel] = modWheel;

    matrix.process (sources);

    // ---- LFO direct routing: LFO x Gain (x mod wheel if chosen) -> Pitch / Filter cutoff / Pulse width ----
    float lfoPitch = 0.0f, lfoCutoff = 0.0f, lfoPw = 0.0f;

    for (size_t l = 0; l < (size_t) kNumLfos; ++l)
    {
        const auto& lp = params.lfo[l];
        const float depth = lp.gain->load() * (lp.src->load() > 0.5f ? modWheel : 1.0f);
        const float v = lfoValue[l] * depth;

        switch ((int) lp.dst->load())
        {
            case 0:  lfoPitch  += v * kLfoPitchSemitones; break;
            case 1:  lfoCutoff += v * kLfoCutoffOctaves;  break;
            default: lfoPw     += v * kPwModRange;        break;
        }
    }

    // ---- Pitch bend (separate up / down range in semitones) ---------------------
    const float bendSemis = bendNorm * (bendNorm >= 0.0f ? params.bendUp->load()
                                                         : params.bendDown->load());

    // ---- Mono unison: voice k of N is detuned, the first voice stays in tune -------------
    float unisonSemis = 0.0f;
    unisonGain = 1.0f;

    if (unisonCount > 1)
    {
        unisonGain = 1.0f / std::sqrt ((float) unisonCount);   // keep the stack's level in check

        if (unisonIndex > 0)
        {
            // voices alternate +/-, each pair a step further out; the outermost reach the full Detune
            const int   m    = unisonCount / 2;
            const int   step = (unisonIndex + 1) / 2;
            const float sign = (unisonIndex % 2 == 1) ? 1.0f : -1.0f;
            unisonSemis = sign * ((float) step / (float) m) * params.detune->load() * 0.01f;
        }
    }

    // ---- Oscillators: pitch / pulse width / level / pan --------------------------
    for (size_t o = 0; o < (size_t) kNumOscs; ++o)
    {
        const auto& p = params.osc[o];
        const int oi = (int) o;

        oscWave[o] = (int) p.wave->load();

        const float semis = p.octave->load() * 12.0f
                          + p.semi->load()
                          + p.fine->load() * 0.01f
                          + matrix.get (DstOsc1Pitch + oi) * kPitchModSemitones
                          + unisonSemis
                          + lfoPitch
                          + bendSemis;

        oscFreq[o] = noteHz * std::pow (2.0f, semis / 12.0f);
        osc[o].setFrequency (oscFreq[o], sr);

        oscPw[o] = juce::jlimit (0.05f, 0.95f, p.pw->load() + matrix.get (DstOsc1PW + oi) * kPwModRange + lfoPw);

        // a muted oscillator keeps running (it can still be a sync master or FM carrier) but is silent
        const bool muted = p.mute->load() > 0.5f;
        const float level = muted ? 0.0f
                                  : juce::jlimit (0.0f, 1.0f, p.level->load() + matrix.get (DstOsc1Level + oi));
        const float pan   = juce::jlimit (-1.0f, 1.0f, p.pan->load());

        // constant-power pan
        const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        oscGainL[o] = level * std::cos (angle);
        oscGainR[o] = level * std::sin (angle);
    }

    // ---- Hard sync (master: Osc 1, slave: Osc 2) and Osc 2 FM (modulator: silent sine) ----
    syncAmount = params.syncAmount->load();
    fmDepth    = params.fmAmount->load();
    fmOsc.setFrequency (oscFreq[1] * params.fmRatio->load(), sr);

    // ---- Filter: type, 12 / 24 dB slope, cutoff = knob + matrix + Env 1 + key follow ------
    const int ft = (int) params.filterType->load();
    const auto type = ft == 1 ? juce::dsp::StateVariableTPTFilterType::highpass
                    : ft == 2 ? juce::dsp::StateVariableTPTFilterType::bandpass
                              : juce::dsp::StateVariableTPTFilterType::lowpass;

    const float envOctaves = params.filterEnv->load() * envValue[kFilterEnv] * kFilterEnvOctaves;
    const float keyOctaves = params.filterKey->load() * ((float) noteNumber - 60.0f) / 12.0f;

    float cutoff = params.filterCutoff->load()
                 * std::pow (2.0f, matrix.get (DstCutoff) * kCutoffModOctaves + envOctaves + keyOctaves + lfoCutoff);
    cutoff = juce::jlimit (20.0f, juce::jmin (20000.0f, 0.45f * (float) sr), cutoff);

    const float reso = juce::jlimit (0.0f, 1.0f, params.filterReso->load() + matrix.get (DstResonance));
    const float q    = 0.707f * std::pow (18.0f, reso);   // ~0.7 .. ~12.7

    // 24 dB = two 12 dB stages in series. Each stage gets sqrt(Q), so the resonant peak
    // has about the same height as the single 12 dB stage.
    const bool slope24 = params.filterSlope->load() > 0.5f;
    const float stageQ = slope24 ? std::sqrt (q) : q;

    if (slope24 && ! filter24)       // stage 2 was idle: don't let stale state ring
    {
        filter[1].reset();
        filter[3].reset();
    }
    filter24 = slope24;

    for (auto& f : filter)
    {
        f.setType (type);
        f.setCutoffFrequency (cutoff);
        f.setResonance (stageQ);
    }

    // ---- Amp -------------------------------------------------------------------
    ampGain = juce::jlimit (0.0f, 2.0f, 1.0f + matrix.get (DstAmp)) * unisonGain;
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
            // envelopes and LFOs advance every sample: Env 1 = filter, Env 2 = mod, Env 3 = amp
            envValue[kFilterEnv] = env[kFilterEnv].getNextSample();
            envValue[kModEnv]    = env[kModEnv].getNextSample();
            envValue[kAmpEnv]    = env[kAmpEnv].getNextSample();
            lfoValue[0] = lfo[0].next (lfoShape[0]);
            lfoValue[1] = lfo[1].next (lfoShape[1]);

            // FM: silent sine modulator phase-modulates Osc 2 (offset in cycles)
            const float fmOffset = fmDepth > 0.0f ? fmDepth * fmOsc.next (Oscillator::Sine) : 0.0f;

            // Hard sync: Osc 1 is the master. Every time it completes a cycle, Osc 2 (the slave)
            // restarts its cycle at that exact sub-sample moment. Sweeping Osc 2's pitch (or
            // modulating it in the matrix) gives the classic sync sweep.
            float s[kNumOscs];
            s[0] = osc[0].next (oscWave[0], oscPw[0]);

            const bool syncNow = syncAmount > 0.0f && osc[0].hasWrapped();
            s[1] = osc[1].nextSynced (oscWave[1], oscPw[1], fmOffset,
                                      syncNow, osc[0].wrapFraction(), syncAmount);

            s[2] = osc[2].next (oscWave[2], oscPw[2]);

            float l = 0.0f, r = 0.0f;
            for (size_t o = 0; o < (size_t) kNumOscs; ++o)
            {
                l += s[o] * oscGainL[o];
                r += s[o] * oscGainR[o];
            }

            // filter (stage 2 only for the 24 dB slope)
            l = filter[0].processSample (0, l);
            r = filter[2].processSample (0, r);
            if (filter24)
            {
                l = filter[1].processSample (0, l);
                r = filter[3].processSample (0, r);
            }

            const float g = envValue[kAmpEnv] * ampGain * noteVelocity * kVoiceGain;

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

        if (! env[kAmpEnv].isActive())
        {
            clearCurrentNote();
            break;
        }
    }
}
