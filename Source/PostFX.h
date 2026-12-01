#pragma once

#include "Common.h"

// Cadeia de pos-processamento: Lo-Cut (high-pass) -> Brightness (high shelf) -> Reverb.
// Usada tanto na reproducao em tempo real quanto na exportacao dos stems.
class PostFX
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };
        hp.prepare (spec);
        shelf.prepare (spec);
        reverb.setSampleRate (sr);
        lastLoCut = -1.0f;
        lastBright = -100.0f;
        lastReverb = -1.0f;
        reset();
    }

    void reset()
    {
        hp.reset();
        shelf.reset();
        reverb.reset();
    }

    void setParams (float loCutHz, float brightDb, float reverbMix)
    {
        using Coeffs = juce::dsp::IIR::Coefficients<float>;

        if (loCutHz != lastLoCut)
        {
            *hp.state = *Coeffs::makeHighPass (sr, loCutHz);
            lastLoCut = loCutHz;
        }

        if (brightDb != lastBright)
        {
            *shelf.state = *Coeffs::makeHighShelf (sr, 5000.0f, 0.707f,
                                                   juce::Decibels::decibelsToGain (brightDb));
            lastBright = brightDb;
        }

        if (reverbMix != lastReverb)
        {
            juce::Reverb::Parameters p;
            p.roomSize = 0.72f;
            p.damping = 0.45f;
            p.wetLevel = reverbMix * 0.55f;
            p.dryLevel = 1.0f - reverbMix * 0.3f;
            p.width = 1.0f;
            p.freezeMode = 0.0f;
            reverb.setParameters (p);
            lastReverb = reverbMix;
        }
    }

    // buffer precisa ter 2 canais
    void process (juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        hp.process (ctx);
        shelf.process (ctx);

        if (lastReverb > 0.001f)
            reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples());
    }

private:
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coeffs = juce::dsp::IIR::Coefficients<float>;

    juce::dsp::ProcessorDuplicator<Filter, Coeffs> hp, shelf;
    juce::Reverb reverb;
    double sr = 44100.0;
    float lastLoCut = -1.0f, lastBright = -100.0f, lastReverb = -1.0f;
};
