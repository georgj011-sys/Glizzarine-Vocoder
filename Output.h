#pragma once
// OUTPUT: stereo width (bass always mono below ~120 Hz), automatic level matching and a
// look-ahead limiter. Level match compares what goes into the plugin with what comes out and slowly
// trims the output so every preset sits at the same loudness as your dry voice.
// The limiter catches the rest at -1 dBFS without clipping.
#include "Dsp.h"

namespace gz
{

class OutputStage
{
public:
    struct Params { float width = 1.0f; bool bassMono = true; bool levelMatch = true; float outDb = 0.0f; };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        sideHp.highPass (120.0f, 0.707f, sr);
        for (auto* f : { &inK, &outKL, &outKR, &inK2 }) f->highPass (100.0f, 0.707f, sr);
        msC = onePoleCoef (3.0f, sr);
        matchSm.setTime (1.5f, sr); matchSm.reset (1.0f);
        outSm.setTime (0.05f, sr); outSm.reset (1.0f);
        widthSm.setTime (0.05f, sr); widthSm.reset (1.0f);
        la = std::max (16, (int) (0.0015f * sr));
        dl[0].prepare (la + 8); dl[1].prepare (la + 8);
        req.assign ((size_t) la + 1, 1.0f);
        reqW = 0; g = 1.0f; w = 0;
        atkC = onePoleCoef ((float) la / 5.0f / sr, sr);
        relC = onePoleCoef (0.12f, sr);
        inMs = outMs = 0.0f; matchTarget = 1.0f;
        gateMs = dbToGain (-50.0f) * dbToGain (-50.0f);
    }
    int latencySamples() const { return la; }
    float currentMatchDb() const { return gainToDb (matchSm.v); }
    float currentReductionDb() const { return gainToDb (g); }

    // call with the signal that enters the plugin (voice + sample), before any effect
    void measureInput (const float* L, const float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float m = inK.process (0.5f * (L[i] + R[i]));
            inMs += msC * (m * m - inMs);
            inK2.process (0.0f);
        }
    }

    void process (float* L, float* R, int n, const Params& p)
    {
        const float ceiling = dbToGain (-1.0f);
        const float outGain = dbToGain (p.outDb);
        for (int i = 0; i < n; ++i)
        {
            // width: only the side signal changes, and only above 120 Hz when bass mono is on
            const float wd = widthSm.next (p.width);
            const float m = 0.5f * (L[i] + R[i]);
            float s = 0.5f * (L[i] - R[i]);
            if (p.bassMono) s = sideHp.process (s); else sideHp.process (0.0f);
            s *= wd;
            float l = m + s, r = m - s;

            // level match (slow, only while something is coming in)
            const float kl = outKL.process (l), kr = outKR.process (r);
            outMs += msC * (0.5f * (kl * kl + kr * kr) - outMs);
            if (p.levelMatch)
            {
                if (inMs > gateMs && outMs > 1.0e-12f)
                    matchTarget = clampf (std::sqrt (inMs / outMs), dbToGain (-18.0f), dbToGain (12.0f));
            }
            else matchTarget = 1.0f;
            const float mg = matchSm.next (matchTarget) * outSm.next (outGain);
            l *= mg; r *= mg;

            // look-ahead limiter: the gain starts going down before the peak arrives
            dl[0].write (w, l); dl[1].write (w, r);
            const float pk = std::max (std::abs (l), std::abs (r));
            req[(size_t) reqW] = pk > ceiling ? ceiling / pk : 1.0f;
            if (++reqW > la) reqW = 0;
            float target = 1.0f;
            for (float v : req) target = std::min (target, v);
            g += (target < g ? atkC : relC) * (target - g);
            float yl = dl[0].at (w - la) * g, yr = dl[1].at (w - la) * g;
            // last safety net, never reached in normal use
            yl = clampf (sanitize (yl), -0.999f, 0.999f);
            yr = clampf (sanitize (yr), -0.999f, 0.999f);
            L[i] = yl; R[i] = yr;
            ++w;
        }
    }

private:
    float sr = 48000.0f;
    Biquad sideHp, inK, inK2, outKL, outKR;
    float msC = 0.0001f, inMs = 0.0f, outMs = 0.0f, matchTarget = 1.0f, gateMs = 1.0e-5f;
    Smooth matchSm, outSm, widthSm;
    History dl[2];
    std::vector<float> req;
    int la = 72, reqW = 0;
    float g = 1.0f, atkC = 0.1f, relC = 0.001f;
    int64_t w = 0;
};

} // namespace gz
