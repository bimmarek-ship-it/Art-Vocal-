#pragma once

// DSP puro (somente std): reamostragem, pitch shift (WSOLA), deteccao de pitch (YIN),
// deteccao de tonalidade e harmonias diatonicas. Sem dependencia do JUCE para poder ser testado isolado.

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Dsp
{
    constexpr float kPi = 3.14159265358979323846f;

    //==============================================================================
    // Reamostragem cubica (Catmull-Rom). step = amostras de entrada por amostra de saida.
    inline std::vector<float> resample (const std::vector<float>& x, double step)
    {
        if (x.size() < 4 || step <= 0.0)
            return x;

        const int xs = (int) x.size();
        const int outN = (int) std::floor ((xs - 1) / step);
        std::vector<float> y ((size_t) std::max (0, outN));

        auto get = [&] (int k) { return x[(size_t) std::clamp (k, 0, xs - 1)]; };

        for (int i = 0; i < outN; ++i)
        {
            const double pos = i * step;
            const int i1 = (int) pos;
            const float t = (float) (pos - i1);
            const float p0 = get (i1 - 1), p1 = get (i1), p2 = get (i1 + 1), p3 = get (i1 + 2);

            y[(size_t) i] = p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3
                                                              + t * (3.0f * (p1 - p2) + p3 - p0)));
        }
        return y;
    }

    // Time-stretch por WSOLA. alpha = duracao_saida / duracao_entrada.
    inline std::vector<float> wsolaStretch (const std::vector<float>& x, double alpha, int N)
    {
        const int xs = (int) x.size();
        if (xs < N * 2 || alpha <= 0.0)
            return x;

        const int Hs = N / 2;
        const double Ha = Hs / alpha;
        const int delta = N / 8;
        const int outLen = (int) std::ceil (xs * alpha);

        std::vector<float> y ((size_t) (outLen + N), 0.0f);
        std::vector<float> w ((size_t) N);
        for (int i = 0; i < N; ++i)
            w[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) N);

        auto get = [&] (int i) { return (i >= 0 && i < xs) ? x[(size_t) i] : 0.0f; };

        const int numFrames = outLen / Hs + 1;
        int prev = 0;

        for (int k = 0; k < numFrames; ++k)
        {
            const int nominal = (int) std::lround (k * Ha);
            int pos = nominal;

            if (k > 0)
            {
                const int target = prev + Hs;
                float best = -1.0e30f;
                for (int c = -delta; c <= delta; c += 2)
                {
                    const int cand = nominal + c;
                    float corr = 0.0f;
                    for (int i = 0; i < Hs; i += 4)
                        corr += get (cand + i) * get (target + i);
                    if (corr > best) { best = corr; pos = cand; }
                }
            }

            const int outStart = k * Hs;
            for (int i = 0; i < N; ++i)
                y[(size_t) (outStart + i)] += w[(size_t) i] * get (pos + i);

            prev = pos;
        }

        y.resize ((size_t) outLen);
        return y;
    }

    // Pitch shift mantendo a duracao: reamostra + WSOLA para restaurar o tempo.
    inline std::vector<float> pitchShift (const std::vector<float>& x, double semitones, double sampleRate)
    {
        const double ratio = std::pow (2.0, semitones / 12.0);
        auto r = resample (x, ratio);

        int N = 256;
        while (N < sampleRate * 0.04)
            N <<= 1;

        auto y = wsolaStretch (r, ratio, N);
        y.resize (x.size(), 0.0f);
        return y;
    }

    //==============================================================================
    // Correcao de formantes (LPC): depois de transpor, o envelope espectral (timbre/vogal) tambem
    // foi deslocado. Aqui removemos o envelope deslocado (filtro inverso) e recolocamos o original.

    // Levinson-Durbin com expansao de banda. a[0] = 1. Retorna false se o quadro for silencioso.
    inline bool lpcFromAutocorr (const std::vector<double>& r, int order, std::vector<float>& a, double gamma = 0.985)
    {
        a.assign ((size_t) order + 1, 0.0f);
        a[0] = 1.0f;
        if (r[0] < 1.0e-9)
            return false;

        std::vector<double> A ((size_t) order + 1, 0.0), tmp ((size_t) order + 1, 0.0);
        A[0] = 1.0;
        double err = r[0] * (1.0 + 1.0e-5) + 1.0e-12;

        for (int i = 1; i <= order; ++i)
        {
            double acc = r[(size_t) i];
            for (int j = 1; j < i; ++j)
                acc += A[(size_t) j] * r[(size_t) (i - j)];

            const double k = -acc / err;
            tmp = A;
            for (int j = 1; j < i; ++j)
                A[(size_t) j] = tmp[(size_t) j] + k * tmp[(size_t) (i - j)];
            A[(size_t) i] = k;
            err *= (1.0 - k * k);
            if (err <= 1.0e-15)
                break;
        }

        double g = 1.0;
        for (int i = 1; i <= order; ++i)
        {
            g *= gamma;
            a[(size_t) i] = (float) (A[(size_t) i] * g);
        }
        return true;
    }

    struct Envelope
    {
        int N = 1024, H = 512, order = 24;
        std::vector<std::vector<float>> a;   // coeficientes LPC do sinal original por quadro
        std::vector<char> valid;
    };

    inline std::vector<float> hannWindow (int N)
    {
        std::vector<float> w ((size_t) N);
        for (int i = 0; i < N; ++i)
            w[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) N);
        return w;
    }

    inline void autocorr (const std::vector<float>& f, int order, std::vector<double>& r)
    {
        const int N = (int) f.size();
        r.assign ((size_t) order + 1, 0.0);
        for (int k = 0; k <= order; ++k)
        {
            double s = 0.0;
            for (int i = k; i < N; ++i)
                s += (double) f[(size_t) i] * (double) f[(size_t) (i - k)];
            r[(size_t) k] = s;
        }
    }

    inline Envelope computeEnvelope (const std::vector<float>& x, double sr)
    {
        Envelope e;
        e.N = sr > 60000.0 ? 2048 : 1024;
        e.H = e.N / 2;
        e.order = std::clamp ((int) (sr / 1800.0), 16, 40);

        const auto w = hannWindow (e.N);
        const int n = (int) x.size();
        const int frames = n / e.H + 2;
        e.a.resize ((size_t) frames);
        e.valid.assign ((size_t) frames, 0);

        std::vector<float> fr ((size_t) e.N);
        std::vector<double> r;
        for (int f = 0; f < frames; ++f)
        {
            const int s0 = f * e.H - e.H;
            for (int i = 0; i < e.N; ++i)
            {
                const int j = s0 + i;
                fr[(size_t) i] = (j >= 0 && j < n) ? x[(size_t) j] * w[(size_t) i] : 0.0f;
            }
            autocorr (fr, e.order, r);
            e.valid[(size_t) f] = lpcFromAutocorr (r, e.order, e.a[(size_t) f]) ? 1 : 0;
        }
        return e;
    }

    // y: sinal transposto (mesmo comprimento do original). env: envelope do ORIGINAL.
    inline std::vector<float> formantCorrect (const std::vector<float>& y, const Envelope& env)
    {
        const int n = (int) y.size();
        const int N = env.N, H = env.H, P = env.order;
        const auto w = hannWindow (N);
        std::vector<float> out ((size_t) n, 0.0f);

        std::vector<float> fr ((size_t) N), e ((size_t) N), s ((size_t) N), ay;
        std::vector<double> r;
        const int frames = n / H + 2;

        for (int f = 0; f < frames && (size_t) f < env.a.size(); ++f)
        {
            const int s0 = f * H - H;
            double ein = 0.0;
            for (int i = 0; i < N; ++i)
            {
                const int j = s0 + i;
                fr[(size_t) i] = (j >= 0 && j < n) ? y[(size_t) j] * w[(size_t) i] : 0.0f;
                ein += (double) fr[(size_t) i] * fr[(size_t) i];
            }

            bool ok = env.valid[(size_t) f] != 0 && ein > 1.0e-12;
            if (ok)
            {
                autocorr (fr, P, r);
                ok = lpcFromAutocorr (r, P, ay);
            }

            if (ok)
            {
                // 1) branqueia com o envelope do sinal transposto
                for (int i = 0; i < N; ++i)
                {
                    float v = fr[(size_t) i];
                    const int kmax = std::min (P, i);
                    for (int k = 1; k <= kmax; ++k)
                        v += ay[(size_t) k] * fr[(size_t) (i - k)];
                    e[(size_t) i] = v;
                }

                // 2) sintetiza com o envelope original
                const auto& ax = env.a[(size_t) f];
                double eout = 0.0;
                for (int i = 0; i < N; ++i)
                {
                    float v = e[(size_t) i];
                    const int kmax = std::min (P, i);
                    for (int k = 1; k <= kmax; ++k)
                        v -= ax[(size_t) k] * s[(size_t) (i - k)];
                    s[(size_t) i] = v;
                    eout += (double) v * v;
                }

                // 3) mantem a energia do quadro
                float g = eout > 1.0e-18 ? (float) std::sqrt (ein / eout) : 1.0f;
                g = std::clamp (g, 0.05f, 20.0f);
                for (int i = 0; i < N; ++i)
                    fr[(size_t) i] = s[(size_t) i] * g;
            }

            for (int i = 0; i < N; ++i)
            {
                const int j = s0 + i;
                if (j >= 0 && j < n)
                    out[(size_t) j] += fr[(size_t) i];
            }
        }
        return out;
    }

    // Pitch shift + correcao de formantes (env == nullptr desliga a correcao).
    inline std::vector<float> pitchShiftFormant (const std::vector<float>& x, double semitones, double sr,
                                                 const Envelope* env)
    {
        auto y = pitchShift (x, semitones, sr);
        if (env != nullptr && std::abs (semitones) >= 0.5)
            y = formantCorrect (y, *env);
        return y;
    }

    //==============================================================================
    // Deteccao de pitch (YIN simplificado) em sinal decimado para ~11 kHz.
    struct PitchTrack
    {
        int hop = 1;          // amostras (na taxa original) entre quadros
        int offset = 0;       // centro do quadro 0, em amostras
        std::vector<float> f0; // Hz; 0 = sem voz detectada
    };

    inline PitchTrack trackPitch (const std::vector<float>& x, double sr)
    {
        PitchTrack t;
        const int dec = std::max (1, (int) std::lround (sr / 11025.0));
        const double dsr = sr / dec;
        const int n = (int) x.size() / dec;

        std::vector<float> d ((size_t) std::max (0, n));
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int k = 0; k < dec; ++k)
                s += x[(size_t) (i * dec + k)];
            d[(size_t) i] = s / (float) dec;
        }

        const int W = (int) (dsr * 0.025);
        const int tauMin = std::max (2, (int) (dsr / 1000.0));
        const int tauMax = (int) (dsr / 70.0);
        const int hopD = std::max (1, (int) (dsr * 0.010));

        t.hop = hopD * dec;
        t.offset = (W / 2) * dec;

        std::vector<float> df ((size_t) tauMax + 2), cm ((size_t) tauMax + 2);

        for (int pos = 0; pos + W + tauMax + 1 < n; pos += hopD)
        {
            float energy = 0.0f;
            for (int j = 0; j < W; ++j)
                energy += d[(size_t) (pos + j)] * d[(size_t) (pos + j)];

            if (std::sqrt (energy / (float) W) < 0.004f)
            {
                t.f0.push_back (0.0f);
                continue;
            }

            for (int tau = 1; tau <= tauMax + 1; ++tau)
            {
                float s = 0.0f;
                for (int j = 0; j < W; ++j)
                {
                    const float diff = d[(size_t) (pos + j)] - d[(size_t) (pos + j + tau)];
                    s += diff * diff;
                }
                df[(size_t) tau] = s;
            }

            cm[0] = 1.0f;
            float running = 0.0f;
            for (int tau = 1; tau <= tauMax + 1; ++tau)
            {
                running += df[(size_t) tau];
                cm[(size_t) tau] = running > 0.0f ? df[(size_t) tau] * (float) tau / running : 1.0f;
            }

            int best = -1;
            for (int tau = tauMin; tau <= tauMax; ++tau)
            {
                if (cm[(size_t) tau] < 0.15f)
                {
                    while (tau + 1 <= tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau])
                        ++tau;
                    best = tau;
                    break;
                }
            }

            if (best < 0)
            {
                float mn = 1.0e9f;
                for (int tau = tauMin; tau <= tauMax; ++tau)
                    if (cm[(size_t) tau] < mn) { mn = cm[(size_t) tau]; best = tau; }
                if (mn > 0.25f)
                    best = -1;
            }

            if (best < 0)
            {
                t.f0.push_back (0.0f);
                continue;
            }

            // interpolacao parabolica
            double tauF = best;
            if (best > 1 && best < tauMax)
            {
                const float a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1];
                const float den = a - 2.0f * b + c;
                if (std::abs (den) > 1.0e-9f)
                    tauF = best + 0.5 * (a - c) / den;
            }
            t.f0.push_back ((float) (dsr / tauF));
        }

        return t;
    }

    //==============================================================================
    struct Key
    {
        int root = 0;        // 0 = C ... 11 = B
        bool minor = false;
    };

    inline const int* scaleIntervals (bool minor)
    {
        static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 };
        static const int mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
        return minor ? mnr : maj;
    }

    inline double f0ToMidi (double f) { return 69.0 + 12.0 * std::log2 (f / 440.0); }

    // Krumhansl-Schmuckler sobre o histograma de classes de nota da melodia.
    inline Key detectKey (const PitchTrack& t)
    {
        double hist[12] = {};
        for (float f : t.f0)
            if (f > 0.0f)
                hist[((int) std::lround (f0ToMidi (f)) % 12 + 12) % 12] += 1.0;

        static const double majP[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double minP[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

        auto corr = [&] (int root, const double* prof)
        {
            double mh = 0, mp = 0;
            for (int k = 0; k < 12; ++k) { mh += hist[(root + k) % 12]; mp += prof[k]; }
            mh /= 12; mp /= 12;
            double num = 0, dh = 0, dp = 0;
            for (int k = 0; k < 12; ++k)
            {
                const double a = hist[(root + k) % 12] - mh, b = prof[k] - mp;
                num += a * b; dh += a * a; dp += b * b;
            }
            return (dh > 0 && dp > 0) ? num / std::sqrt (dh * dp) : -2.0;
        };

        Key best;
        double bestC = -3.0;
        for (int r = 0; r < 12; ++r)
        {
            const double cM = corr (r, majP), cm = corr (r, minP);
            if (cM > bestC) { bestC = cM; best = { r, false }; }
            if (cm > bestC) { bestC = cm; best = { r, true }; }
        }
        return best;
    }

    inline int floorDiv (int a, int b) { return (int) std::floor ((double) a / (double) b); }

    inline int scaleNote (const int* iv, int k)
    {
        const int o = floorDiv (k, 7);
        return iv[k - o * 7] + 12 * o;
    }

    // Intervalo (em semitons) da nota cantada ate a nota diatonica "degreeOffset" graus acima/abaixo
    // (+2 = terca acima, -2 = terca abaixo, +4 = quinta acima, -4 = quinta abaixo).
    inline int harmonyInterval (double midi, Key key, int degreeOffset)
    {
        const int* iv = scaleIntervals (key.minor);
        const double rel = midi - key.root;
        const int o = (int) std::floor (rel / 12.0);

        int bestK = 0;
        double bestD = 1.0e9;
        for (int oo = o - 1; oo <= o + 1; ++oo)
            for (int m = 0; m < 7; ++m)
            {
                const double dist = std::abs (rel - (iv[m] + 12 * oo));
                if (dist < bestD) { bestD = dist; bestK = m + 7 * oo; }
            }

        return scaleNote (iv, bestK + degreeOffset) - scaleNote (iv, bestK);
    }

    // Todos os intervalos possiveis de uma harmonia na tonalidade (ex.: terca acima = {3,4}).
    inline std::vector<int> candidateIntervals (Key key, int degreeOffset)
    {
        const int* iv = scaleIntervals (key.minor);
        std::vector<int> c;
        for (int k = 0; k < 7; ++k)
            c.push_back (scaleNote (iv, k + degreeOffset) - scaleNote (iv, k));
        std::sort (c.begin(), c.end());
        c.erase (std::unique (c.begin(), c.end()), c.end());
        return c;
    }

    // Intervalo escolhido por quadro: trechos sem voz herdam o vizinho, depois filtro de mediana.
    inline std::vector<int> selectIntervals (const PitchTrack& t, Key key, int degreeOffset, int fallback)
    {
        const size_t n = t.f0.size();
        std::vector<int> s (n, INT_MIN);
        bool any = false;
        for (size_t i = 0; i < n; ++i)
            if (t.f0[i] > 0.0f)
            {
                s[i] = harmonyInterval (f0ToMidi (t.f0[i]), key, degreeOffset);
                any = true;
            }

        if (! any)
        {
            std::fill (s.begin(), s.end(), fallback);
            return s;
        }

        int last = INT_MIN;
        for (size_t i = 0; i < n; ++i)
        {
            if (s[i] != INT_MIN) last = s[i];
            else if (last != INT_MIN) s[i] = last;
        }
        last = INT_MIN;
        for (size_t i = n; i-- > 0;)
        {
            if (s[i] != INT_MIN) last = s[i];
            else s[i] = last;
        }

        // mediana de 7 quadros (~70 ms)
        std::vector<int> out (n);
        for (size_t i = 0; i < n; ++i)
        {
            int w[7];
            int cnt = 0;
            for (int k = -3; k <= 3; ++k)
            {
                const long j = (long) i + k;
                if (j >= 0 && j < (long) n)
                    w[cnt++] = s[(size_t) j];
            }
            std::sort (w, w + cnt);
            out[i] = w[cnt / 2];
        }
        return out;
    }

    // Voz de harmonia que segue a melodia: renderiza cada intervalo possivel e faz crossfade
    // entre eles conforme a nota detectada em cada trecho.
    inline std::vector<float> harmonyVoice (const std::vector<float>& mono, double sr, const PitchTrack& t,
                                            Key key, int degreeOffset, float cents,
                                            const Envelope* env = nullptr)
    {
        const auto cands = candidateIntervals (key, degreeOffset);
        const size_t nc = cands.size();
        const size_t n = mono.size();

        std::vector<std::vector<float>> shifted;
        for (int iv : cands)
            shifted.push_back (pitchShiftFormant (mono, (double) iv + cents / 100.0, sr, env));

        const auto sel = selectIntervals (t, key, degreeOffset, cands[0]);
        const size_t nf = sel.size();
        std::vector<float> out (n, 0.0f);

        if (nf == 0)
            return shifted[0];

        // indicadores suavizados (media de 3 quadros)
        std::vector<std::vector<float>> ind (nc, std::vector<float> (nf, 0.0f));
        for (size_t c = 0; c < nc; ++c)
        {
            for (size_t f = 0; f < nf; ++f)
                ind[c][f] = sel[f] == cands[c] ? 1.0f : 0.0f;
            std::vector<float> sm (nf);
            for (size_t f = 0; f < nf; ++f)
            {
                float s = 0; int k = 0;
                for (int j = -1; j <= 1; ++j)
                {
                    const long q = (long) f + j;
                    if (q >= 0 && q < (long) nf) { s += ind[c][(size_t) q]; ++k; }
                }
                sm[f] = s / (float) k;
            }
            ind[c] = sm;
        }

        for (size_t i = 0; i < n; ++i)
        {
            double fp = ((double) i - t.offset) / (double) t.hop;
            fp = std::clamp (fp, 0.0, (double) (nf - 1));
            const size_t f0 = (size_t) fp;
            const size_t f1 = std::min (nf - 1, f0 + 1);
            const float fr = (float) (fp - (double) f0);

            float sum = 0.0f, acc = 0.0f;
            for (size_t c = 0; c < nc; ++c)
            {
                const float w = ind[c][f0] * (1.0f - fr) + ind[c][f1] * fr;
                sum += w;
                acc += w * shifted[c][i];
            }
            out[i] = sum > 1.0e-6f ? acc / sum : shifted[0][i];
        }
        return out;
    }
}
