// QA for Glizzarine Transmitter. Runs on GitHub Actions after every push.
//  1. every factory preset: no NaN, peak below -0.8 dBFS, loudness close to the other presets, click count
//  2. vocoder key test: fast notes, 16 notes at once (voice stealing), quick releases -> no clicks
//  3. many keys: 1 note vs 12 notes must be about equally loud
//  4. chaos on a pure sine (the hardest case for clicks) at full chaos, every trick
// Exit code 1 if something fails.
#include "PluginProcessor.h"
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>
#include <functional>
#include <string>

static constexpr double SR = 48000.0;
static constexpr int BLOCK = 256;

struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setIsPlaying (playing);
        p.setPpqPosition (ppq);
        p.setTimeInSeconds (ppq * 60.0 / bpm);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

// a singing voice: glottal pulse through moving vowel formants, syllables, a few consonants
struct FakeVoice
{
    gz::Biquad f1, f2, f3, hiss;
    double ph = 0.0, t = 0.0;
    gz::Rng rng { 7u };
    bool steady = false;   // no syllable gaps
    bool sine = false;     // a plain 220 Hz sine instead
    int vowel = -1;

    float next()
    {
        t += 1.0 / SR;
        if (sine) { ph += 220.0 / SR; if (ph >= 1.0) ph -= 1.0; return 0.4f * (float) std::sin (2.0 * 3.14159265358979 * ph); }
        const int syl = (int) (t / 0.25);
        const int v = syl % 4;
        if (v != vowel)
        {
            vowel = v;
            static const float F[4][3] = { { 730, 1090, 2440 }, { 270, 2290, 3010 }, { 300, 870, 2240 }, { 530, 1840, 2480 } };
            f1.bandPass (F[v][0], 6.0f, (float) SR); f2.bandPass (F[v][1], 8.0f, (float) SR); f3.bandPass (F[v][2], 10.0f, (float) SR);
            hiss.highPass (4000.0f, 0.7f, (float) SR);
        }
        const double f0 = 120.0 + 25.0 * std::sin (t * 1.3) + 8.0 * std::sin (t * 5.0);
        ph += f0 / SR; if (ph >= 1.0) ph -= 1.0;
        const float pulse = (float) (ph < 0.08 ? 1.0 - ph / 0.08 : 0.0) - 0.04f;
        float s = f1.process (pulse) * 1.0f + f2.process (pulse) * 0.6f + f3.process (pulse) * 0.35f;
        const double inSyl = std::fmod (t, 0.25);
        float env = 1.0f;
        if (! steady) env = (float) std::min (1.0, std::min (inSyl / 0.03, (0.22 - inSyl) / 0.03)), env = std::max (0.0f, env);
        if (! steady && inSyl > 0.22 && syl % 3 == 0) s += hiss.process (rng.bi()) * 0.3f;   // an "s" between some syllables
        return s * env * 0.5f;
    }
};

struct NoteEvent { double time; int note; bool on; };

struct Result { double peakDb = -200.0, rmsDb = -200.0; int nans = 0, clicks = 0; };

static int countClicks (const std::vector<float>& y, double from)
{
    const int n = (int) y.size(), win = 240;
    std::vector<float> d2 ((size_t) n, 0.0f);
    for (int i = 2; i < n; ++i) d2[(size_t) i] = y[(size_t) i] - 2.0f * y[(size_t) i - 1] + y[(size_t) i - 2];
    std::vector<double> sq ((size_t) n + 1, 0.0);
    for (int i = 0; i < n; ++i) sq[(size_t) i + 1] = sq[(size_t) i] + (double) d2[(size_t) i] * d2[(size_t) i];
    int clicks = 0, last = -100000;
    for (int i = std::max (win + 2, (int) (from * SR)); i < n - win; ++i)
    {
        const double e = sq[(size_t) (i + win)] - sq[(size_t) (i - win)] - ((double) d2[(size_t) i] * d2[(size_t) i]);
        const double localRms = std::sqrt (std::max (0.0, e) / (2.0 * win));
        const double a = std::abs (d2[(size_t) i]);
        if (a > 0.02 && a > 10.0 * localRms && i - last > 200) { ++clicks; last = i; }
    }
    return clicks;
}

static void setParam (TransmitterProcessor& p, const char* id, float realValue)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (realValue));
}

static Result render (TransmitterProcessor& proc, FakeHead& head, FakeVoice& voice, double seconds,
                      const std::vector<NoteEvent>& notes, double measureFrom, double warmup,
                      std::function<void (double)> beforeBlock = nullptr)
{
    Result res;
    juce::AudioBuffer<float> buf (2, BLOCK);
    juce::MidiBuffer midi;
    std::vector<float> outL;
    const int total = (int) ((seconds + warmup) * SR);
    double sumSq = 0.0; long long cnt = 0;
    size_t ni = 0;
    for (int pos = 0; pos < total; pos += BLOCK)
    {
        const int n = std::min (BLOCK, total - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { const float s = voice.next(); buf.setSample (0, i, s); buf.setSample (1, i, s); }
        midi.clear();
        const double t0 = (double) pos / SR - warmup, t1 = (double) (pos + n) / SR - warmup;
        while (ni < notes.size() && notes[ni].time < t1)
        {
            const int off = juce::jlimit (0, n - 1, (int) ((notes[ni].time - t0) * SR));
            midi.addEvent (notes[ni].on ? juce::MidiMessage::noteOn (1, notes[ni].note, (juce::uint8) 100)
                                        : juce::MidiMessage::noteOff (1, notes[ni].note), off);
            ++ni;
        }
        if (beforeBlock) beforeBlock (t0);
        proc.processBlock (buf, midi);
        head.ppq += n / SR * head.bpm / 60.0;
        if (t0 < 0.0) continue;
        for (int i = 0; i < n; ++i)
        {
            const float l = buf.getSample (0, i), r = buf.getSample (1, i);
            if (! std::isfinite (l) || ! std::isfinite (r)) { ++res.nans; continue; }
            outL.push_back (0.5f * (l + r));
            res.peakDb = std::max (res.peakDb, (double) gz::gainToDb (std::max (std::abs (l), std::abs (r))));
            if (t0 >= measureFrom) { sumSq += 0.5 * (l * l + r * r); ++cnt; }
        }
    }
    res.rmsDb = cnt > 0 ? 10.0 * std::log10 (std::max (1.0e-20, sumSq / (double) cnt)) : -200.0;
    res.clicks = countClicks (outL, 0.5);
    return res;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    int failures = 0;

    // ------------------------------------------------------------ 1. presets
    std::printf ("\n=== 1. FACTORY PRESETS (8 s voice + chords, clusters, fast notes) ===\n");
    std::printf ("%-28s %9s %9s %6s %6s\n", "preset", "peak dB", "rms dB", "nan", "clicks");
    std::vector<NoteEvent> song;
    for (int k : { 48, 52, 55 }) { song.push_back ({ 1.0, k, true }); song.push_back ({ 2.5, k, false }); }
    for (int k = 0; k < 12; ++k) { song.push_back ({ 3.0 + k * 0.01, 48 + k * 2, true }); song.push_back ({ 4.5, 48 + k * 2, false }); }
    for (int s = 0; s < 24; ++s) { const int k = 60 + (s % 4) * 3; song.push_back ({ 5.0 + s * 0.0625, k, true }); song.push_back ({ 5.0 + s * 0.0625 + 0.05, k, false }); }
    std::sort (song.begin(), song.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.time < b.time; });

    std::vector<double> loud;
    std::vector<std::string> names;
    for (int pi = 0; pi < (int) factoryPresets().size(); ++pi)
    {
        TransmitterProcessor proc;
        FakeHead head;
        proc.setPlayHead (&head);
        proc.prepareToPlay (SR, BLOCK);
        proc.setCurrentProgram (pi);
        FakeVoice voice;
        const auto r = render (proc, head, voice, 8.0, song, 0.5, 4.0);
        std::printf ("%-28s %9.2f %9.2f %6d %6d\n", factoryPresets()[(size_t) pi].name, r.peakDb, r.rmsDb, r.nans, r.clicks);
        if (r.nans > 0) { std::printf ("   FAIL: NaN/Inf in output\n"); ++failures; }
        if (r.peakDb > -0.8) { std::printf ("   FAIL: peak above -0.8 dBFS\n"); ++failures; }
        loud.push_back (r.rmsDb);
        names.push_back (factoryPresets()[(size_t) pi].name);
    }
    auto sorted = loud; std::sort (sorted.begin(), sorted.end());
    const double median = sorted[sorted.size() / 2];
    std::printf ("loudness median %.2f dB\n", median);
    for (size_t i = 0; i < loud.size(); ++i)
    {
        const double d = loud[i] - median;
        if (std::abs (d) > 4.0) { std::printf ("   FAIL: %s is %.1f dB away from the other presets\n", names[i].c_str(), d); ++failures; }
        else if (std::abs (d) > 2.0) std::printf ("   note: %s is %.1f dB away from the median\n", names[i].c_str(), d);
    }

    // ------------------------------------------------------------ 2. vocoder clicks
    std::printf ("\n=== 2. VOCODER NOTE ON/OFF CLICKS (steady vowel, no reverb/echo) ===\n");
    {
        TransmitterProcessor proc;
        FakeHead head; head.playing = false;
        proc.setPlayHead (&head);
        proc.prepareToPlay (SR, BLOCK);
        proc.setCurrentProgram (0);
        setParam (proc, "voc_mix", 1.0f);
        setParam (proc, "voc_release", 0.03f);   // the shortest release: the hardest case
        setParam (proc, "voc_attack", 0.003f);
        std::vector<NoteEvent> ev;
        ev.push_back ({ 0.5, 60, true }); ev.push_back ({ 1.0, 60, false });
        ev.push_back ({ 1.2, 62, true }); ev.push_back ({ 1.25, 62, false });
        for (int k = 0; k < 16; ++k) { ev.push_back ({ 2.0, 40 + k * 3, true }); ev.push_back ({ 2.02, 40 + k * 3, false }); }
        for (int k = 0; k < 16; ++k) ev.push_back ({ 3.0 + k * 0.01, 36 + k * 4, true });   // more than 12 voices: stealing
        for (int k = 0; k < 16; ++k) ev.push_back ({ 4.0, 36 + k * 4, false });
        for (int s = 0; s < 40; ++s) { ev.push_back ({ 5.0 + s * 0.03, 64, true }); ev.push_back ({ 5.0 + s * 0.03 + 0.015, 64, false }); }
        std::sort (ev.begin(), ev.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.time < b.time; });
        FakeVoice voice; voice.steady = true;
        const auto r = render (proc, head, voice, 7.0, ev, 0.5, 1.0);
        std::printf ("clicks %d  peak %.2f dB  nan %d\n", r.clicks, r.peakDb, r.nans);
        if (r.clicks > 0 || r.nans > 0) { std::printf ("   FAIL\n"); ++failures; }
    }

    // ------------------------------------------------------------ 3. many keys
    std::printf ("\n=== 3. ONE KEY vs TWELVE KEYS (level match off) ===\n");
    {
        double rms[2] {};
        for (int c = 0; c < 2; ++c)
        {
            TransmitterProcessor proc;
            FakeHead head; head.playing = false;
            proc.setPlayHead (&head);
            proc.prepareToPlay (SR, BLOCK);
            proc.setCurrentProgram (0);
            setParam (proc, "voc_mix", 1.0f);
            setParam (proc, "level_match", 0.0f);
            std::vector<NoteEvent> ev;
            const int count = c == 0 ? 1 : 12;
            for (int k = 0; k < count; ++k) ev.push_back ({ 0.2, 48 + k * 3, true });
            FakeVoice voice; voice.steady = true;
            rms[c] = render (proc, head, voice, 4.0, ev, 1.5, 0.5).rmsDb;
        }
        std::printf ("1 key %.2f dB, 12 keys %.2f dB, difference %.2f dB\n", rms[0], rms[1], rms[1] - rms[0]);
        if (std::abs (rms[1] - rms[0]) > 4.0) { std::printf ("   FAIL: too big\n"); ++failures; }
    }

    // ------------------------------------------------------------ 4. chaos on a sine
    std::printf ("\n=== 4. CHAOS ON A PURE SINE (every trick, full chaos) ===\n");
    for (int synced = 0; synced < 2; ++synced)
    {
        TransmitterProcessor proc;
        FakeHead head; head.playing = synced == 1;
        proc.setPlayHead (&head);
        proc.prepareToPlay (SR, BLOCK);
        proc.setCurrentProgram (0);
        setParam (proc, "chaos_amount", 1.0f);
        setParam (proc, "chaos_length", 0.5f);
        setParam (proc, "chaos_sync", synced ? 1.0f : 0.0f);
        setParam (proc, "chaos_free_ms", 110.0f);
        setParam (proc, "level_match", 0.0f);
        FakeVoice voice; voice.sine = true;
        const auto r = render (proc, head, voice, 12.0, {}, 0.5, 1.0);
        std::printf ("%s: clicks %d  peak %.2f dB  nan %d\n", synced ? "synced to host" : "free clock", r.clicks, r.peakDb, r.nans);
        if (r.clicks > 0 || r.nans > 0) { std::printf ("   FAIL\n"); ++failures; }
    }

    // ------------------------------------------------------------ 5. pads
    std::printf ("\n=== 5. PADS ON A SINE (press / release every pad) ===\n");
    {
        TransmitterProcessor proc;
        FakeHead head;
        proc.setPlayHead (&head);
        proc.prepareToPlay (SR, BLOCK);
        proc.setCurrentProgram (0);
        setParam (proc, "level_match", 0.0f);
        FakeVoice voice; voice.sine = true;
        const auto& ids = TransmitterProcessor::hitIds();
        // every pad: pressed for 1.3 s, then 0.7 s rest, starting at 1 s
        auto script = [&proc, &ids] (double t)
        {
            for (int k = 0; k < ids.size(); ++k)
            {
                const double s = 1.0 + k * 2.0;
                setParam (proc, ids[k].toRawUTF8(), (t >= s && t < s + 1.3) ? 1.0f : 0.0f);
            }
        };
        const auto r = render (proc, head, voice, 1.0 + ids.size() * 2.0 + 1.0, {}, 0.5, 0.5, script);
        const int clicks = r.clicks;
        std::printf ("clicks %d  peak %.2f dB  nan %d\n", clicks, r.peakDb, r.nans);
        if (clicks > 0) { std::printf ("   FAIL\n"); ++failures; }
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
