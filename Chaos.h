#pragma once
// CHAOS: takes the last seconds of audio apart, step by step.
// Every step (e.g. every 1/16) it decides: play normally, or repeat / roll / reverse / pitch / tape-stop /
// tape-start / shuffle in an older slice / gate. With "Back on the 1" every bar (or every 2 / 4 bars) starts
// clean again, and "Build" makes it wilder towards the end of the bar.
// No clicks: every change of action is a 5 ms crossfade, every repeat has a 1.5 ms dip at its edges.
#include "Dsp.h"
#include <atomic>

namespace gz
{

class ChaosEngine
{
public:
    enum Action { Live = 0, Repeat, Roll, Reverse, PitchDown, PitchUp, TapeStop, TapeStart, Shuffle, Gate, NumActions };
    enum Hit { HitStutter = 0, HitRoll, HitReverse, HitTapeStop, HitOctDown, HitOctUp, HitScatter, NumHits };

    struct Params
    {
        float amount = 0.0f, build = 0.0f, length = 0.3f, spread = 0.5f;
        float wRepeat = 1.0f, wReverse = 1.0f, wPitch = 1.0f, wTape = 1.0f, wShuffle = 1.0f, wGate = 1.0f;
        bool snap = true;
        int snapBars = 1;
    };

    // how the steps are timed. synced: from the host position. Otherwise: an internal clock.
    struct Clock
    {
        bool synced = false;
        double ppq = 0.0, ppqPerSample = 0.0, stepPpq = 0.25, barPpq = 4.0;
        double stepSamples = 6000.0, beatSamples = 24000.0;
    };

    static constexpr int maxUiSteps = 64;
    std::atomic<int> uiStep { 0 }, uiSteps { 16 };
    std::atomic<int> uiActions[maxUiSteps];

    ChaosEngine() { for (auto& a : uiActions) a.store (0); }

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        histL.prepare ((int) (sr * 12.0f)); histR.prepare ((int) (sr * 12.0f));
        xfLen = std::max (8, (int) (0.005f * sr));
        dipLen = 0.0015f * sr;
        gateC = onePoleCoef (0.0015f, sr);
        panC = onePoleCoef (0.006f, sr);
        w = 0; cur = Head(); prev = Head(); prevActive = false;
        lastStep = -1; freeCount = 0.0; freeStep = 0; hitMask = 0; holdLeft = 0;
    }

    void reset() { histL.clear(); histR.clear(); cur = Head(); prevActive = false; lastStep = -1; }

    void setHits (uint32_t mask) { pendingHits = mask; }
    int currentAction() const { return cur.action; }

    void process (float* L, float* R, int n, const Params& p, const Clock& clk)
    {
        params = p;
        if (pendingHits != hitMask) applyHits (pendingHits, clk);

        const int stepsPerCycle = std::max (1, std::min (maxUiSteps, (int) std::lround (clk.barPpq * std::max (1, p.snapBars) / std::max (1.0e-6, clk.stepPpq))));
        const double cyclePpq = clk.barPpq * std::max (1, p.snapBars);

        for (int i = 0; i < n; ++i)
        {
            histL.write (w, L[i]);
            histR.write (w, R[i]);

            // ---- step clock
            if (clk.synced)
            {
                const double ppq = clk.ppq + (double) i * clk.ppqPerSample;
                const long long s = (long long) std::floor (ppq / clk.stepPpq + 1.0e-7);
                if (s != lastStep)
                {
                    lastStep = s;
                    const double inCycle = ppq - std::floor (ppq / cyclePpq + 1.0e-7) * cyclePpq;
                    const int sic = (int) std::floor (inCycle / clk.stepPpq + 1.0e-7);
                    onStep (sic % stepsPerCycle, stepsPerCycle, clk.stepPpq / std::max (1.0e-12, clk.ppqPerSample), clk);
                }
                freeCount = 0.0;
            }
            else
            {
                lastStep = -1;
                freeCount += 1.0;
                if (freeCount >= clk.stepSamples)
                {
                    freeCount -= clk.stepSamples;
                    freeStep = (freeStep + 1) % stepsPerCycle;
                    onStep (freeStep, stepsPerCycle, clk.stepSamples, clk);
                }
            }

            // ---- read
            float aL, aR;
            render (cur, aL, aR);
            if (prevActive)
            {
                float bL, bR;
                render (prev, bL, bR);
                const float x = (float) xf / (float) xfLen;
                const float fin = 0.5f - 0.5f * std::cos (kPi * x);
                aL = aL * fin + bL * (1.0f - fin);
                aR = aR * fin + bR * (1.0f - fin);
                if (++xf >= xfLen) prevActive = false;
            }
            L[i] = aL; R[i] = aR;
            ++w;
        }
    }

private:
    struct Head
    {
        int action = Live;
        double pos = 0.0, rate = 1.0, accel = 0.0;
        double segStart = 0.0, segLen = 0.0, segT = 0.0, refreshBack = 0.0;
        bool refresh = false;
        double rateMul = 1.0;
        float gateGain = 1.0f, pan = 0.0f, panS = 0.0f;
        double gateLen = 0.0, t = 0.0;
        float rateMin = 0.0f, rateMax = 4.0f;
    };

    void render (Head& h, float& oL, float& oR)
    {
        const double livePos = (double) (w - D);
        if (h.action == Live || h.action == Gate)
        {
            oL = histL.at (w - D); oR = histR.at (w - D);
            h.pos = livePos;
            if (h.action == Gate)
            {
                const double ph = std::fmod (h.t, h.gateLen) / h.gateLen;
                const float target = ph < 0.5 ? 1.0f : 0.0f;
                h.gateGain += gateC * (target - h.gateGain);
                oL *= h.gateGain; oR *= h.gateGain;
            }
        }
        else
        {
            const double minPos = (double) (w - (int64_t) histL.size() + 16);
            if (h.pos > livePos) { h.pos = livePos; if (h.rate > 1.0) h.rate = 1.0; }
            if (h.pos < minPos) h.pos = minPos;
            oL = histL.read (h.pos); oR = histR.read (h.pos);

            float g = 1.0f;
            if (h.segLen > 0.0)
            {
                const double edge = std::min (h.segT, h.segLen - h.segT);
                g *= (float) clampf ((float) (edge / dipLen), 0.0f, 1.0f);
            }
            if (h.action == TapeStop) g *= clampf ((float) h.rate * 5.0f, 0.0f, 1.0f);
            if (h.action == TapeStart) g *= clampf ((float) h.rate * 3.0f + 0.05f, 0.0f, 1.0f);
            oL *= g; oR *= g;

            h.pos += h.rate;
            h.rate = std::max ((double) h.rateMin, std::min ((double) h.rateMax, h.rate + h.accel));
            if (h.segLen > 0.0)
            {
                h.segT += 1.0;
                if (h.segT >= h.segLen)
                {
                    h.segT = 0.0;
                    if (h.refresh) h.segStart = (double) (w - D) - h.refreshBack;
                    h.pos = h.segStart;
                    h.rate *= h.rateMul;
                }
            }
        }
        // per-slice stereo placement (equal power, centre = unity)
        h.panS += panC * (h.pan - h.panS);
        if (std::abs (h.panS) > 1.0e-4f)
        {
            oL *= std::sqrt (1.0f - h.panS);
            oR *= std::sqrt (1.0f + h.panS);
        }
        h.t += 1.0;
    }

    void onStep (int stepInCycle, int stepsPerCycle, double stepLen, const Clock& clk)
    {
        uiStep.store (stepInCycle); uiSteps.store (stepsPerCycle);
        if (hitMask != 0 && ! (hitMask & (1u << HitScatter)))
        {
            uiActions[stepInCycle].store (cur.action);
            return;   // a pad is held: it owns the sound
        }
        const bool scatter = (hitMask & (1u << HitScatter)) != 0;

        if (! scatter && params.snap && stepInCycle == 0)
        {
            holdLeft = 0;
            if (cur.action != Live) startAction (Live, stepLen, clk);
            uiActions[0].store (Live);
            return;
        }
        if (holdLeft > 0 && cur.action != Live)
        {
            --holdLeft;
            uiActions[stepInCycle].store (cur.action);
            return;
        }
        const float pos = (float) stepInCycle / (float) stepsPerCycle;
        const float curve = (1.0f - params.build) + params.build * std::min (1.0f, pos * 1.6f);
        const float prob = scatter ? 1.0f : std::pow (params.amount, 1.3f) * curve;
        int a = Live;
        if (rng.uni() < prob) a = choose();
        if (a != Live) holdLeft = (rng.uni() < params.length) ? 1 + rng.range (3) : 0;
        if (a != Live || cur.action != Live) startAction (a, stepLen, clk);
        uiActions[stepInCycle].store (a);
    }

    int choose()
    {
        const float wR = params.wRepeat, wv[8] = { wR * 0.7f, wR * 0.3f, params.wReverse, params.wPitch * 0.55f, params.wPitch * 0.45f,
                                                   params.wTape * 0.65f, params.wTape * 0.35f, params.wShuffle };
        const int acts[8] = { Repeat, Roll, Reverse, PitchDown, PitchUp, TapeStop, TapeStart, Shuffle };
        float total = params.wGate;
        for (float x : wv) total += x;
        if (total <= 1.0e-6f) return Live;
        float r = rng.uni() * total;
        for (int k = 0; k < 8; ++k) { if (r < wv[k]) return acts[k]; r -= wv[k]; }
        return Gate;
    }

    void beginCrossfade()
    {
        prev = cur; prevActive = true; xf = 0;
    }

    void startAction (int a, double stepLen, const Clock& clk)
    {
        (void) clk;
        beginCrossfade();
        Head h;
        h.action = a;
        const double base = (double) (w - D);
        h.pos = base;
        h.pan = (a == Live) ? 0.0f : params.spread * 0.85f * rng.bi();
        h.panS = prev.panS;
        const double total = stepLen * (1.0 + holdLeft);
        switch (a)
        {
            case Repeat:
            {
                static const int subs[5] = { 1, 2, 2, 3, 4 };
                const int sub = subs[rng.range (5)];
                h.segLen = std::max (64.0, stepLen / sub);
                h.segStart = (sub == 1) ? base - stepLen : base;
                h.pos = h.segStart;
                if (rng.uni() < 0.3f) h.rateMul = std::exp2 (-1.0 / 12.0) ;   // each repeat falls a semitone
                break;
            }
            case Roll:
            {
                const int sub = rng.uni() < 0.5f ? 6 : 8;
                h.segLen = std::max (48.0, stepLen / sub);
                h.segStart = base; h.pos = base;
                if (rng.uni() < 0.35f) h.rateMul = std::exp2 (-0.5 / 12.0);
                break;
            }
            case Reverse:
                h.rate = rng.uni() < 0.25f ? -0.5 : -1.0;
                h.rateMin = -4.0f;
                break;
            case PitchDown:
            {
                static const double r[3] = { 0.5, 0.7491535, 0.6674199 };
                h.rate = r[rng.range (3)];
                break;
            }
            case PitchUp:
            {
                h.rate = rng.uni() < 0.6f ? 2.0 : 1.4983071;
                h.segLen = std::max (64.0, stepLen);
                h.segStart = base - (h.rate - 1.0) * h.segLen;
                h.pos = h.segStart;
                break;
            }
            case TapeStop:
                h.accel = -1.0 / std::max (64.0, total);
                break;
            case TapeStart:
                h.rate = 0.0; h.accel = 1.0 / std::max (64.0, stepLen); h.rateMax = 1.0f;
                h.pos = base - stepLen * 0.5;
                break;
            case Shuffle:
            {
                const int k = 1 + rng.range (7);
                h.pos = base - k * stepLen;
                if (rng.uni() < 0.2f) { h.rate = -1.0; h.rateMin = -1.0f; h.pos = base - (k - 1) * stepLen; }
                break;
            }
            case Gate:
            {
                static const int d[3] = { 2, 3, 4 };
                h.gateLen = std::max (64.0, stepLen / d[rng.range (3)]);
                h.gateGain = 1.0f;
                break;
            }
            default: h.action = Live; h.pan = 0.0f; break;
        }
        cur = h;
    }

    // pads: held = forced action, starts immediately (no waiting for the next step)
    void applyHits (uint32_t mask, const Clock& clk)
    {
        const uint32_t pressed = mask & ~hitMask;
        hitMask = mask;
        const double beat = std::max (256.0, clk.beatSamples);
        const double base = (double) (w - D);
        int hit = -1;
        if (pressed != 0) { for (int k = NumHits - 1; k >= 0; --k) if (pressed & (1u << k)) { hit = k; break; } }
        else if (mask != 0) { for (int k = NumHits - 1; k >= 0; --k) if (mask & (1u << k)) { hit = k; break; } }

        if (hit < 0) { holdLeft = 0; lastHit = -1; if (cur.action != Live) startAction (Live, clk.stepSamples, clk); return; }
        if (pressed == 0 && hit == lastHit) return;   // something else was released, this one keeps going
        lastHit = hit;

        if (hit == HitScatter) { holdLeft = 0; startAction (choose(), std::max (64.0, clk.stepSamples), clk); return; }

        beginCrossfade();
        Head h; h.pos = base; h.panS = prev.panS;
        switch (hit)
        {
            case HitStutter: h.action = Repeat; h.segLen = beat * 0.5; h.segStart = base; break;
            case HitRoll:    h.action = Roll; h.segLen = beat * 0.125; h.segStart = base; break;
            case HitReverse: h.action = Reverse; h.rate = -1.0; h.rateMin = -1.0f; h.segLen = beat * 2.0; h.segStart = base; break;
            case HitTapeStop: h.action = TapeStop; h.accel = -1.0 / beat; break;
            case HitOctDown: h.action = PitchDown; h.rate = 0.5; h.segLen = beat * 0.25; h.segStart = base; h.refresh = true; h.refreshBack = 0.0; break;
            case HitOctUp:   h.action = PitchUp; h.rate = 2.0; h.segLen = beat * 0.25; h.segStart = base - beat * 0.25; h.pos = h.segStart; h.refresh = true; h.refreshBack = beat * 0.25; break;
            default: h.action = Live; break;
        }
        cur = h;
    }

    static constexpr int64_t D = 4;   // tiny fixed delay so the smooth reader never needs future samples
    float sr = 48000.0f, dipLen = 64.0f, gateC = 0.1f, panC = 0.01f;
    History histL, histR;
    int64_t w = 0;
    Head cur, prev;
    bool prevActive = false;
    int xf = 0, xfLen = 240, holdLeft = 0, freeStep = 0, lastHit = -1;
    long long lastStep = -1;
    double freeCount = 0.0;
    uint32_t hitMask = 0, pendingHits = 0;
    Params params;
    Rng rng { 1420u };
};

} // namespace gz
