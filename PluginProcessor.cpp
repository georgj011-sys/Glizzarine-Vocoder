#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const juce::StringArray chaosDivNames { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const double chaosDivPpq[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
const juce::StringArray delayDivNames { "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2" };
const double delayDivBeats[] = { 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };

MidiBinding makeBinding (int kind, int channel, int number, const juce::String& paramID, int mode)
{
    MidiBinding b;
    b.kind = kind; b.channel = channel; b.number = number; b.paramID = paramID; b.mode = mode;
    return b;
}

const char* const setupIds[] = { "in_mode", "mic_level", "in_gate", "smp_level", "smp_mode", "smp_pitch", "smp_reverse", "smp_start",
                                 "smp_length", "smp_trigger", "voc_latch", "level_match", "out_gain", "cloud_freeze",
                                 "hit_stutter", "hit_roll", "hit_reverse", "hit_tapestop", "hit_octdown", "hit_octup", "hit_scatter", "hit_freeze" };
}

// everything the audio needs, read once per block
struct TransmitterProcessor::P
{
    int inMode = 0;
    float mic = 1.0f, gate = 0.0f, smpLevel = 1.0f;
    gz::SamplePlayer::Params smp;
    bool smpTrigger = false;
    gz::DemonVoice::Params demon;
    gz::VocoderSynth::Params voc;
    float vocMix = 0.0f;
    bool latch = false;
    gz::ChaosEngine::Params chaos;
    bool chaosSync = true;
    int chaosDiv = 3;
    float chaosFreeMs = 150.0f;
    uint32_t hits = 0;
    gz::GrainCloud::Params cloud;
    gz::TapeAge::Params tape;
    gz::EchoDelay::Params echo;
    bool dlySync = true;
    int dlyDiv = 3;
    float dlyMs = 375.0f;
    gz::Reverb::Params rev;
    gz::OutputStage::Params out;
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TransmitterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto F = [&l] (const char* id, const char* name, float lo, float hi, float def, float skew = 1.0f, const char* unit = "")
    {
        juce::NormalisableRange<float> r (lo, hi, 0.0f, skew);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
                                                            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto B = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };
    auto C = [&l] (const char* id, const char* name, const juce::StringArray& ch, int def)
    { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, ch, def)); };

    // source
    C ("in_mode", "Input", { "Mono", "Left", "Right", "Stereo" }, 0);
    F ("mic_level", "Mic Level", 0.0f, 2.0f, 1.0f);
    F ("in_gate", "Noise Gate", 0.0f, 1.0f, 0.0f);
    F ("smp_level", "Sample Level", 0.0f, 2.0f, 1.0f);
    C ("smp_mode", "Sample Mode", { "Off", "Loop with Song", "Free Loop", "One-Shot" }, 0);
    F ("smp_pitch", "Sample Speed", -24.0f, 24.0f, 0.0f, 1.0f, "st");
    B ("smp_reverse", "Sample Reverse", false);
    F ("smp_start", "Sample Start", 0.0f, 1.0f, 0.0f);
    F ("smp_length", "Sample Length", 0.0f, 1.0f, 1.0f);
    B ("smp_trigger", "Play Sample", false);

    // voice
    F ("demon_mix", "Voice FX", 0.0f, 1.0f, 0.0f);
    F ("pitch", "Pitch", -24.0f, 24.0f, 0.0f, 1.0f, "st");
    F ("formant", "Formant", -24.0f, 24.0f, 0.0f, 1.0f, "st");
    F ("growl", "Growl", 0.0f, 1.0f, 0.0f);
    F ("metal", "Metal", 0.0f, 1.0f, 0.0f);
    F ("metal_hz", "Metal Tone", 30.0f, 1000.0f, 110.0f, 0.35f, "Hz");
    F ("radio", "Radio", 0.0f, 1.0f, 0.0f);

    // vocoder
    F ("voc_mix", "Vocoder", 0.0f, 1.0f, 0.8f);
    C ("voc_wave", "Synth", { "Warm Saw", "Hollow", "Choir", "Glass", "Organ", "Air" }, 0);
    F ("voc_detune", "Detune", 0.0f, 1.0f, 0.35f);
    F ("voc_wobble", "Wobble", 0.0f, 1.0f, 0.3f);
    F ("voc_shift", "Band Shift", -1.0f, 1.0f, 0.0f);
    F ("voc_response", "Smooth", 0.0f, 1.0f, 0.35f);
    F ("voc_sib", "S / T", 0.0f, 1.0f, 0.35f);
    F ("voc_attack", "Attack", 0.003f, 2.0f, 0.01f, 0.3f, "s");
    F ("voc_release", "Release", 0.03f, 6.0f, 0.4f, 0.3f, "s");
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "voc_octave", 1 }, "Octave", -2, 2, 0));
    F ("voc_sub", "Sub", 0.0f, 1.0f, 0.0f);
    F ("voc_width", "Synth Width", 0.0f, 1.0f, 0.7f);
    B ("voc_latch", "Latch", false);

    // chaos
    F ("chaos_amount", "Chaos", 0.0f, 1.0f, 0.0f);
    B ("chaos_sync", "Sync", true);
    C ("chaos_div", "Step", chaosDivNames, 3);
    F ("chaos_free_ms", "Free Step", 30.0f, 1000.0f, 150.0f, 0.5f, "ms");
    B ("chaos_snap", "Back on the 1", true);
    C ("chaos_bars", "Every", { "1 bar", "2 bars", "4 bars" }, 0);
    F ("chaos_build", "Build", 0.0f, 1.0f, 0.3f);
    F ("chaos_length", "Hold", 0.0f, 1.0f, 0.3f);
    F ("chaos_spread", "Spread", 0.0f, 1.0f, 0.5f);
    F ("w_repeat", "Repeat", 0.0f, 1.0f, 0.6f);
    F ("w_reverse", "Reverse", 0.0f, 1.0f, 0.6f);
    F ("w_pitch", "Pitch Jump", 0.0f, 1.0f, 0.6f);
    F ("w_tape", "Tape Stop", 0.0f, 1.0f, 0.6f);
    F ("w_shuffle", "Shuffle", 0.0f, 1.0f, 0.6f);
    F ("w_gate", "Gate", 0.0f, 1.0f, 0.6f);
    B ("hit_stutter", "Hit: Stutter", false);
    B ("hit_roll", "Hit: Roll", false);
    B ("hit_reverse", "Hit: Reverse", false);
    B ("hit_tapestop", "Hit: Tape Stop", false);
    B ("hit_octdown", "Hit: Octave Down", false);
    B ("hit_octup", "Hit: Octave Up", false);
    B ("hit_scatter", "Hit: Scatter", false);
    B ("hit_freeze", "Hit: Freeze", false);

    // cloud
    F ("cloud_mix", "Cloud", 0.0f, 1.0f, 0.0f);
    F ("cloud_size", "Grain Size", 0.02f, 0.5f, 0.12f, 0.5f, "s");
    F ("cloud_density", "Density", 0.0f, 1.0f, 0.5f);
    F ("cloud_pitch", "Octaves", 0.0f, 1.0f, 0.3f);
    F ("cloud_reverse", "Backwards", 0.0f, 1.0f, 0.2f);
    F ("cloud_spread", "Cloud Width", 0.0f, 1.0f, 0.8f);
    B ("cloud_freeze", "Freeze", false);

    // tape
    F ("tape_wow", "Wow", 0.0f, 1.0f, 0.0f);
    F ("tape_flutter", "Flutter", 0.0f, 1.0f, 0.0f);
    F ("tape_drive", "Saturation", 0.0f, 1.0f, 0.0f);
    F ("tape_hiss", "Hiss", 0.0f, 1.0f, 0.0f);
    F ("lofi_crush", "Bit Crush", 0.0f, 1.0f, 0.0f);
    F ("lofi_rate", "Downsample", 0.0f, 1.0f, 0.0f);
    F ("tone_dark", "Darken", 0.0f, 1.0f, 0.0f);

    // space
    F ("dly_mix", "Echo", 0.0f, 1.0f, 0.0f);
    B ("dly_sync", "Echo Sync", true);
    C ("dly_div", "Echo Time", delayDivNames, 3);
    F ("dly_ms", "Echo ms", 20.0f, 2000.0f, 375.0f, 0.4f, "ms");
    F ("dly_fb", "Feedback", 0.0f, 0.95f, 0.45f);
    F ("dly_tone", "Echo Dark", 0.0f, 1.0f, 0.4f);
    F ("dly_wobble", "Echo Wobble", 0.0f, 1.0f, 0.2f);
    C ("dly_pitch", "Echo Pitch", { "Off", "Octave Down", "Octave Up" }, 0);
    F ("rev_mix", "Reverb", 0.0f, 1.0f, 0.0f);
    F ("rev_size", "Size", 0.0f, 1.0f, 0.7f);
    F ("rev_damp", "Dark", 0.0f, 1.0f, 0.5f);
    F ("rev_decay", "Decay", 0.3f, 3.0f, 1.0f, 0.6f, "x");
    F ("rev_predelay", "Pre-Delay", 0.0f, 250.0f, 20.0f, 0.6f, "ms");

    // output
    F ("width", "Width", 0.0f, 2.0f, 1.0f);
    B ("bass_mono", "Bass Mono", true);
    B ("level_match", "Level Match", true);
    F ("out_gain", "Output", -24.0f, 6.0f, 0.0f, 1.0f, "dB");
    return l;
}

//==============================================================================
TransmitterProcessor::TransmitterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& s : scope) s.store (0.0f);
    for (auto& b : bands) b.store (0.0f);

    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            paramList.add (r);
            rawValues.push_back (apvts.getRawParameterValue (r->paramID));
            paramIsBool.push_back (dynamic_cast<juce::AudioParameterBool*> (r) != nullptr);
        }
    const int np = paramList.size();
    pendingNorm.reset (new std::atomic<float>[(size_t) np]);
    pendingFlag.reset (new std::atomic<bool>[(size_t) np]);
    for (int i = 0; i < np; ++i) { pendingNorm[(size_t) i].store (0.0f); pendingFlag[(size_t) i].store (false); }
    for (auto& ch : ccTable) for (auto& e : ch) e.store (-1);
    for (auto& ch : noteTable) for (auto& e : ch) e.store (-1);

    formats.registerBasicFormats();
    loadBindings();
    startTimerHz (30);
}

TransmitterProcessor::~TransmitterProcessor() { stopTimer(); }

bool TransmitterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo() || in.isDisabled();
}

void TransmitterProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    const float s = (float) sr;
    demon.prepare (s);
    voc.prepare (s);
    chaos.prepare (s);
    cloud.prepare (s);
    tape.prepare (s);
    echo.prepare (s);
    reverb.prepare (s, maxChunk);
    output.prepare (s);
    sampler.prepare (s);
    for (auto* v : { &bufL, &bufR, &smpL, &smpR, &vocL, &vocR, &keyEnv, &mono }) v->assign ((size_t) maxChunk, 0.0f);
    micSm.setTime (0.03f, s); micSm.reset (apvts.getRawParameterValue ("mic_level")->load());
    smpSm.setTime (0.03f, s); smpSm.reset (apvts.getRawParameterValue ("smp_level")->load());
    vocMixSm.setTime (0.03f, s); vocMixSm.reset (apvts.getRawParameterValue ("voc_mix")->load());
    gateEnv = 0.0f; gateGain = 1.0f;
    physHeld.reset(); sustained.reset();
    setLatencySamples (output.latencySamples() + 4);
}

//==============================================================================
void TransmitterProcessor::readParams (P& p)
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto b = [&v] (const char* id) { return v (id) > 0.5f; };
    auto i = [&v] (const char* id) { return (int) std::lround (v (id)); };

    p.inMode = i ("in_mode");
    p.mic = v ("mic_level"); p.gate = v ("in_gate"); p.smpLevel = v ("smp_level");
    p.smp.mode = i ("smp_mode"); p.smp.semis = v ("smp_pitch"); p.smp.reverse = b ("smp_reverse");
    p.smp.start = v ("smp_start"); p.smp.length = v ("smp_length");
    p.smpTrigger = b ("smp_trigger");

    p.demon.mix = v ("demon_mix"); p.demon.pitch = v ("pitch"); p.demon.formant = v ("formant");
    p.demon.growl = v ("growl"); p.demon.metal = v ("metal"); p.demon.metalHz = v ("metal_hz"); p.demon.radio = v ("radio");

    p.vocMix = v ("voc_mix");
    p.voc.wave = i ("voc_wave"); p.voc.detune = v ("voc_detune"); p.voc.wobble = v ("voc_wobble");
    p.voc.shift = v ("voc_shift"); p.voc.response = v ("voc_response"); p.voc.sibilance = v ("voc_sib");
    p.voc.attack = v ("voc_attack"); p.voc.release = v ("voc_release"); p.voc.octave = i ("voc_octave");
    p.voc.sub = v ("voc_sub"); p.voc.width = v ("voc_width"); p.voc.bend = bendSemis;
    p.latch = b ("voc_latch");

    p.chaos.amount = v ("chaos_amount"); p.chaos.build = v ("chaos_build"); p.chaos.length = v ("chaos_length");
    p.chaos.spread = v ("chaos_spread");
    p.chaos.wRepeat = v ("w_repeat"); p.chaos.wReverse = v ("w_reverse"); p.chaos.wPitch = v ("w_pitch");
    p.chaos.wTape = v ("w_tape"); p.chaos.wShuffle = v ("w_shuffle"); p.chaos.wGate = v ("w_gate");
    p.chaos.snap = b ("chaos_snap");
    static const int barsTable[3] = { 1, 2, 4 };
    p.chaos.snapBars = barsTable[juce::jlimit (0, 2, i ("chaos_bars"))];
    p.chaosSync = b ("chaos_sync"); p.chaosDiv = juce::jlimit (0, 5, i ("chaos_div")); p.chaosFreeMs = v ("chaos_free_ms");
    static const char* const hitNames[7] = { "hit_stutter", "hit_roll", "hit_reverse", "hit_tapestop", "hit_octdown", "hit_octup", "hit_scatter" };
    p.hits = 0;
    for (int k = 0; k < 7; ++k) if (b (hitNames[k])) p.hits |= (1u << k);

    p.cloud.mix = v ("cloud_mix"); p.cloud.size = v ("cloud_size"); p.cloud.density = v ("cloud_density");
    p.cloud.pitch = v ("cloud_pitch"); p.cloud.reverse = v ("cloud_reverse"); p.cloud.spread = v ("cloud_spread");
    p.cloud.freeze = b ("cloud_freeze") || b ("hit_freeze");
    if (b ("hit_freeze")) p.cloud.mix = std::max (p.cloud.mix, 0.7f);

    p.tape.wow = v ("tape_wow"); p.tape.flutter = v ("tape_flutter"); p.tape.drive = v ("tape_drive"); p.tape.hiss = v ("tape_hiss");
    p.tape.crush = v ("lofi_crush"); p.tape.downsample = v ("lofi_rate"); p.tape.dark = v ("tone_dark");

    p.echo.mix = v ("dly_mix"); p.echo.feedback = v ("dly_fb"); p.echo.tone = v ("dly_tone"); p.echo.wobble = v ("dly_wobble");
    p.echo.pitch = i ("dly_pitch") == 1 ? -1 : (i ("dly_pitch") == 2 ? 1 : 0);
    p.dlySync = b ("dly_sync"); p.dlyDiv = juce::jlimit (0, 7, i ("dly_div")); p.dlyMs = v ("dly_ms");

    p.rev.mix = v ("rev_mix"); p.rev.size = v ("rev_size"); p.rev.damp = v ("rev_damp"); p.rev.decay = v ("rev_decay");
    p.rev.predelayMs = v ("rev_predelay");

    p.out.width = v ("width"); p.out.bassMono = b ("bass_mono"); p.out.levelMatch = b ("level_match"); p.out.outDb = v ("out_gain");
}

//==============================================================================
void TransmitterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    // host clock
    hostPlaying = false; bpm = 120.0; barPpq = 4.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bb = pos->getBpm()) bpm = *bb;
            hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) blockPpq = *q;
            if (auto ts = pos->getTimeSignature()) barPpq = ts->numerator * 4.0 / (double) juce::jmax (1, ts->denominator);
            if (auto t = pos->getTimeInSeconds()) hostSeconds = *t;
        }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    barPpq = juce::jlimit (0.5, 32.0, barPpq);
    ppqPerSample = bpm / 60.0 / sr;
    bpmShown = (float) bpm; hostPlayingShown = hostPlaying;

    P p;
    readParams (p);

    // latch switched off: let go of everything you are not holding
    if (lastLatch && ! p.latch)
        for (int k = 0; k < 128; ++k) if (! physHeld[(size_t) k]) voc.noteOff (k);
    lastLatch = p.latch;

    if (p.smpTrigger && ! lastSmpTrigger) sampler.trigger();
    lastSmpTrigger = p.smpTrigger;

    int pos = 0;
    for (const auto meta : midi)
    {
        const int ev = juce::jlimit (0, n, meta.samplePosition);
        if (ev > pos) { processRange (pos, ev - pos, p, buffer, buffer); pos = ev; }
        handleMidi (meta.getMessage());
        p.voc.bend = bendSemis;
    }
    if (pos < n) processRange (pos, n - pos, p, buffer, buffer);
    midi.clear();

    keysHeld = (int) physHeld.count();
    if (! hostPlaying) blockPpq += n * ppqPerSample;
    for (int b = 0; b < gz::VocoderSynth::numBands; ++b) bands[(size_t) b].store (voc.bandLevel (b));
    gainReduction = -output.currentReductionDb();
    levelMatchDb = output.currentMatchDb();
}

void TransmitterProcessor::processRange (int start, int len, const P& p, const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out)
{
    const int inCh = getTotalNumInputChannels();
    const float s = (float) sr;
    while (len > 0)
    {
        const int n = juce::jmin (len, maxChunk);
        const float* inL = inCh > 0 ? in.getReadPointer (0, start) : nullptr;
        const float* inR = inCh > 1 ? in.getReadPointer (1, start) : inL;

        // ---- 1. source: mic (with optional gate) + sample
        const float gateThr = gz::dbToGain (-80.0f + 50.0f * p.gate);
        const float gAtk = gz::onePoleCoef (0.002f, s), gRel = gz::onePoleCoef (0.08f, s);
        float peakIn = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float l = inL != nullptr ? inL[i] : 0.0f, r = inR != nullptr ? inR[i] : 0.0f;
            switch (p.inMode)
            {
                case 0: { const float m = 0.5f * (l + r); l = r = m; break; }
                case 1: r = l; break;
                case 2: l = r; break;
                default: break;
            }
            const float mg = micSm.next (p.mic);
            l *= mg; r *= mg;
            if (p.gate > 0.001f)
            {
                const float a = std::max (std::abs (l), std::abs (r));
                gateEnv += (a > gateEnv ? gAtk : gRel) * (a - gateEnv);
                const float target = gateEnv > gateThr ? 1.0f : 0.0f;
                gateGain += (target > gateGain ? gAtk * 0.5f : gRel * 0.5f) * (target - gateGain);
                l *= gateGain; r *= gateGain;
            }
            bufL[(size_t) i] = gz::sanitize (l); bufR[(size_t) i] = gz::sanitize (r);
        }
        {
            juce::SpinLock::ScopedTryLockType tl (sampleLock);
            if (tl.isLocked())
                sampler.render (sampleData.get(), smpL.data(), smpR.data(), n, p.smp, hostPlaying, hostSeconds + (double) start / sr);
            else { std::fill (smpL.begin(), smpL.begin() + n, 0.0f); std::fill (smpR.begin(), smpR.begin() + n, 0.0f); }
        }
        smpProgress = sampler.progress();
        for (int i = 0; i < n; ++i)
        {
            const float sg = smpSm.next (p.smpLevel);
            bufL[(size_t) i] += smpL[(size_t) i] * sg;
            bufR[(size_t) i] += smpR[(size_t) i] * sg;
            peakIn = std::max (peakIn, std::max (std::abs (bufL[(size_t) i]), std::abs (bufR[(size_t) i])));
        }
        meterIn = std::max (peakIn, meterIn.load() * 0.9f);
        output.measureInput (bufL.data(), bufR.data(), n);

        // ---- 2. voice
        demon.process (bufL.data(), bufR.data(), n, p.demon);

        // ---- 3. vocoder (only replaces the voice while keys sound)
        for (int i = 0; i < n; ++i) mono[(size_t) i] = 0.5f * (bufL[(size_t) i] + bufR[(size_t) i]);
        voc.setParams (p.voc);
        voc.process (mono.data(), vocL.data(), vocR.data(), keyEnv.data(), n);
        for (int i = 0; i < n; ++i)
        {
            const float vm = vocMixSm.next (p.vocMix);
            const float k = keyEnv[(size_t) i] * vm;
            bufL[(size_t) i] = bufL[(size_t) i] * (1.0f - k) + vocL[(size_t) i] * vm;
            bufR[(size_t) i] = bufR[(size_t) i] * (1.0f - k) + vocR[(size_t) i] * vm;
        }

        // ---- 4. chaos
        gz::ChaosEngine::Clock clk;
        const double beatSamples = 60.0 / bpm * sr;
        clk.beatSamples = beatSamples;
        clk.ppqPerSample = ppqPerSample;
        clk.ppq = blockPpq + (double) start * ppqPerSample;
        if (p.chaosSync)
        {
            clk.synced = hostPlaying;
            clk.stepPpq = chaosDivPpq[p.chaosDiv];
            clk.barPpq = barPpq;
            clk.stepSamples = clk.stepPpq * beatSamples;
        }
        else
        {
            clk.synced = false;
            clk.stepPpq = 0.25; clk.barPpq = 4.0;
            clk.stepSamples = juce::jmax (32.0, (double) p.chaosFreeMs * 0.001 * sr);
        }
        chaos.setHits (p.hits);
        chaos.process (bufL.data(), bufR.data(), n, p.chaos, clk);

        // ---- 5. texture
        cloud.process (bufL.data(), bufR.data(), n, p.cloud);
        tape.process (bufL.data(), bufR.data(), n, p.tape);

        // ---- 6. space
        gz::EchoDelay::Params ep = p.echo;
        ep.timeSamples = (float) (p.dlySync ? delayDivBeats[p.dlyDiv] * beatSamples : (double) p.dlyMs * 0.001 * sr);
        echo.process (bufL.data(), bufR.data(), n, ep);
        reverb.process (bufL.data(), bufR.data(), n, p.rev);

        // ---- 7. output
        output.process (bufL.data(), bufR.data(), n, p.out);

        float* oL = out.getWritePointer (0, start);
        float* oR = out.getNumChannels() > 1 ? out.getWritePointer (1, start) : nullptr;
        float peakOut = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            oL[i] = bufL[(size_t) i];
            if (oR != nullptr) oR[i] = bufR[(size_t) i];
            peakOut = std::max (peakOut, std::max (std::abs (bufL[(size_t) i]), std::abs (bufR[(size_t) i])));
            if (++scopeDecim >= 4)
            {
                scopeDecim = 0;
                const int wi = scopeWrite.load();
                scope[(size_t) wi].store (0.5f * (bufL[(size_t) i] + bufR[(size_t) i]));
                scopeWrite.store ((wi + 1) % scopeSize);
            }
        }
        meterOut = std::max (peakOut, meterOut.load() * 0.9f);

        start += n; len -= n;
    }
}

//==============================================================================
void TransmitterProcessor::vocNoteOn (int note, float vel)
{
    const bool latch = apvts.getRawParameterValue ("voc_latch")->load() > 0.5f;
    if (latch && physHeld.none()) voc.allOff();   // latch: a new chord replaces the held one
    physHeld.set ((size_t) note);
    sustained.reset ((size_t) note);
    voc.noteOn (note, vel);
}

void TransmitterProcessor::vocNoteOff (int note)
{
    physHeld.reset ((size_t) note);
    if (apvts.getRawParameterValue ("voc_latch")->load() > 0.5f) return;
    if (sustainPedal) { sustained.set ((size_t) note); return; }
    voc.noteOff (note);
}

void TransmitterProcessor::handleMidi (const juce::MidiMessage& m)
{
    const int ch = juce::jlimit (1, 16, m.getChannel()) - 1;

    if (learnIndex.load() >= 0)
    {
        if (m.isController() && m.getControllerNumber() != 64 && m.getControllerNumber() < 120)
        { learnedEvent = (0 << 16) | (ch << 8) | m.getControllerNumber(); learnIndex = -1; return; }
        if (m.isNoteOn())
        { learnedEvent = (1 << 16) | (ch << 8) | m.getNoteNumber(); learnIndex = -1; return; }
    }

    if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        const int e = ccTable[(size_t) ch][(size_t) cc].load();
        if (e >= 0)
        {
            const int idx = e >> 1, mode = e & 1;
            const bool button = paramIsBool[(size_t) idx];
            if (button && mode == 1)
            {
                // toggle on the press only (CC buttons send 127 then 0)
                const bool rising = v >= 64 && ccLast[(size_t) ch][(size_t) cc] < 64;
                if (rising) applyBinding (idx, mode, 1.0f, true, true);
            }
            else applyBinding (idx, mode, (float) v / 127.0f, v >= 64, button);
            ccLast[(size_t) ch][(size_t) cc] = (uint8_t) v;
            return;
        }
        ccLast[(size_t) ch][(size_t) cc] = (uint8_t) v;
        if (cc == 64)
        {
            sustainPedal = v >= 64;
            if (! sustainPedal)
            {
                for (int k = 0; k < 128; ++k)
                    if (sustained[(size_t) k] && ! physHeld[(size_t) k]) voc.noteOff (k);
                sustained.reset();
            }
        }
        else if (cc == 120 || cc == 123) { voc.allOff(); physHeld.reset(); sustained.reset(); }
        return;
    }
    if (m.isNoteOn())
    {
        const int e = noteTable[(size_t) ch][(size_t) m.getNoteNumber()].load();
        if (e >= 0) { applyBinding (e >> 1, e & 1, 1.0f, true, true); return; }
        vocNoteOn (m.getNoteNumber(), m.getFloatVelocity());
        return;
    }
    if (m.isNoteOff())
    {
        const int e = noteTable[(size_t) ch][(size_t) m.getNoteNumber()].load();
        if (e >= 0) { applyBinding (e >> 1, e & 1, 0.0f, false, true); return; }
        vocNoteOff (m.getNoteNumber());
        return;
    }
    if (m.isPitchWheel()) { bendSemis = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f; return; }
    if (m.isAllNotesOff() || m.isAllSoundOff()) { voc.allOff(); physHeld.reset(); sustained.reset(); }
}

// audio thread: the sound changes right away, the host and the knobs follow on the next timer tick
void TransmitterProcessor::applyBinding (int idx, int mode, float value01, bool press, bool isButtonEvent)
{
    if (! juce::isPositiveAndBelow (idx, paramList.size())) return;
    auto* prm = paramList[idx];
    float norm;
    if (isButtonEvent)
    {
        const float cur = prm->getValue();
        if (mode == 1) { if (! press) return; norm = cur > 0.5f ? 0.0f : 1.0f; }
        else norm = press ? 1.0f : 0.0f;
    }
    else norm = juce::jlimit (0.0f, 1.0f, value01);
    rawValues[(size_t) idx]->store (prm->convertFrom0to1 (norm));
    pendingNorm[(size_t) idx].store (norm);
    pendingFlag[(size_t) idx].store (true);
}

//==============================================================================
// MIDI learn + global map
const juce::StringArray& TransmitterProcessor::mainKnobIds()
{
    static const juce::StringArray ids { "chaos_amount", "pitch", "formant", "cloud_mix", "tape_wow", "lofi_crush", "metal", "dly_mix", "rev_mix" };
    return ids;
}
const juce::StringArray& TransmitterProcessor::mainFaderIds()
{
    static const juce::StringArray ids { "voc_mix", "demon_mix", "growl", "chaos_build", "cloud_pitch", "tape_drive", "radio", "dly_fb", "rev_size" };
    return ids;
}
const juce::StringArray& TransmitterProcessor::hitIds()
{
    static const juce::StringArray ids { "hit_stutter", "hit_roll", "hit_reverse", "hit_tapestop", "hit_octdown", "hit_octup", "hit_scatter", "hit_freeze" };
    return ids;
}

juce::File TransmitterProcessor::dataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Glizzarine Transmitter");
}

void TransmitterProcessor::startLearn (const juce::String& paramID)
{
    for (int i = 0; i < paramList.size(); ++i)
        if (paramList[i]->paramID == paramID)
        {
            learnParamId = paramID;
            learnedEvent = -1;
            learnIndex = i;
            return;
        }
}

void TransmitterProcessor::cancelLearn() { learnIndex = -1; learnParamId = {}; quickIndex = -1; }

void TransmitterProcessor::forget (const juce::String& paramID)
{
    for (int i = bindings.size(); --i >= 0;) if (bindings.getReference (i).paramID == paramID) bindings.remove (i);
    rebuildMidiTables(); saveBindings();
}

void TransmitterProcessor::removeBinding (int index)
{
    if (juce::isPositiveAndBelow (index, bindings.size())) { bindings.remove (index); rebuildMidiTables(); saveBindings(); }
}

juce::String TransmitterProcessor::bindingText (const juce::String& paramID) const
{
    juce::StringArray s;
    for (auto& b : bindings) if (b.paramID == paramID) s.add (b.describe());
    return s.joinIntoString (", ");
}

int TransmitterProcessor::bindingMode (const juce::String& paramID) const
{
    for (auto& b : bindings) if (b.paramID == paramID) return b.mode;
    return 0;
}

void TransmitterProcessor::setBindingMode (const juce::String& paramID, int mode)
{
    for (auto& b : bindings) if (b.paramID == paramID) b.mode = mode;
    rebuildMidiTables(); saveBindings();
}

void TransmitterProcessor::clearAllBindings() { bindings.clear(); rebuildMidiTables(); saveBindings(); }

void TransmitterProcessor::resetKeyLabDefaults()
{
    // Arturia KeyLab Essential 61, factory "User" map: 9 encoders, 9 faders, pads on channel 10 from C1.
    // If your KeyLab sends something else, use Quick Learn once - it is saved for every project.
    bindings.clear();
    static const int knobCc[9] = { 74, 71, 76, 77, 93, 18, 19, 16, 17 };
    static const int faderCc[9] = { 73, 75, 79, 72, 80, 81, 82, 83, 85 };
    for (int k = 0; k < 9; ++k)
    {
        bindings.add (makeBinding (0, 0, knobCc[k], mainKnobIds()[k], 0));
        bindings.add (makeBinding (0, 0, faderCc[k], mainFaderIds()[k], 0));
    }
    for (int k = 0; k < hitIds().size(); ++k) bindings.add (makeBinding (1, 10, 36 + k, hitIds()[k], 0));
    bindings.add (makeBinding (0, 0, 1, "chaos_amount", 0));   // mod wheel
    rebuildMidiTables(); saveBindings();
}

void TransmitterProcessor::rebuildMidiTables()
{
    for (auto& ch : ccTable) for (auto& e : ch) e.store (-1);
    for (auto& ch : noteTable) for (auto& e : ch) e.store (-1);
    for (auto& b : bindings)
    {
        int idx = -1;
        for (int i = 0; i < paramList.size(); ++i) if (paramList[i]->paramID == b.paramID) { idx = i; break; }
        if (idx < 0 || ! juce::isPositiveAndBelow (b.number, 128)) continue;
        auto& table = b.kind == 0 ? ccTable : noteTable;
        for (int c = 0; c < 16; ++c)
            if (b.channel == 0 || b.channel == c + 1) table[(size_t) c][(size_t) b.number].store (idx * 2 + (b.mode & 1));
    }
    ++bindingsChanged;
}

void TransmitterProcessor::saveBindings()
{
    juce::XmlElement root ("MidiMap");
    root.setAttribute ("version", 1);
    for (auto& b : bindings)
    {
        auto* e = root.createNewChildElement ("Binding");
        e->setAttribute ("kind", b.kind); e->setAttribute ("channel", b.channel); e->setAttribute ("number", b.number);
        e->setAttribute ("param", b.paramID); e->setAttribute ("mode", b.mode);
    }
    const auto f = dataFolder().getChildFile ("MidiMap.xml");
    f.getParentDirectory().createDirectory();
    root.writeTo (f);
}

void TransmitterProcessor::loadBindings()
{
    const auto f = dataFolder().getChildFile ("MidiMap.xml");
    if (! f.existsAsFile()) { resetKeyLabDefaults(); return; }
    bindings.clear();
    if (auto xml = juce::XmlDocument::parse (f))
        for (auto* e : xml->getChildWithTagNameIterator ("Binding"))
            bindings.add (makeBinding (e->getIntAttribute ("kind"), e->getIntAttribute ("channel"), e->getIntAttribute ("number"),
                                       e->getStringAttribute ("param"), e->getIntAttribute ("mode")));
    rebuildMidiTables();
}

void TransmitterProcessor::startQuickLearn()
{
    quickIndex = 0;
    startLearn (mainKnobIds()[0]);
}

static juce::String quickTarget (int q)
{
    if (q < 9) return TransmitterProcessor::mainKnobIds()[q];
    if (q < 18) return TransmitterProcessor::mainFaderIds()[q - 9];
    if (q < 18 + TransmitterProcessor::hitIds().size()) return TransmitterProcessor::hitIds()[q - 18];
    return {};
}

void TransmitterProcessor::skipQuickLearn()
{
    if (quickIndex < 0) return;
    ++quickIndex;
    const auto id = quickTarget (quickIndex);
    if (id.isEmpty()) { cancelLearn(); return; }
    startLearn (id);
}

void TransmitterProcessor::stopQuickLearn() { cancelLearn(); }

juce::String TransmitterProcessor::quickLearnPrompt() const
{
    if (quickIndex < 0) return {};
    juce::String what;
    if (quickIndex < 9) what = "Turn KeyLab KNOB " + juce::String (quickIndex + 1);
    else if (quickIndex < 18) what = "Move KeyLab FADER " + juce::String (quickIndex - 8);
    else what = "Hit KeyLab PAD " + juce::String (quickIndex - 17);
    if (auto* prm = apvts.getParameter (quickTarget (quickIndex))) what << "  ->  " << prm->getName (40);
    return what;
}

void TransmitterProcessor::timerCallback()
{
    // knobs moved from the KeyLab: tell the host (automation, project) and the UI
    for (int i = 0; i < paramList.size(); ++i)
        if (pendingFlag[(size_t) i].exchange (false))
        {
            auto* prm = paramList[i];
            const float v = pendingNorm[(size_t) i].load();
            if (std::abs (prm->getValue() - v) > 1.0e-6f)
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (v);
                prm->endChangeGesture();
            }
        }

    const int ev = learnedEvent.exchange (-1);
    if (ev >= 0 && learnParamId.isNotEmpty())
    {
        MidiBinding b;
        b.kind = (ev >> 16) & 1;
        b.channel = ((ev >> 8) & 15) + 1;
        b.number = ev & 127;
        b.paramID = learnParamId;
        const bool isHit = learnParamId.startsWith ("hit_") || learnParamId == "smp_trigger";
        auto* prm = apvts.getParameter (learnParamId);
        const bool isBool = dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr;
        b.mode = (isBool && ! isHit) ? 1 : 0;
        // one control drives one thing: remove whatever this control did before, and the old link of this knob
        for (int i = bindings.size(); --i >= 0;)
        {
            auto& o = bindings.getReference (i);
            const bool sameControl = o.kind == b.kind && o.number == b.number && (o.channel == 0 || o.channel == b.channel);
            if (sameControl || o.paramID == b.paramID) bindings.remove (i);
        }
        bindings.add (b);
        rebuildMidiTables();
        saveBindings();
        learnParamId = {};
        if (quickIndex >= 0) skipQuickLearn();
    }
}

//==============================================================================
// presets
bool TransmitterProcessor::isSetupParam (const juce::String& id)
{
    for (auto* s : setupIds) if (id == s) return true;
    return false;
}

void TransmitterProcessor::applyPresetValues (const FactoryPreset& fp)
{
    for (auto* prm : paramList)
    {
        if (isSetupParam (prm->paramID)) continue;
        float norm = prm->getDefaultValue();
        for (auto& kv : fp.values) if (prm->paramID == kv.first) { norm = prm->convertTo0to1 (kv.second); break; }
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (norm);
        prm->endChangeGesture();
    }
}

void TransmitterProcessor::setCurrentProgram (int index)
{
    const auto& list = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return;
    currentPreset = index;
    presetName = list[(size_t) index].name;
    applyPresetValues (list[(size_t) index]);
}

const juce::String TransmitterProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) list.size()) ? juce::String (list[(size_t) index].name) : juce::String();
}

juce::File TransmitterProcessor::userPresetFolder() { return dataFolder().getChildFile ("Presets"); }

juce::StringArray TransmitterProcessor::userPresetNames()
{
    juce::StringArray names;
    for (auto& f : userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.gztpreset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool TransmitterProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    juce::XmlElement root ("GlizzarineTransmitterPreset");
    root.setAttribute ("name", clean);
    for (auto* prm : paramList)
    {
        if (isSetupParam (prm->paramID)) continue;
        auto* e = root.createNewChildElement ("P");
        e->setAttribute ("id", prm->paramID);
        e->setAttribute ("v", (double) prm->convertFrom0to1 (prm->getValue()));
    }
    userPresetFolder().createDirectory();
    if (! root.writeTo (userPresetFolder().getChildFile (clean + ".gztpreset"))) return false;
    presetName = clean;
    return true;
}

bool TransmitterProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetFolder().getChildFile (name + ".gztpreset"));
    if (xml == nullptr) return false;
    FactoryPreset fp { "", "", {} };
    std::vector<std::string> keep;   // ids must outlive fp.values
    std::vector<float> vals;
    for (auto* e : xml->getChildWithTagNameIterator ("P"))
    {
        keep.push_back (e->getStringAttribute ("id").toStdString());
        vals.push_back ((float) e->getDoubleAttribute ("v"));
    }
    for (size_t i = 0; i < keep.size(); ++i) fp.values.push_back ({ keep[i].c_str(), vals[i] });
    applyPresetValues (fp);
    presetName = name;
    return true;
}

bool TransmitterProcessor::deleteUserPreset (const juce::String& name)
{
    return userPresetFolder().getChildFile (name + ".gztpreset").deleteFile();
}

//==============================================================================
// sample
bool TransmitterProcessor::loadSample (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr) return false;
    const juce::int64 maxLen = (juce::int64) (reader->sampleRate * 600.0);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len < 16) return false;

    juce::AudioBuffer<float> tmp (2, len);
    tmp.clear();
    reader->read (&tmp, 0, len, 0, true, true);
    if (reader->numChannels < 2) tmp.copyFrom (1, 0, tmp, 0, 0, len);

    // bring every file to the same peak level, so the sample sits next to the mic
    const float peak = tmp.getMagnitude (0, len);
    if (peak > 1.0e-5f) tmp.applyGain (gz::dbToGain (-6.0f) / peak);

    auto data = std::make_unique<gz::SampleData>();
    data->sampleRate = reader->sampleRate;
    data->l.assign (tmp.getReadPointer (0), tmp.getReadPointer (0) + len);
    data->r.assign (tmp.getReadPointer (1), tmp.getReadPointer (1) + len);

    std::vector<float> peaks (400, 0.0f);
    for (int b = 0; b < 400; ++b)
    {
        const int a = (int) ((juce::int64) b * len / 400), e = (int) ((juce::int64) (b + 1) * len / 400);
        float m = 0.0f;
        for (int i = a; i < e; ++i) m = std::max (m, std::max (std::abs (data->l[(size_t) i]), std::abs (data->r[(size_t) i])));
        peaks[(size_t) b] = m;
    }
    { const juce::ScopedLock sl (peakLock); samplePeaks = std::move (peaks); }

    std::unique_ptr<gz::SampleData> old;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        old = std::move (sampleData);
        sampleData = std::move (data);
    }
    sampleFile = f;
    // a freshly loaded sample should be heard: switch from Off to Free Loop
    if (auto* mode = apvts.getParameter ("smp_mode"))
        if (mode->getValue() < 0.01f) mode->setValueNotifyingHost (mode->convertTo0to1 (2.0f));
    return true;
}

void TransmitterProcessor::clearSample()
{
    std::unique_ptr<gz::SampleData> old;
    { const juce::SpinLock::ScopedLockType sl (sampleLock); old = std::move (sampleData); }
    sampleFile = juce::File();
    const juce::ScopedLock sl (peakLock);
    samplePeaks.clear();
}

//==============================================================================
void TransmitterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return;
    xml->setAttribute ("samplePath", sampleFile.getFullPathName());
    xml->setAttribute ("presetName", presetName);
    copyXmlToBinary (*xml, destData);
}

void TransmitterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    const auto path = xml->getStringAttribute ("samplePath");
    presetName = xml->getStringAttribute ("presetName", "Init");
    xml->removeAttribute ("samplePath");
    xml->removeAttribute ("presetName");
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    // momentary pads never come back "held"
    for (auto& id : hitIds()) if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (0.0f);
    if (path.isNotEmpty())
    {
        const juce::File f (path);
        if (f.existsAsFile()) loadSample (f);
    }
}

juce::AudioProcessorEditor* TransmitterProcessor::createEditor() { return new TransmitterEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransmitterProcessor(); }
