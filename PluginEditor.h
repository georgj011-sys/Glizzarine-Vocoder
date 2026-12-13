#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// colours: faded 70s film - warm paper, rust orange, washed teal
namespace Pal
{
const juce::Colour bg       { 0xff17150f };
const juce::Colour panel    { 0xff221f18 };
const juce::Colour panelHi  { 0xff2e2a21 };
const juce::Colour cream    { 0xffe9dcc0 };
const juce::Colour dim      { 0xff8d836d };
const juce::Colour orange   { 0xffe0915a };
const juce::Colour teal     { 0xff76ab9d };
const juce::Colour red      { 0xffd0614b };
const juce::Colour learn    { 0xfff2c14e };
}

inline juce::Font uiFont (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

class TransmitterLook : public juce::LookAndFeel_V4
{
public:
    TransmitterLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (12.5f, true); }
};

// one control (knob, fader, switch, menu or pad) with name, value and MIDI learn on right click
class ParamControl : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    enum Kind { Knob, Fader, Switch, Menu, Pad };
    ParamControl (TransmitterProcessor& p, const juce::String& paramID, Kind kind, const juce::String& caption = {});
    ~ParamControl() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void showLearnMenu();

    const juce::String id;
    const Kind kind;

private:
    void timerCallback() override;
    juce::String valueText() const;

    TransmitterProcessor& proc;
    juce::RangedAudioParameter* prm = nullptr;
    juce::String caption;
    juce::Slider slider;
    juce::ToggleButton toggle;
    juce::ComboBox combo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    bool learning = false, mapped = false, padDown = false, lit = false;
    float flash = 0.0f, lastVal = -1.0f;
    int lastVersion = -1;
};

// the chaos step grid, the output scope and the vocoder bands
class TransmissionView : public juce::Component, private juce::Timer
{
public:
    explicit TransmissionView (TransmitterProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    TransmitterProcessor& proc;
};

class SampleView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit SampleView (TransmitterProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
private:
    void timerCallback() override { repaint(); }
    TransmitterProcessor& proc;
    juce::TextButton loadBtn { "LOAD FILE" }, clearBtn { "CLEAR" };
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
};

class MidiPage : public juce::Component, private juce::Timer, private juce::ListBoxModel
{
public:
    explicit MidiPage (TransmitterProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    TransmitterProcessor& proc;
    juce::TextButton quickBtn { "QUICK LEARN KEYLAB" }, skipBtn { "SKIP" }, stopBtn { "STOP" },
                     defaultsBtn { "KEYLAB DEFAULTS" }, clearBtn { "CLEAR ALL" }, removeBtn { "REMOVE SELECTED" }, folderBtn { "OPEN FOLDER" };
    juce::ListBox list;
    juce::String promptText;
    int lastVersion = -1;
};

class TransmitterEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit TransmitterEditor (TransmitterProcessor&);
    ~TransmitterEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    struct Row
    {
        int page = 0;
        juce::String title;
        std::vector<ParamControl*> items;
        int height = 112;
        juce::Rectangle<int> area;
    };

    void timerCallback() override;
    void showPage (int index);
    void showPresetMenu();
    void stepPreset (int delta);
    void savePresetDialog();
    void addRow (int page, const juce::String& title, std::initializer_list<std::pair<const char*, ParamControl::Kind>> items, int height = 112);
    bool pageHasTransmission (int p) const { return p != 6 && p != 7; }

    TransmitterProcessor& proc;
    TransmitterLook look;
    juce::Image grain;
    juce::TooltipWindow tooltips { this, 500 };

    juce::TextButton presetBox, prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" };
    juce::OwnedArray<juce::TextButton> tabs;
    juce::StringArray tabNames;
    int page = 0;

    juce::OwnedArray<ParamControl> controls;
    std::vector<Row> rows;
    TransmissionView transmission;
    SampleView sampleView;
    MidiPage midiPage;
    juce::Rectangle<int> meterArea, sampleArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransmitterEditor)
};
