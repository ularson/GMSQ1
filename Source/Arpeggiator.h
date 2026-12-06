#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

/** MIDI arpeggiator that sits in front of the synth.

    Modes
      Up            lowest to highest across the octave range, then repeat
      Down          highest to lowest, then repeat
      Sample & Hold a random pattern is sampled when the held notes change and then
                    held: the same random sequence repeats until you change the chord
      Random        a fresh random note from the held notes (and octaves) on every step

    Notes that were already sounding when the arp was switched on are passed through
    untouched until released, and held keys keep sounding when it is switched off,
    so nothing can get stuck.
*/
class Arpeggiator
{
public:
    enum Mode { Up = 0, Down, SampleHold, Random };

    struct Settings
    {
        bool   enabled = false;
        int    mode    = Up;
        int    octaves = 1;       // 1 to 4
        float  beats   = 0.25f;   // step length in quarter notes
        float  gate    = 0.6f;    // note length as a fraction of a step
        double bpm     = 120.0;
    };

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        scratch.ensureSize (8192);
        clearState();
    }

    void process (juce::MidiBuffer& midi, int numSamples, const Settings& s)
    {
        scratch.clear();

        // ---- switched off: let held keys keep sounding as normal notes -----------
        if (wasEnabled && ! s.enabled)
        {
            releaseCurrent (0);
            for (int n = 0; n < 128; ++n)
            {
                if (down[(size_t) n])
                {
                    scratch.addEvent (juce::MidiMessage::noteOn (1, n, velocity[(size_t) n]), 0);
                    passthrough[(size_t) n] = true;
                    down[(size_t) n] = false;
                }
            }
            heldCount = 0;
            seqDirty = true;
        }
        wasEnabled = s.enabled;

        // ---- bypassed: forward everything, but remember which notes are down ----------
        if (! s.enabled)
        {
            for (const auto meta : midi)
            {
                const auto msg = meta.getMessage();
                if (msg.isNoteOn())       passthrough[(size_t) msg.getNoteNumber()] = true;
                else if (msg.isNoteOff()) passthrough[(size_t) msg.getNoteNumber()] = false;
                scratch.addEvent (msg, meta.samplePosition);
            }
            midi.swapWith (scratch);
            return;
        }

        // ---- active ---------------------------------------------------------------------
        mode = s.mode;
        const int newOctaves = juce::jlimit (1, 4, s.octaves);
        if (newOctaves != octaves) { octaves = newOctaves; seqDirty = true; }
        if (mode != lastMode)      { lastMode = mode;      seqDirty = true; }

        stepLen = juce::jmax (1.0, sampleRate * 60.0 / juce::jmax (1.0, s.bpm) * (double) s.beats);
        const int gateLen = juce::jmax (1, (int) (stepLen * (double) juce::jlimit (0.05f, 1.0f, s.gate)));

        auto it = midi.begin();
        const auto end = midi.end();

        for (int i = 0; i < numSamples; ++i)
        {
            while (it != end && (*it).samplePosition <= i)
            {
                handleEvent ((*it).getMessage(), i);
                ++it;
            }

            if (gateCountdown > 0 && --gateCountdown == 0)
                releaseCurrent (i);

            if (heldCount > 0)
            {
                stepPhase += 1.0;
                if (stepPhase >= stepLen)
                {
                    stepPhase -= stepLen;
                    triggerStep (i, gateLen);
                }
            }
        }

        for (; it != end; ++it)   // events beyond the block (shouldn't happen)
            handleEvent ((*it).getMessage(), numSamples - 1);

        midi.swapWith (scratch);
    }

private:
    static constexpr int kMaxSeq = 512;

    void clearState()
    {
        down.fill (false);
        passthrough.fill (false);
        velocity.fill (0.8f);
        heldCount = 0;
        currentNote = -1;
        gateCountdown = 0;
        stepIndex = 0;
        stepPhase = 0.0;
        seqLen = 0;
        seqDirty = true;
        wasEnabled = false;
    }

    void handleEvent (const juce::MidiMessage& m, int pos)
    {
        if (m.isNoteOn())
        {
            const auto n = (size_t) m.getNoteNumber();
            velocity[n] = m.getFloatVelocity();

            if (! down[n])
            {
                down[n] = true;
                ++heldCount;
                seqDirty = true;

                if (heldCount == 1)           // first key: start the pattern right away
                {
                    stepIndex = 0;
                    stepPhase = stepLen - 1.0;
                }
            }
        }
        else if (m.isNoteOff())
        {
            const auto n = (size_t) m.getNoteNumber();

            if (passthrough[n])               // a note that started before the arp was switched on
            {
                passthrough[n] = false;
                scratch.addEvent (m, pos);
            }
            else if (down[n])
            {
                down[n] = false;
                --heldCount;
                seqDirty = true;

                if (heldCount == 0)
                {
                    releaseCurrent (pos);
                    stepIndex = 0;
                }
            }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            down.fill (false);
            heldCount = 0;
            seqDirty = true;
            stepIndex = 0;
            releaseCurrent (pos);
            passthrough.fill (false);
            scratch.addEvent (m, pos);
        }
        else
        {
            scratch.addEvent (m, pos);        // pitch bend, CCs, ... go straight through
        }
    }

    void rebuildSequence()
    {
        seqDirty = false;

        // pool of held notes, ascending, repeated across the octave range
        int poolLen = 0;
        for (int o = 0; o < octaves; ++o)
        {
            for (int n = 0; n < 128; ++n)
            {
                const int note = n + 12 * o;
                if (down[(size_t) n] && note <= 127 && poolLen < kMaxSeq)
                {
                    poolNote[(size_t) poolLen] = note;
                    poolVel [(size_t) poolLen] = velocity[(size_t) n];
                    ++poolLen;
                }
            }
        }

        seqLen = 0;

        if (poolLen == 0)
            return;

        switch (mode)
        {
            case Down:
                for (int k = poolLen - 1; k >= 0; --k)
                {
                    seqNote[(size_t) seqLen] = poolNote[(size_t) k];
                    seqVel [(size_t) seqLen] = poolVel [(size_t) k];
                    ++seqLen;
                }
                break;

            case SampleHold:
            {
                // sample a random pattern once, then hold (loop) it
                const int len = juce::jmin (kMaxSeq, juce::jmax (8, poolLen));
                for (int k = 0; k < len; ++k)
                {
                    const int pick = rng.nextInt (poolLen);
                    seqNote[(size_t) k] = poolNote[(size_t) pick];
                    seqVel [(size_t) k] = poolVel [(size_t) pick];
                }
                seqLen = len;
                break;
            }

            case Up:
            case Random:
            default:
                for (int k = 0; k < poolLen; ++k)
                {
                    seqNote[(size_t) k] = poolNote[(size_t) k];
                    seqVel [(size_t) k] = poolVel [(size_t) k];
                }
                seqLen = poolLen;
                break;
        }
    }

    void triggerStep (int pos, int gateLen)
    {
        if (seqDirty)
            rebuildSequence();

        if (seqLen == 0)
            return;

        releaseCurrent (pos);

        int idx;
        if (mode == Random)
        {
            idx = rng.nextInt (seqLen);
        }
        else
        {
            idx = stepIndex % seqLen;
            stepIndex = (idx + 1) % seqLen;
        }

        currentNote = seqNote[(size_t) idx];
        scratch.addEvent (juce::MidiMessage::noteOn (1, currentNote, seqVel[(size_t) idx]), pos);
        gateCountdown = gateLen;
    }

    void releaseCurrent (int pos)
    {
        if (currentNote >= 0)
        {
            scratch.addEvent (juce::MidiMessage::noteOff (1, currentNote), pos);
            currentNote = -1;
        }
        gateCountdown = 0;
    }

    double sampleRate = 44100.0;
    juce::MidiBuffer scratch;
    juce::Random rng;

    std::array<bool,  128> down {}, passthrough {};
    std::array<float, 128> velocity {};
    int heldCount = 0;

    std::array<int,   kMaxSeq> poolNote {}, seqNote {};
    std::array<float, kMaxSeq> poolVel {},  seqVel {};
    int  seqLen = 0;
    bool seqDirty = true;

    int    mode = Up, lastMode = -1, octaves = 1;
    int    stepIndex = 0;
    int    currentNote = -1;
    int    gateCountdown = 0;
    double stepLen = 22050.0;
    double stepPhase = 0.0;
    bool   wasEnabled = false;
};
