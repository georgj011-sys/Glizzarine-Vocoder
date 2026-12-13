#pragma once
// TAPE: the worn-out cassette. Wow (slow warble), flutter (fast shiver), warm saturation,
// hiss, bit crush, sample-rate crush and a darkening tone control.
#include "Dsp.h"

namespace gz
{

class TapeAge
{
public:
    struct Params { float wow = 0.0f, flutter = 0.0f, drive = 0.0f, hiss = 0.0f, crush = 0.0f, downsample = 0.0f, dark = 0.0f; };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c) { hist[c].prepare ((int) (sr * 0.05f)); dc[c].prepare (sr); hold[c] = 0.0f; hissLp[c].setLP (5000.0f, sr); }
        for (auto* s : { &wowSm, &flutSm, &driveSm, &hissSm }) { s->setTime (0.15f, sr); s->reset (0.0f); }
        wowDrift.prepare (sr, 0.55f, rng);
        flDrift.prepare (sr, 3.0f, rng);
        stereoDrift.prepare (sr, 0.35f, rng);
        wowPh = 0.0f; flPh = 0.0f; w = 0; holdCount = 0.0f;
        lastDark = lastDown = -1.0f;
        lowCut[0].highPass (25.0f, 0.7f, sr); lowCut[1] = lowCut[0];
    }

    void process (float* L, float* R, int n, const Params& p)
    {
        if (std::abs (p.dark - lastDark) > 1.0e-4f || std::abs (p.downsample - lastDown) > 1.0e-4f) setupFilters (p);
        const float bits = 16.0f - 12.0f * p.crush;
        const float q = std::exp2 (bits - 1.0f);
        const float factor = 1.0f + p.downsample * p.downsample * 30.0f;
        const float hissGain = std::pow (hissSm.v, 1.5f) * dbToGain (-40.0f);

        for (int i = 0; i < n; ++i)
        {
            const float wow = wowSm.next (p.wow), flut = flutSm.next (p.flutter), drv = driveSm.next (p.drive);
            hissSm.next (p.hiss);

            wowPh += 0.37f / sr; if (wowPh >= 1.0f) wowPh -= 1.0f;
            flPh += 6.3f / sr; if (flPh >= 1.0f) flPh -= 1.0f;
            const float wl = 0.6f * std::sin (kTwoPi * wowPh) + 0.4f * wowDrift.next (rng);
            const float fl = std::sin (kTwoPi * flPh) * (0.7f + 0.3f * flDrift.next (rng));
            const float sd = stereoDrift.next (rng);
            const float driveGain = drv > 1.0e-4f ? dbToGain (drv * 22.0f) : 1.0f;

            float x[2] = { L[i], R[i] };
            for (int c = 0; c < 2; ++c)
            {
                hist[c].write (w, x[c]);
                const float wv = c == 0 ? wl : (0.85f * wl + 0.15f * sd);
                const double d = 0.0008 * sr + wow * 0.0045 * sr * (0.5 + 0.5 * wv) + flut * 0.0004 * sr * (0.5 + 0.5 * fl);
                float y = hist[c].read ((double) w - 3.0 - d);

                if (drv > 1.0e-4f)
                {
                    const float bias = 0.1f * drv;
                    y = (softClip (y * driveGain + bias) - softClip (bias)) / driveGain * (1.0f + 0.5f * drv);
                }
                if (hissGain > 1.0e-7f) y += hissLp[c].lp (rng.bi()) * hissGain * 2.0f;

                if (factor > 1.01f)
                {
                    y = aa[c].process (y);
                    if (newHold) hold[c] = y;
                    y = hold[c];
                }
                if (p.crush > 0.001f)
                {
                    const float dither = (rng.uni() - rng.uni()) / q;
                    y = std::round ((y + dither) * q) / q;
                }
                y = darkF[c].process (y);
                y = lowCut[c].process (dc[c].process (y));
                x[c] = y;
            }
            // decide the next sample-and-hold moment once for both channels
            newHold = false;
            if (factor > 1.01f) { holdCount += 1.0f; if (holdCount >= factor) { holdCount -= factor; newHold = true; } }
            L[i] = x[0]; R[i] = x[1];
            ++w;
        }
    }

private:
    void setupFilters (const Params& p)
    {
        lastDark = p.dark; lastDown = p.downsample;
        const float fc = 20000.0f * std::pow (1400.0f / 20000.0f, p.dark);
        darkF[0].lowPass (std::min (fc, sr * 0.45f), 0.6f, sr); darkF[1].copyCoefs (darkF[0]);
        const float factor = 1.0f + p.downsample * p.downsample * 30.0f;
        aa[0].lowPass (std::min (sr * 0.45f, sr * 0.5f / factor), 0.7f, sr); aa[1].copyCoefs (aa[0]);
    }

    float sr = 48000.0f;
    History hist[2];
    DcBlock dc[2];
    Biquad darkF[2], aa[2], lowCut[2];
    OnePole hissLp[2];
    float hold[2] {}, holdCount = 0.0f;
    bool newHold = true;
    Smooth wowSm, flutSm, driveSm, hissSm;
    Drift wowDrift, flDrift, stereoDrift;
    float wowPh = 0.0f, flPh = 0.0f, lastDark = -1.0f, lastDown = -1.0f;
    int64_t w = 0;
    Rng rng { 31337u };
};

} // namespace gz
