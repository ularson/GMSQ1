#pragma once

#include "SynthVoice.h"
#include <array>

/** juce::Synthesiser with an optional Minimoog-style monophonic mode.

    Poly (Mono off)  the normal polyphonic behaviour. When more notes are held than the
                     "Voices" limit, the oldest voice is stolen (JUCE note stealing).
    Mono             last-note priority: a new key steals the sounding note and, when it is
                     released, the previous key still held takes over again.
    Mono + Legato    like the Minimoog's single trigger: playing a new key while another is
                     held just changes the pitch (glide if Glide > 0), without restarting the
                     envelopes. Release all keys and the next key triggers a fresh note.
    Unison           in Mono mode the Voices setting is the number of voices that play the
                     note together. Voice 1 stays in tune, the others are detuned
                     (see SynthVoice::setUnison and the Detune knob).
*/
class SynthEngine : public juce::Synthesiser
{
public:
    void setMode (bool mono, bool legato, int unisonVoices)
    {
        const juce::ScopedLock sl (lock);

        if (mono != monoMode)
        {
            allNotesOff (0, true);         // switching between poly and mono: let go of everything
            stackCount = 0;
            resetUnison();                 // poly voices are never detuned
        }

        const int newUnison = mono ? juce::jlimit (1, juce::jmax (1, getNumVoices()), unisonVoices) : 1;
        const bool unisonChanged = newUnison != unison;

        monoMode   = mono;
        legatoMode = legato;
        unison     = newUnison;

        // the Voices knob was turned while keys are held: add / remove unison voices
        if (monoMode && unisonChanged && stackCount > 0)
            retargetVoices (monoChannel, stackNote[(size_t) stackCount - 1],
                            stackVel [(size_t) stackCount - 1], false);
    }

    void noteOn (int midiChannel, int midiNoteNumber, float velocity) override
    {
        if (! monoMode)
        {
            juce::Synthesiser::noteOn (midiChannel, midiNoteNumber, velocity);
            return;
        }

        const juce::ScopedLock sl (lock);

        const bool keysWereHeld = stackCount > 0;
        removeFromStack (midiNoteNumber);

        if (stackCount < (int) stackNote.size())
        {
            stackNote[(size_t) stackCount] = midiNoteNumber;
            stackVel [(size_t) stackCount] = velocity;
            ++stackCount;
        }

        monoChannel = midiChannel;

        // legato = no envelope restart while another key is held
        retargetVoices (midiChannel, midiNoteNumber, velocity, ! (legatoMode && keysWereHeld));
    }

    void noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff) override
    {
        if (! monoMode)
        {
            juce::Synthesiser::noteOff (midiChannel, midiNoteNumber, velocity, allowTailOff);
            return;
        }

        const juce::ScopedLock sl (lock);

        const bool wasTop = stackCount > 0 && stackNote[(size_t) stackCount - 1] == midiNoteNumber;
        if (! removeFromStack (midiNoteNumber))
            return;

        if (stackCount == 0)
        {
            // last key up: release every voice
            for (int i = 0; i < getNumVoices(); ++i)
                if (auto* v = getVoice (i))
                    if (v->isVoiceActive())
                        v->stopNote (velocity, allowTailOff);
        }
        else if (wasTop)
        {
            // fall back to the previous key that is still held
            retargetVoices (midiChannel, stackNote[(size_t) stackCount - 1],
                            stackVel [(size_t) stackCount - 1], ! legatoMode);
        }
    }

    void allNotesOff (int midiChannel, bool allowTailOff) override
    {
        stackCount = 0;
        juce::Synthesiser::allNotesOff (midiChannel, allowTailOff);
    }

private:
    /** Makes voices 0 .. unison-1 play `note` (starting them, or just changing their pitch if
        they are already sounding) and releases any other voice that is still sounding. */
    void retargetVoices (int channel, int note, float velocity, bool retrigger)
    {
        for (int i = 0; i < getNumVoices(); ++i)
        {
            auto* voice = dynamic_cast<SynthVoice*> (getVoice (i));
            if (voice == nullptr)
                continue;

            if (i < unison)
            {
                voice->setUnison (i, unison);

                if (voice->isVoiceActive())
                    voice->changeNote (note, velocity, retrigger);
                else if (getNumSounds() > 0)
                    startVoice (voice, getSound (0).get(), channel, note, velocity);
            }
            else if (voice->isVoiceActive())
            {
                voice->stopNote (velocity, true);
            }
        }
    }

    void resetUnison()
    {
        for (int i = 0; i < getNumVoices(); ++i)
            if (auto* voice = dynamic_cast<SynthVoice*> (getVoice (i)))
                voice->setUnison (0, 1);
    }

    /** Removes the note from the held-key stack, returns true if it was in there. */
    bool removeFromStack (int note)
    {
        for (int i = 0; i < stackCount; ++i)
        {
            if (stackNote[(size_t) i] == note)
            {
                for (int k = i; k < stackCount - 1; ++k)
                {
                    stackNote[(size_t) k] = stackNote[(size_t) k + 1];
                    stackVel [(size_t) k] = stackVel [(size_t) k + 1];
                }
                --stackCount;
                return true;
            }
        }
        return false;
    }

    bool monoMode = false, legatoMode = true;
    int  unison = 1;
    int  monoChannel = 1;
    std::array<int,   128> stackNote {};   // held keys in the order they were pressed
    std::array<float, 128> stackVel {};
    int stackCount = 0;
};
