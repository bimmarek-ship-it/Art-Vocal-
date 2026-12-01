#pragma once

#include "Common.h"
#include "Dsp.h"
#include <vector>

// Motor que transforma uma voz principal (mono) em varias camadas de coro.
// Camadas fixas (unissono/oitavas) usam transposicao constante; terças e quintas seguem
// a melodia dentro da tonalidade (maior/menor) detectada ou escolhida.
namespace ChoirEngine
{
    using Dsp::resample;

    enum class Kind { Fixed, ThirdUp, ThirdDown, FifthUp, FifthDown };

    struct VoiceSpec
    {
        juce::String name;
        Kind kind;
        float semitones;   // transposicao (so para Fixed)
        float cents;       // micro-desafinacao
        float delayMs;     // atraso (humaniza o timing)
        float pan;         // -1 (esq) .. +1 (dir)
        float gainDb;
    };

    std::vector<VoiceSpec> defaultVoices();

    // Gera a camada estereo de uma voz.
    juce::AudioBuffer<float> renderVoice (const std::vector<float>& mono, double sampleRate, const VoiceSpec& v,
                                          const Dsp::PitchTrack& track, Dsp::Key key,
                                          const Dsp::Envelope* formantEnv);
}
