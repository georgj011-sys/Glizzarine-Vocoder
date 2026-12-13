#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <array>
#include <bitset>
#include <memory>
#include "Demon.h"
#include "Vocoder.h"
#include "Chaos.h"
#include "Cloud.h"
#include "Tape.h"
#include "Space.h"
#include "Output.h"
#include "Sampler.h"
#include "Presets.h"

#define GZT_VERSION "v1.0"

// one MIDI control linked to one parameter
struct MidiBinding
{
    int kind = 0;        // 0 = CC, 1 = note (pads, keys)
    int channel = 0;     // 1..16, 0 = any channel
    int number = 0;      // CC number or note number
    juce::String paramID;
    int mode = 0;        // buttons: 0 = momentary (held = on), 1 = toggle (press = on/off)

    juce::String describe() const
    {
        juce::String s = kind == 0 ? "CC " + juce::String (number) : juce::MidiMessage::getMidiNoteName (number, true, true, 3);
        s << (channel == 0 ? " (any ch)" : " (ch " + juce::String (channel) + ")");
        return s;
    }
};

class TransmitterProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TransmitterProcessor();
    ~TransmitterProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Glizzarine Transmitter"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // ---------- presets (message thread)
    static juce::File dataFolder();          // Documents\Glizzarine Transmitter
    static juce::File userPresetFolder();
    static juce::StringArray userPresetNames();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String currentPresetName() const { return presetName; }
    static bool isSetupParam (const juce::String& id);

    // ---------- MIDI learn (message thread). Links are saved globally in Documents\Glizzarine Transmitter\MidiMap.xml
    void startLearn (const juce::String& paramID);
    void cancelLearn();
    juce::String learningParam() const { return learnParamId; }
    void forget (const juce::String& paramID);
    juce::String bindingText (const juce::String& paramID) const;
    int bindingMode (const juce::String& paramID) const;
    void setBindingMode (const juce::String& paramID, int mode);
    const juce::Array<MidiBinding>& getBindings() const { return bindings; }
    void removeBinding (int index);
    void resetKeyLabDefaults();
    void clearAllBindings();
    void startQuickLearn();
    void skipQuickLearn();
    void stopQuickLearn();
    bool quickLearnActive() const { return quickIndex >= 0; }
    juce::String quickLearnPrompt() const;
    static const juce::StringArray& mainKnobIds();    // KeyLab knobs 1-9
    static const juce::StringArray& mainFaderIds();   // KeyLab faders 1-9
    static const juce::StringArray& hitIds();         // pads
    int bindingsVersion() const { return bindingsChanged.load(); }

    // ---------- sample (message thread)
    bool loadSample (const juce::File& f);
    void clearSample();
    juce::String getSampleName() const { return sampleFile.getFileName(); }
    std::vector<float> getSamplePeaks() const { const juce::ScopedLock sl (peakLock); return samplePeaks; }
    float sampleProgress() const { return smpProgress.load(); }

    // ---------- display
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f }, gainReduction { 0.0f }, levelMatchDb { 0.0f };
    std::atomic<int> keysHeld { 0 };
    std::atomic<float> bpmShown { 120.0f };
    std::atomic<bool> hostPlayingShown { false };
    static constexpr int scopeSize = 512;
    std::array<std::atomic<float>, scopeSize> scope;
    std::atomic<int> scopeWrite { 0 };
    std::array<std::atomic<float>, gz::VocoderSynth::numBands> bands;
    gz::ChaosEngine chaos;

private:
    struct P;   // parameter snapshot, see .cpp
    void readParams (P& p);
    void processRange (int start, int len, const P& p, const juce::AudioBuffer<float>& buffer, juce::AudioBuffer<float>& out);
    void handleMidi (const juce::MidiMessage& m);
    void applyBinding (int paramIndex, int mode, float value01, bool press, bool isNoteOrButton);
    void rebuildMidiTables();
    void saveBindings();
    void loadBindings();
    void timerCallback() override;
    void applyPresetValues (const FactoryPreset& fp);
    void vocNoteOn (int note, float vel);
    void vocNoteOff (int note);

    gz::DemonVoice demon;
    gz::VocoderSynth voc;
    gz::GrainCloud cloud;
    gz::TapeAge tape;
    gz::EchoDelay echo;
    gz::Reverb reverb;
    gz::OutputStage output;
    gz::SamplePlayer sampler;

    static constexpr int maxChunk = 512;
    std::vector<float> bufL, bufR, smpL, smpR, vocL, vocR, keyEnv, mono;
    double sr = 48000.0;

    // host clock (per block)
    double blockPpq = 0.0, ppqPerSample = 0.0, bpm = 120.0, hostSeconds = 0.0, barPpq = 4.0;
    bool hostPlaying = false;

    // input gate + mic
    float gateEnv = 0.0f, gateGain = 1.0f;
    gz::Smooth micSm, smpSm, vocMixSm;

    // keyboard state
    std::bitset<128> physHeld, sustained;
    bool sustainPedal = false, lastLatch = false;
    float bendSemis = 0.0f;
    bool lastSmpTrigger = false;

    // parameters by index (for MIDI)
    juce::Array<juce::RangedAudioParameter*> paramList;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<bool> paramIsBool;
    std::unique_ptr<std::atomic<float>[]> pendingNorm;
    std::unique_ptr<std::atomic<bool>[]> pendingFlag;

    // MIDI tables: [channel 0..15][number] -> paramIndex * 2 + mode, or -1
    std::array<std::array<std::atomic<int>, 128>, 16> ccTable, noteTable;
    std::array<std::array<uint8_t, 128>, 16> ccLast {};   // last value per CC, to find button presses
    juce::Array<MidiBinding> bindings;
    std::atomic<int> learnIndex { -1 };          // parameter index waiting for MIDI
    std::atomic<int> learnedEvent { -1 };        // kind << 16 | channel << 8 | number
    juce::String learnParamId;
    int quickIndex = -1;
    std::atomic<int> bindingsChanged { 0 };

    // sample data (swapped on the message thread under the lock; audio thread only try-locks)
    juce::SpinLock sampleLock;
    std::unique_ptr<gz::SampleData> sampleData;
    juce::File sampleFile;
    juce::CriticalSection peakLock;
    std::vector<float> samplePeaks;
    std::atomic<float> smpProgress { -1.0f };
    juce::AudioFormatManager formats;

    int currentPreset = 0;
    juce::String presetName { "Init" };
    int scopeDecim = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransmitterProcessor)
};
