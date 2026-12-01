#include "ChoirEngine.h"
#include <cmath>

namespace ChoirEngine
{
    std::vector<VoiceSpec> defaultVoices()
    {
        return {
            { "Main",         Kind::Fixed,      0.0f,    0.0f,  0.0f,  0.00f,  0.0f },
            { "Unison L",     Kind::Fixed,      0.0f,  -12.0f, 18.0f, -0.75f, -3.0f },
            { "Unison R",     Kind::Fixed,      0.0f,   12.0f, 27.0f,  0.75f, -3.0f },
            { "Octave Up",    Kind::Fixed,     12.0f,    5.0f, 10.0f,  0.35f, -5.0f },
            { "Octave Down",  Kind::Fixed,    -12.0f,   -5.0f, 14.0f, -0.35f, -4.0f },
            { "Third Up",     Kind::ThirdUp,    0.0f,    4.0f, 16.0f,  0.45f, -5.0f },
            { "Third Down",   Kind::ThirdDown,  0.0f,   -4.0f, 20.0f, -0.45f, -5.0f },
            { "Fifth Up",     Kind::FifthUp,    0.0f,    0.0f, 22.0f,  0.60f, -6.0f },
            { "Fifth Down",   Kind::FifthDown,  0.0f,    0.0f, 25.0f, -0.60f, -6.0f },
        };
    }

    juce::AudioBuffer<float> renderVoice (const std::vector<float>& mono, double sampleRate, const VoiceSpec& v,
                                          const Dsp::PitchTrack& track, Dsp::Key key,
                                          const Dsp::Envelope* formantEnv)
    {
        const int n = (int) mono.size();
        std::vector<float> y;

        switch (v.kind)
        {
            case Kind::ThirdUp:   y = Dsp::harmonyVoice (mono, sampleRate, track, key, 2, v.cents, formantEnv); break;
            case Kind::ThirdDown: y = Dsp::harmonyVoice (mono, sampleRate, track, key, -2, v.cents, formantEnv); break;
            case Kind::FifthUp:   y = Dsp::harmonyVoice (mono, sampleRate, track, key, 4, v.cents, formantEnv); break;
            case Kind::FifthDown: y = Dsp::harmonyVoice (mono, sampleRate, track, key, -4, v.cents, formantEnv); break;
            case Kind::Fixed:
            default:
                y = (v.semitones == 0.0f && v.cents == 0.0f)
                        ? mono
                        : Dsp::pitchShiftFormant (mono, (double) v.semitones + v.cents / 100.0, sampleRate, formantEnv);
                break;
        }
        y.resize ((size_t) n, 0.0f);

        const int d = (int) std::lround (v.delayMs * sampleRate / 1000.0);
        const float g = juce::Decibels::decibelsToGain (v.gainDb);
        const float theta = (v.pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float gl = std::cos (theta) * g;
        const float gr = std::sin (theta) * g;

        juce::AudioBuffer<float> out (2, n);
        out.clear();
        float* L = out.getWritePointer (0);
        float* R = out.getWritePointer (1);

        for (int i = d; i < n; ++i)
        {
            const float s = y[(size_t) (i - d)];
            L[i] = s * gl;
            R[i] = s * gr;
        }
        return out;
    }
}
