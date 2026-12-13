#pragma once
// CLOUD: granular haze. Tiny pieces of the last moments float around in stereo, some an octave
// up or down, some backwards. FREEZE stops recording, so the cloud keeps chewing on one moment forever.
#include "Dsp.h"

namespace gz
{

class GrainCloud
{
public:
    struct Params
    {
        float mix = 0.0f, size = 0.12f /* s */, density = 0.5f, pitch = 0.3f, reverse = 0.2f, spread = 0.8f;
        bool freeze = false;
    };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        histL.prepare ((int) (sr * 6.0f)); histR.prepare ((int) (sr * 6.0f));
        for (auto& g : grains) g.on = false;
        mixSm.setTime (0.05f, sr); mixSm.reset (0.0f);
        w = 0; anchor = 0; spawn = 0.0;
    }
    void reset() { histL.clear(); histR.clear(); for (auto& g : grains) g.on = false; }

    void process (float* L, float* R, int n, const Params& p)
    {
        const double sizeS = std::max (0.015, (double) p.size) * sr;
        const double overlap = 1.0 + p.density * 7.0;
        const double interval = sizeS / overlap;
        const float norm = 0.9f / std::sqrt ((float) overlap);

        for (int i = 0; i < n; ++i)
        {
            if (! p.freeze) { histL.write (w, L[i]); histR.write (w, R[i]); anchor = w; }
            const float mix = mixSm.next (p.mix);

            float wl = 0.0f, wr = 0.0f;
            if (mix > 1.0e-4f || p.freeze)
            {
                spawn -= 1.0;
                if (spawn <= 0.0)
                {
                    spawn += interval * (0.6 + 0.8 * rng.uni());
                    startGrain (p, sizeS);
                }
                for (auto& g : grains)
                {
                    if (! g.on) continue;
                    const float env = hann ((float) (g.t / g.len));
                    const float sl = histL.read (g.pos), srr = histR.read (g.pos);
                    // each grain mixes L/R a little differently and sits at its own place
                    const float mono = 0.5f * (sl + srr);
                    const float a = env * g.amp;
                    wl += (mono + (sl - mono) * 0.5f) * a * g.gl;
                    wr += (mono + (srr - mono) * 0.5f) * a * g.gr;
                    g.pos += g.rate; g.t += 1.0;
                    if (g.t >= g.len) g.on = false;
                }
            }
            L[i] = L[i] * (1.0f - 0.35f * mix) + wl * norm * mix;
            R[i] = R[i] * (1.0f - 0.35f * mix) + wr * norm * mix;
            ++w;
        }
    }

private:
    struct Grain { bool on = false; double pos = 0.0, rate = 1.0, len = 1.0, t = 0.0; float gl = 1.0f, gr = 1.0f, amp = 1.0f; };

    void startGrain (const Params& p, double sizeS)
    {
        Grain* g = nullptr;
        for (auto& x : grains) if (! x.on) { g = &x; break; }
        if (g == nullptr) return;
        g->on = true; g->t = 0.0;
        g->len = sizeS * (0.7 + 0.6 * rng.uni());
        double rate = 1.0 + (double) rng.bi() * 0.004;
        if (rng.uni() < p.pitch)
        {
            static const double choices[6] = { 0.5, 2.0, 1.4983071, 0.7491535, 0.5, 2.0 };
            rate = choices[rng.range (6)];
        }
        const bool rev = rng.uni() < p.reverse;
        const double reach = sizeS * 2.0 + sr * 0.35 * p.density;
        const double back = 8.0 + rng.uni() * reach;
        double start = (double) anchor - back;
        if (rev) rate = -rate;
        else if (rate > 1.0) start -= (rate - 1.0) * g->len;
        if (p.freeze && rate > 0.0) start -= rate * g->len;   // frozen: never run past the frozen moment
        g->pos = start; g->rate = rate;
        const float pan = clampf (p.spread * rng.bi(), -1.0f, 1.0f);
        g->gl = std::sqrt (1.0f - pan); g->gr = std::sqrt (1.0f + pan);
        g->amp = 0.75f + 0.25f * rng.uni();
    }

    static constexpr int MaxGrains = 40;
    float sr = 48000.0f;
    History histL, histR;
    Grain grains[MaxGrains];
    Smooth mixSm;
    int64_t w = 0, anchor = 0;
    double spawn = 0.0;
    Rng rng { 99u };
};

} // namespace gz
