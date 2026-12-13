#include "PluginEditor.h"

//==============================================================================
// Look
TransmitterLook::TransmitterLook()
{
    setColour (juce::PopupMenu::backgroundColourId, Pal::panel);
    setColour (juce::PopupMenu::textColourId, Pal::cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Pal::orange.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, Pal::bg);
    setColour (juce::PopupMenu::headerTextColourId, Pal::orange);
    setColour (juce::ComboBox::textColourId, Pal::cream);
    setColour (juce::ComboBox::arrowColourId, Pal::orange);
    setColour (juce::TextButton::textColourOffId, Pal::cream);
    setColour (juce::TextButton::textColourOnId, Pal::bg);
    setColour (juce::ToggleButton::textColourId, Pal::cream);
    setColour (juce::ListBox::backgroundColourId, Pal::panel);
    setColour (juce::AlertWindow::backgroundColourId, Pal::panel);
    setColour (juce::AlertWindow::textColourId, Pal::cream);
    setColour (juce::TextEditor::backgroundColourId, Pal::bg);
    setColour (juce::TextEditor::textColourId, Pal::cream);
    setColour (juce::TextEditor::outlineColourId, Pal::dim);
    setColour (juce::TooltipWindow::backgroundColourId, Pal::panelHi);
    setColour (juce::TooltipWindow::textColourId, Pal::cream);
    setColour (juce::TooltipWindow::outlineColourId, Pal::orange);
    setColour (juce::ScrollBar::thumbColourId, Pal::dim);
}

void TransmitterLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const float r = (float) juce::jmin (w, h) * 0.5f - 5.0f;
    const float cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bipolar ? a0 + (float) s.valueToProportionOfLength (0.0) * (a1 - a0) : a0;

    juce::Path track;
    track.addCentredArc (cx, cy, r, r, 0.0f, a0, a1, true);
    g.setColour (Pal::dim.withAlpha (0.3f));
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (cx, cy, r, r, 0.0f, juce::jmin (zero, ang), juce::jmax (zero, ang), true);
    const auto col = s.getProperties().contains ("teal") ? Pal::teal : Pal::orange;
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r - 7.0f;
    juce::ColourGradient grad (Pal::panelHi.brighter (0.15f), cx, cy - kr, Pal::bg, cx, cy + kr, false);
    g.setGradientFill (grad);
    g.fillEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    juce::Path ptr;
    ptr.addRoundedRectangle (-1.3f, -kr + 3.0f, 2.6f, kr * 0.55f, 1.3f);
    g.setColour (Pal::cream);
    g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void TransmitterLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                        juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx = (float) x + (float) w * 0.5f;
    const juce::Rectangle<float> groove (cx - 2.5f, (float) y, 5.0f, (float) h);
    g.setColour (Pal::bg);
    g.fillRoundedRectangle (groove, 2.5f);
    g.setColour (Pal::orange);
    g.fillRoundedRectangle (groove.withTop (pos), 2.5f);
    const juce::Rectangle<float> thumb (cx - 15.0f, pos - 6.0f, 30.0f, 12.0f);
    g.setColour (Pal::cream);
    g.fillRoundedRectangle (thumb, 3.0f);
    g.setColour (Pal::bg);
    g.drawLine (thumb.getX() + 5.0f, pos, thumb.getRight() - 5.0f, pos, 1.5f);
}

void TransmitterLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (highlighted ? Pal::panelHi.brighter (0.1f) : Pal::panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    const bool on = b.getToggleState();
    const auto led = juce::Rectangle<float> (r.getX() + 10.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (on ? Pal::orange : Pal::bg);
    g.fillEllipse (led);
    if (on) { g.setColour (Pal::orange.withAlpha (0.25f)); g.fillEllipse (led.expanded (4.0f)); }
    g.setColour (on ? Pal::cream : Pal::dim);
    g.setFont (uiFont (12.0f, true));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (28.0f).toNearestInt(), juce::Justification::centredLeft, 2);
}

void TransmitterLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto c = b.getToggleState() ? Pal::orange : Pal::panelHi;
    if (down) c = c.brighter (0.2f); else if (highlighted) c = c.brighter (0.08f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 5.0f);
}

void TransmitterLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    g.setColour (Pal::panelHi);
    g.fillRoundedRectangle (r, 5.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (Pal::orange);
    g.fillPath (arrow);
}

//==============================================================================
// ParamControl
ParamControl::ParamControl (TransmitterProcessor& p, const juce::String& paramID, Kind k, const juce::String& cap)
    : id (paramID), kind (k), proc (p)
{
    prm = p.apvts.getParameter (paramID);
    jassert (prm != nullptr);
    caption = cap.isNotEmpty() ? cap : (prm != nullptr ? prm->getName (40) : paramID);

    switch (kind)
    {
        case Knob:
        case Fader:
            slider.setSliderStyle (kind == Knob ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearVertical);
            slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            if (kind == Knob) slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
            addAndMakeVisible (slider);
            sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, slider);
            if (prm != nullptr) slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
            slider.addMouseListener (this, false);
            break;
        case Switch:
            toggle.setButtonText (caption);
            addAndMakeVisible (toggle);
            ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramID, toggle);
            toggle.addMouseListener (this, false);
            break;
        case Menu:
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (prm)) combo.addItemList (c->choices, 1);
            addAndMakeVisible (combo);
            ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, paramID, combo);
            break;
        case Pad:
        default:
            break;
    }
    startTimerHz (15);
}

ParamControl::~ParamControl()
{
    stopTimer();
    slider.removeMouseListener (this);
    toggle.removeMouseListener (this);
    if (padDown && prm != nullptr) { prm->setValueNotifyingHost (0.0f); prm->endChangeGesture(); }
}

void ParamControl::resized()
{
    auto r = getLocalBounds();
    switch (kind)
    {
        case Knob:   slider.setBounds (r.withTrimmedTop (16).withTrimmedBottom (16).reduced (6, 0)); break;
        case Fader:  slider.setBounds (r.withTrimmedTop (18).withTrimmedBottom (18).reduced (20, 4)); break;
        case Switch: toggle.setBounds (r.withSizeKeepingCentre (r.getWidth() - 4, 34)); break;
        case Menu:   combo.setBounds (r.withTrimmedTop (22).withHeight (28).reduced (4, 0)); break;
        case Pad: default: break;
    }
}

juce::String ParamControl::valueText() const
{
    if (prm == nullptr) return {};
    if (dynamic_cast<juce::AudioParameterFloat*> (prm) == nullptr) return prm->getCurrentValueAsText();
    const auto range = prm->getNormalisableRange();
    const float v = prm->convertFrom0to1 (prm->getValue());
    const auto unit = prm->getLabel();
    if (range.start == 0.0f && range.end == 1.0f) return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    if (unit == "st") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st";
    if (unit == "Hz") return juce::String (juce::roundToInt (v)) + " Hz";
    if (unit == "ms") return juce::String (juce::roundToInt (v)) + " ms";
    if (unit == "s") return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "x") return juce::String (v, 2) + "x";
    return juce::String (v, 2);
}

void ParamControl::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    if (kind == Pad)
    {
        auto pr = r.toFloat().reduced (3.0f);
        const bool on = lit || padDown;
        g.setColour (on ? Pal::orange : Pal::panelHi);
        g.fillRoundedRectangle (pr, 7.0f);
        if (on) { g.setColour (Pal::orange.withAlpha (0.25f)); g.drawRoundedRectangle (pr.expanded (2.0f), 8.0f, 3.0f); }
        g.setColour (on ? Pal::bg : Pal::cream);
        g.setFont (uiFont (12.0f, true));
        g.drawFittedText (caption.toUpperCase(), pr.toNearestInt().reduced (4), juce::Justification::centred, 2);
    }
    else if (kind != Switch)
    {
        g.setColour (Pal::cream.withAlpha (0.9f));
        g.setFont (uiFont (11.5f, true));
        g.drawFittedText (caption.toUpperCase(), r.removeFromTop (16), juce::Justification::centred, 1);
        if (kind != Menu)
        {
            g.setColour (Pal::dim);
            g.setFont (uiFont (11.0f));
            g.drawFittedText (valueText(), getLocalBounds().removeFromBottom (16), juce::Justification::centred, 1);
        }
    }
    if (mapped)
    {
        g.setColour (Pal::teal);
        g.fillEllipse ((float) getWidth() - 9.0f, 3.0f, 5.0f, 5.0f);
    }
}

void ParamControl::paintOverChildren (juce::Graphics& g)
{
    if (flash > 0.02f && (kind == Knob || kind == Fader))
    {
        g.setColour (Pal::orange.withAlpha (flash * 0.35f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.5f);
    }
    if (learning)
    {
        const float pulse = 0.55f + 0.45f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f);
        g.setColour (Pal::learn.withAlpha (pulse));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 2.0f);
        g.setFont (uiFont (10.0f, true));
        g.drawFittedText ("MOVE A CONTROL", getLocalBounds().removeFromBottom (14), juce::Justification::centred, 1);
    }
}

void ParamControl::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showLearnMenu(); return; }
    if (kind == Pad && e.eventComponent == this && prm != nullptr)
    {
        padDown = true;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (1.0f);
        repaint();
    }
}

void ParamControl::mouseUp (const juce::MouseEvent& e)
{
    if (kind == Pad && padDown && e.eventComponent == this && prm != nullptr)
    {
        padDown = false;
        prm->setValueNotifyingHost (0.0f);
        prm->endChangeGesture();
        repaint();
    }
}

void ParamControl::showLearnMenu()
{
    const bool isBool = dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr;
    const auto link = proc.bindingText (id);
    juce::PopupMenu m;
    m.addSectionHeader (caption);
    m.addItem (1, learning ? "Cancel MIDI Learn" : "MIDI Learn  (then move a KeyLab control)");
    m.addItem (2, link.isEmpty() ? "Forget MIDI  (not linked)" : "Forget MIDI  (" + link + ")", link.isNotEmpty());
    if (isBool)
    {
        const int mode = proc.bindingMode (id);
        m.addSeparator();
        m.addItem (3, "Button: Momentary (held = on)", link.isNotEmpty(), mode == 0);
        m.addItem (4, "Button: Toggle (press = on / off)", link.isNotEmpty(), mode == 1);
    }
    m.addSeparator();
    m.addItem (5, "Reset to default");

    juce::Component::SafePointer<ParamControl> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr) return;
        auto& self = *safe;
        switch (r)
        {
            case 1: if (self.learning) self.proc.cancelLearn(); else self.proc.startLearn (self.id); break;
            case 2: self.proc.forget (self.id); break;
            case 3: self.proc.setBindingMode (self.id, 0); break;
            case 4: self.proc.setBindingMode (self.id, 1); break;
            case 5:
                if (self.prm != nullptr)
                {
                    self.prm->beginChangeGesture();
                    self.prm->setValueNotifyingHost (self.prm->getDefaultValue());
                    self.prm->endChangeGesture();
                }
                break;
            default: break;
        }
    });
}

void ParamControl::timerCallback()
{
    bool dirty = false;
    const bool l = proc.learningParam() == id;
    if (l != learning || l) { learning = l; dirty = true; }
    const int ver = proc.bindingsVersion();
    if (ver != lastVersion)
    {
        lastVersion = ver;
        const auto t = proc.bindingText (id);
        mapped = t.isNotEmpty();
        setTooltip (mapped ? caption + "  -  linked to " + t + "  (right click to change)" : caption + "  -  right click for MIDI Learn");
        dirty = true;
    }
    if (prm != nullptr)
    {
        const float v = prm->getValue();
        if (std::abs (v - lastVal) > 1.0e-4f)
        {
            if (lastVal >= 0.0f) flash = 1.0f;
            lastVal = v; dirty = true;
        }
        const bool nowLit = v > 0.5f;
        if (nowLit != lit) { lit = nowLit; dirty = true; }
    }
    if (flash > 0.0f) { flash *= 0.8f; if (flash < 0.02f) flash = 0.0f; dirty = true; }
    if (dirty) repaint();
}

//==============================================================================
// TransmissionView
static juce::Colour actionColour (int a)
{
    switch (a)
    {
        case gz::ChaosEngine::Repeat:    return Pal::orange;
        case gz::ChaosEngine::Roll:      return Pal::red;
        case gz::ChaosEngine::Reverse:   return Pal::teal;
        case gz::ChaosEngine::PitchDown: return juce::Colour (0xff8f78b8);
        case gz::ChaosEngine::PitchUp:   return juce::Colour (0xffc7a6e0);
        case gz::ChaosEngine::TapeStop:  return juce::Colour (0xffa86f45);
        case gz::ChaosEngine::TapeStart: return juce::Colour (0xffcf9e6e);
        case gz::ChaosEngine::Shuffle:   return Pal::learn;
        case gz::ChaosEngine::Gate:      return juce::Colour (0xff6c8fb0);
        default:                         return Pal::panelHi;
    }
}

static const char* actionName (int a)
{
    static const char* names[] = { "CLEAN", "REPEAT", "ROLL", "REVERSE", "PITCH DOWN", "PITCH UP", "TAPE STOP", "TAPE START", "SHUFFLE", "GATE" };
    return names[juce::jlimit (0, 9, a)];
}

void TransmissionView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::panel);
    g.fillRoundedRectangle (r, 10.0f);
    auto in = r.reduced (14.0f, 10.0f);

    // header line
    auto head = in.removeFromTop (18.0f);
    g.setFont (uiFont (11.5f, true));
    g.setColour (Pal::orange);
    g.drawText ("TRANSMISSION", head, juce::Justification::centredLeft);
    g.setColour (Pal::dim);
    juce::String info = juce::String (proc.bpmShown.load(), 1) + " BPM   " + (proc.hostPlayingShown.load() ? "HOST PLAYING" : "HOST STOPPED")
                        + "   KEYS " + juce::String (proc.keysHeld.load());
    g.drawText (info, head, juce::Justification::centredRight);
    in.removeFromTop (6.0f);

    // chaos grid (left)
    auto grid = in.removeFromLeft (in.getWidth() * 0.48f);
    const int steps = juce::jlimit (1, gz::ChaosEngine::maxUiSteps, proc.chaos.uiSteps.load());
    const int cur = proc.chaos.uiStep.load();
    const int perRow = juce::jmin (steps, 16);
    const int numRows = (steps + perRow - 1) / perRow;
    auto cells = grid.removeFromTop (grid.getHeight() - 22.0f);
    const float cw = cells.getWidth() / (float) perRow, ch = juce::jmin (34.0f, cells.getHeight() / (float) numRows);
    for (int s = 0; s < steps; ++s)
    {
        const int a = proc.chaos.uiActions[s].load();
        juce::Rectangle<float> c (cells.getX() + (float) (s % perRow) * cw, cells.getY() + (float) (s / perRow) * ch, cw, ch);
        c = c.reduced (2.0f);
        g.setColour (actionColour (a).withAlpha (s == cur ? 1.0f : 0.55f));
        g.fillRoundedRectangle (c, 3.0f);
        if (s == cur) { g.setColour (Pal::cream); g.drawRoundedRectangle (c.expanded (1.0f), 3.0f, 1.5f); }
        if (s % 4 == 0) { g.setColour (Pal::cream.withAlpha (0.35f)); g.fillRect (c.getX(), c.getBottom() + 1.0f, 2.0f, 2.0f); }
    }
    g.setFont (uiFont (13.0f, true));
    const int nowAct = proc.chaos.currentAction();
    g.setColour (actionColour (nowAct) == Pal::panelHi ? Pal::dim : actionColour (nowAct));
    g.drawText ("NOW: " + juce::String (actionName (nowAct)), grid, juce::Justification::centredLeft);

    // scope (right)
    in.removeFromLeft (16.0f);
    auto scopeR = in;
    auto bandsR = scopeR.removeFromBottom (scopeR.getHeight() * 0.32f);
    g.setColour (Pal::bg);
    g.fillRoundedRectangle (scopeR, 6.0f);
    {
        juce::Path p;
        const int n = TransmitterProcessor::scopeSize;
        const int w0 = proc.scopeWrite.load();
        for (int i = 0; i < n; ++i)
        {
            const float v = juce::jlimit (-1.0f, 1.0f, proc.scope[(size_t) ((w0 + i) % n)].load());
            const float x = scopeR.getX() + scopeR.getWidth() * (float) i / (float) (n - 1);
            const float y = scopeR.getCentreY() - v * scopeR.getHeight() * 0.46f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (Pal::teal.withAlpha (0.25f));
        g.strokePath (p, juce::PathStrokeType (4.0f));
        g.setColour (Pal::teal);
        g.strokePath (p, juce::PathStrokeType (1.3f));
    }
    // vocoder bands
    const int nb = gz::VocoderSynth::numBands;
    const float bw = bandsR.getWidth() / (float) nb;
    for (int b = 0; b < nb; ++b)
    {
        const float lvl = juce::jlimit (0.0f, 1.0f, (gz::gainToDb (proc.bands[(size_t) b].load()) + 70.0f) / 60.0f);
        auto bar = juce::Rectangle<float> (bandsR.getX() + (float) b * bw + 1.0f, bandsR.getY() + 4.0f, bw - 2.0f, bandsR.getHeight() - 4.0f);
        g.setColour (Pal::panelHi);
        g.fillRect (bar);
        g.setColour (Pal::orange.withAlpha (0.8f));
        g.fillRect (bar.withTop (bar.getBottom() - bar.getHeight() * lvl));
    }
}

//==============================================================================
// SampleView
SampleView::SampleView (TransmitterProcessor& p) : proc (p)
{
    addAndMakeVisible (loadBtn);
    addAndMakeVisible (clearBtn);
    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a sample or recording",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile()) proc.loadSample (f);
                              });
    };
    clearBtn.onClick = [this] { proc.clearSample(); };
    startTimerHz (20);
}

void SampleView::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    auto top = r.removeFromTop (26);
    clearBtn.setBounds (top.removeFromRight (80));
    top.removeFromRight (8);
    loadBtn.setBounds (top.removeFromRight (110));
}

void SampleView::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    if (files.size() > 0) proc.loadSample (juce::File (files[0]));
    repaint();
}

void SampleView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (dragOver ? Pal::panelHi : Pal::panel);
    g.fillRoundedRectangle (r, 10.0f);
    if (dragOver) { g.setColour (Pal::orange); g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 2.0f); }
    auto in = r.reduced (12.0f, 10.0f);
    auto top = in.removeFromTop (26.0f);
    g.setFont (uiFont (12.0f, true));
    g.setColour (Pal::orange);
    const auto name = proc.getSampleName();
    g.drawText (name.isEmpty() ? "SAMPLE  -  drop an audio file here (wav, aiff, flac, mp3, ogg)" : "SAMPLE  -  " + name, top, juce::Justification::centredLeft);
    in.removeFromTop (6.0f);

    const auto peaks = proc.getSamplePeaks();
    g.setColour (Pal::bg);
    g.fillRoundedRectangle (in, 6.0f);
    if (peaks.empty()) return;
    const float bw = in.getWidth() / (float) peaks.size();
    g.setColour (Pal::orange.withAlpha (0.75f));
    for (size_t i = 0; i < peaks.size(); ++i)
    {
        const float hgt = juce::jlimit (0.0f, 1.0f, peaks[i] * 1.8f) * in.getHeight() * 0.48f;
        g.fillRect (in.getX() + (float) i * bw, in.getCentreY() - hgt, juce::jmax (1.0f, bw - 0.5f), hgt * 2.0f);
    }
    const float prog = proc.sampleProgress();
    if (prog >= 0.0f)
    {
        g.setColour (Pal::cream);
        const float x = in.getX() + in.getWidth() * juce::jlimit (0.0f, 1.0f, prog);
        g.drawLine (x, in.getY(), x, in.getBottom(), 1.5f);
    }
}

//==============================================================================
// MidiPage
MidiPage::MidiPage (TransmitterProcessor& p) : proc (p)
{
    for (auto* b : { &quickBtn, &skipBtn, &stopBtn, &defaultsBtn, &clearBtn, &removeBtn, &folderBtn }) addAndMakeVisible (*b);
    quickBtn.onClick = [this] { proc.startQuickLearn(); };
    skipBtn.onClick = [this] { proc.skipQuickLearn(); };
    stopBtn.onClick = [this] { proc.stopQuickLearn(); };
    defaultsBtn.onClick = [this] { proc.resetKeyLabDefaults(); };
    clearBtn.onClick = [this] { proc.clearAllBindings(); };
    removeBtn.onClick = [this] { proc.removeBinding (list.getSelectedRow()); };
    folderBtn.onClick = [] { TransmitterProcessor::dataFolder().createDirectory(); TransmitterProcessor::dataFolder().startAsProcess(); };
    list.setModel (this);
    list.setRowHeight (24);
    addAndMakeVisible (list);
    startTimerHz (10);
}

void MidiPage::resized()
{
    auto r = getLocalBounds().reduced (14, 12);
    r.removeFromTop (74);
    auto row = r.removeFromTop (32);
    for (auto* b : { &quickBtn, &skipBtn, &stopBtn })
    {
        b->setBounds (row.removeFromLeft (b == &quickBtn ? 170 : 70));
        row.removeFromLeft (8);
    }
    for (auto* b : { &folderBtn, &clearBtn, &defaultsBtn, &removeBtn })
    {
        b->setBounds (row.removeFromRight (b == &defaultsBtn || b == &removeBtn ? 140 : 100));
        row.removeFromRight (8);
    }
    r.removeFromTop (10);
    list.setBounds (r);
}

void MidiPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::panel);
    g.fillRoundedRectangle (r, 10.0f);
    auto in = getLocalBounds().reduced (14, 12);
    auto head = in.removeFromTop (70);
    g.setColour (proc.learningParam().isNotEmpty() ? Pal::learn : Pal::orange);
    g.setFont (uiFont (17.0f, true));
    g.drawText (promptText, head.removeFromTop (30), juce::Justification::centredLeft);
    g.setColour (Pal::dim);
    g.setFont (uiFont (12.0f));
    g.drawFittedText ("Right click any knob, fader, switch or pad -> MIDI Learn -> move the KeyLab control. "
                      "Links are saved in Documents\\Glizzarine Transmitter\\MidiMap.xml and load in every project automatically. "
                      "Buttons and pads can be momentary (held) or toggle (right click).",
                      head, juce::Justification::topLeft, 3);
}

void MidiPage::timerCallback()
{
    juce::String t;
    if (proc.quickLearnActive()) t = proc.quickLearnPrompt();
    else if (proc.learningParam().isNotEmpty())
    {
        auto* prm = proc.apvts.getParameter (proc.learningParam());
        t = "Waiting for MIDI: move a control for " + (prm != nullptr ? prm->getName (40) : proc.learningParam());
    }
    else t = "MIDI LINKS  (" + juce::String (proc.getBindings().size()) + ")";
    if (t != promptText) { promptText = t; repaint(); }
    if (proc.bindingsVersion() != lastVersion) { lastVersion = proc.bindingsVersion(); list.updateContent(); list.repaint(); }
}

int MidiPage::getNumRows() { return proc.getBindings().size(); }

void MidiPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    const auto& bs = proc.getBindings();
    if (! juce::isPositiveAndBelow (row, bs.size())) return;
    const auto& b = bs.getReference (row);
    if (selected) { g.setColour (Pal::orange.withAlpha (0.3f)); g.fillRect (0, 0, w, h); }
    auto* prm = proc.apvts.getParameter (b.paramID);
    const bool isBool = dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr;
    g.setFont (uiFont (13.0f));
    g.setColour (Pal::cream);
    g.drawText (b.describe(), 10, 0, 180, h, juce::Justification::centredLeft);
    g.setColour (Pal::orange);
    g.drawText ("->  " + (prm != nullptr ? prm->getName (40) : b.paramID), 200, 0, 300, h, juce::Justification::centredLeft);
    if (isBool)
    {
        g.setColour (Pal::dim);
        g.drawText (b.mode == 1 ? "toggle" : "momentary", 520, 0, 120, h, juce::Justification::centredLeft);
    }
}

//==============================================================================
// Editor
TransmitterEditor::TransmitterEditor (TransmitterProcessor& p)
    : AudioProcessorEditor (&p), proc (p), transmission (p), sampleView (p), midiPage (p)
{
    setLookAndFeel (&look);

    grain = juce::Image (juce::Image::ARGB, 192, 192, true);
    juce::Random rnd (1420);
    for (int y = 0; y < grain.getHeight(); ++y)
        for (int x = 0; x < grain.getWidth(); ++x)
            grain.setPixelAt (x, y, juce::Colour::fromRGBA (255, 236, 210, (juce::uint8) rnd.nextInt (13)));

    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);
    addAndMakeVisible (saveBtn);
    presetBox.onClick = [this] { showPresetMenu(); };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this] { savePresetDialog(); };

    tabNames = { "MAIN", "VOICE", "VOCODER", "CHAOS", "TEXTURE", "SPACE", "SOURCE", "MIDI" };
    for (int i = 0; i < tabNames.size(); ++i)
    {
        auto* t = tabs.add (new juce::TextButton (tabNames[i]));
        t->onClick = [this, i] { showPage (i); };
        addAndMakeVisible (t);
    }

    using K = ParamControl::Kind;
    // MAIN: what the KeyLab controls out of the box
    {
        const auto& kn = TransmitterProcessor::mainKnobIds();
        const auto& fd = TransmitterProcessor::mainFaderIds();
        const auto& hs = TransmitterProcessor::hitIds();
        Row a; a.page = 0; a.title = "KNOBS  -  KeyLab encoders 1-9"; a.height = 112;
        for (auto& id : kn) { a.items.push_back (controls.add (new ParamControl (proc, id, K::Knob))); addAndMakeVisible (a.items.back()); }
        rows.push_back (a);
        Row b; b.page = 0; b.title = "FADERS  -  KeyLab faders 1-9"; b.height = 176;
        for (auto& id : fd) { b.items.push_back (controls.add (new ParamControl (proc, id, K::Fader))); addAndMakeVisible (b.items.back()); }
        rows.push_back (b);
        Row c; c.page = 0; c.title = "PADS  -  hold a KeyLab pad (channel 10)"; c.height = 60;
        static const char* padCaps[] = { "Stutter", "Roll", "Reverse", "Tape Stop", "Oct Down", "Oct Up", "Scatter", "Freeze" };
        for (int k = 0; k < hs.size(); ++k) { c.items.push_back (controls.add (new ParamControl (proc, hs[k], K::Pad, padCaps[k]))); addAndMakeVisible (c.items.back()); }
        rows.push_back (c);
    }
    addRow (1, "VOICE  -  pitch and formant move separately: both down = the deep narrator / demon",
            { { "demon_mix", K::Knob }, { "pitch", K::Knob }, { "formant", K::Knob }, { "growl", K::Knob } });
    addRow (1, "COLOUR", { { "metal", K::Knob }, { "metal_hz", K::Knob }, { "radio", K::Knob } });

    addRow (2, "VOCODER  -  play the KeyLab, your voice shapes the synth",
            { { "voc_mix", K::Knob }, { "voc_wave", K::Menu }, { "voc_octave", K::Knob }, { "voc_sub", K::Knob }, { "voc_detune", K::Knob },
              { "voc_wobble", K::Knob }, { "voc_width", K::Knob } });
    addRow (2, "ENVELOPE & BANDS",
            { { "voc_attack", K::Knob }, { "voc_release", K::Knob }, { "voc_shift", K::Knob }, { "voc_response", K::Knob },
              { "voc_sib", K::Knob }, { "voc_latch", K::Switch } });

    addRow (3, "CHAOS  -  takes the recording apart, step by step",
            { { "chaos_amount", K::Knob }, { "chaos_build", K::Knob }, { "chaos_length", K::Knob }, { "chaos_spread", K::Knob },
              { "chaos_sync", K::Switch }, { "chaos_div", K::Menu }, { "chaos_free_ms", K::Knob }, { "chaos_snap", K::Switch }, { "chaos_bars", K::Menu } });
    addRow (3, "WHAT IT DOES  -  how often each trick is picked",
            { { "w_repeat", K::Knob }, { "w_reverse", K::Knob }, { "w_pitch", K::Knob }, { "w_tape", K::Knob }, { "w_shuffle", K::Knob }, { "w_gate", K::Knob } });
    {
        Row c; c.page = 3; c.title = "PADS  -  hold"; c.height = 60;
        const auto& hs = TransmitterProcessor::hitIds();
        static const char* padCaps[] = { "Stutter", "Roll", "Reverse", "Tape Stop", "Oct Down", "Oct Up", "Scatter", "Freeze" };
        for (int k = 0; k < hs.size(); ++k) { c.items.push_back (controls.add (new ParamControl (proc, hs[k], K::Pad, padCaps[k]))); addAndMakeVisible (c.items.back()); }
        rows.push_back (c);
    }

    addRow (4, "CLOUD  -  granular haze, Freeze holds the moment",
            { { "cloud_mix", K::Knob }, { "cloud_size", K::Knob }, { "cloud_density", K::Knob }, { "cloud_pitch", K::Knob },
              { "cloud_reverse", K::Knob }, { "cloud_spread", K::Knob }, { "cloud_freeze", K::Switch } });
    addRow (4, "TAPE  -  the worn-out cassette",
            { { "tape_wow", K::Knob }, { "tape_flutter", K::Knob }, { "tape_drive", K::Knob }, { "tape_hiss", K::Knob },
              { "lofi_crush", K::Knob }, { "lofi_rate", K::Knob }, { "tone_dark", K::Knob } });

    addRow (5, "ECHO",
            { { "dly_mix", K::Knob }, { "dly_sync", K::Switch }, { "dly_div", K::Menu }, { "dly_ms", K::Knob }, { "dly_fb", K::Knob },
              { "dly_tone", K::Knob }, { "dly_wobble", K::Knob }, { "dly_pitch", K::Menu } });
    addRow (5, "REVERB", { { "rev_mix", K::Knob }, { "rev_size", K::Knob }, { "rev_damp", K::Knob }, { "rev_decay", K::Knob }, { "rev_predelay", K::Knob } });
    addRow (5, "STEREO", { { "width", K::Knob }, { "bass_mono", K::Switch } });

    addRow (6, "INPUT", { { "in_mode", K::Menu }, { "mic_level", K::Knob }, { "in_gate", K::Knob },
                          { "level_match", K::Switch }, { "out_gain", K::Knob } });
    addRow (6, "SAMPLE  -  plays next to (or instead of) the mic",
            { { "smp_level", K::Knob }, { "smp_mode", K::Menu }, { "smp_pitch", K::Knob }, { "smp_reverse", K::Switch },
              { "smp_start", K::Knob }, { "smp_length", K::Knob }, { "smp_trigger", K::Pad } });

    addAndMakeVisible (transmission);
    addAndMakeVisible (sampleView);
    addAndMakeVisible (midiPage);

    setSize (1080, 720);
    showPage (0);
    startTimerHz (30);
}

TransmitterEditor::~TransmitterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TransmitterEditor::addRow (int pg, const juce::String& title, std::initializer_list<std::pair<const char*, ParamControl::Kind>> items, int height)
{
    Row r; r.page = pg; r.title = title; r.height = height;
    for (auto& it : items)
    {
        auto* c = controls.add (new ParamControl (proc, it.first, it.second));
        addAndMakeVisible (c);
        r.items.push_back (c);
    }
    rows.push_back (r);
}

void TransmitterEditor::showPage (int index)
{
    page = juce::jlimit (0, tabNames.size() - 1, index);
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == page, juce::dontSendNotification);
    for (auto& r : rows) for (auto* c : r.items) c->setVisible (r.page == page);
    transmission.setVisible (pageHasTransmission (page));
    sampleView.setVisible (page == 6);
    midiPage.setVisible (page == 7);
    resized();
    repaint();
}

void TransmitterEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (60).reduced (14, 12);
    meterArea = header.removeFromRight (220);
    auto mid = header.withSizeKeepingCentre (430, 34);
    prevBtn.setBounds (mid.removeFromLeft (32));
    mid.removeFromLeft (6);
    saveBtn.setBounds (mid.removeFromRight (64));
    mid.removeFromRight (6);
    nextBtn.setBounds (mid.removeFromRight (32));
    mid.removeFromRight (6);
    presetBox.setBounds (mid);

    auto tabRow = r.removeFromTop (34).reduced (14, 2);
    const int tw = juce::jmin (118, tabRow.getWidth() / juce::jmax (1, tabs.size()));
    for (auto* t : tabs) { t->setBounds (tabRow.removeFromLeft (tw - 6)); tabRow.removeFromLeft (6); }

    auto content = r.reduced (14, 10);
    midiPage.setBounds (content);
    if (pageHasTransmission (page)) { transmission.setBounds (content.removeFromTop (138)); content.removeFromTop (10); }

    for (auto& row : rows)
    {
        if (row.page != page) continue;
        auto area = content.removeFromTop (row.height + 24);
        content.removeFromTop (8);
        row.area = area;
        auto ctr = area.reduced (10, 0).withTrimmedTop (22).withTrimmedBottom (2);
        const bool pads = ! row.items.empty() && row.items.front()->kind == ParamControl::Pad && row.items.size() > 2;
        for (auto* c : row.items)
        {
            int w = 98;
            switch (c->kind)
            {
                case ParamControl::Switch: w = 124; break;
                case ParamControl::Menu:   w = 128; break;
                case ParamControl::Pad:    w = pads ? (area.getWidth() - 20) / (int) row.items.size() : 110; break;
                default: break;
            }
            c->setBounds (ctr.removeFromLeft (w).withSizeKeepingCentre (w, c->kind == ParamControl::Pad ? juce::jmin (52, ctr.getHeight()) : ctr.getHeight()));
            if (! pads) ctr.removeFromLeft (4);
        }
        if (page == 6 && row.title.startsWith ("SAMPLE"))
        {
            content.removeFromTop (4);
            sampleArea = content.removeFromTop (140);
            sampleView.setBounds (sampleArea);
            content.removeFromTop (8);
        }
    }
}

void TransmitterEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bgGrad (juce::Colour (0xff221d16), 0.0f, 0.0f, Pal::bg, 0.0f, (float) getHeight(), false);
    g.setGradientFill (bgGrad);
    g.fillAll();
    g.setTiledImageFill (grain, 0, 0, 1.0f);
    g.fillAll();

    // title
    auto header = getLocalBounds().removeFromTop (60).reduced (16, 12);
    g.setColour (Pal::cream);
    g.setFont (uiFont (21.0f, true));
    g.drawText ("GLIZZARINE", header.removeFromTop (22), juce::Justification::centredLeft);
    g.setColour (Pal::orange);
    g.setFont (uiFont (11.5f, true));
    g.drawText ("T R A N S M I T T E R   " GZT_VERSION, header, juce::Justification::topLeft);

    // meters
    auto m = meterArea.toFloat();
    auto drawMeter = [&g] (juce::Rectangle<float> rr, float level, const juce::String& label)
    {
        g.setColour (Pal::dim);
        g.setFont (uiFont (10.0f, true));
        g.drawText (label, rr.removeFromLeft (28.0f), juce::Justification::centredLeft);
        g.setColour (Pal::bg);
        g.fillRoundedRectangle (rr, 3.0f);
        const float db = gz::gainToDb (level);
        const float f = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1.5f ? Pal::red : Pal::teal);
        g.fillRoundedRectangle (rr.withWidth (rr.getWidth() * f), 3.0f);
    };
    auto top = m.removeFromTop (11.0f);
    drawMeter (top, proc.meterIn.load(), "IN");
    m.removeFromTop (3.0f);
    drawMeter (m.removeFromTop (11.0f), proc.meterOut.load(), "OUT");
    g.setColour (Pal::dim);
    g.setFont (uiFont (10.0f));
    g.drawText ("MATCH " + juce::String (proc.levelMatchDb.load(), 1) + " dB   LIMIT -" + juce::String (proc.gainReduction.load(), 1) + " dB",
                m.removeFromTop (14.0f), juce::Justification::centredRight);

    // row panels
    for (auto& row : rows)
    {
        if (row.page != page || row.area.isEmpty()) continue;
        g.setColour (Pal::panel.withAlpha (0.92f));
        g.fillRoundedRectangle (row.area.toFloat(), 10.0f);
        g.setColour (Pal::orange.withAlpha (0.85f));
        g.setFont (uiFont (11.0f, true));
        g.drawText (row.title, row.area.reduced (12, 4).removeFromTop (16), juce::Justification::centredLeft);
    }
}

void TransmitterEditor::timerCallback()
{
    const auto name = proc.currentPresetName();
    if (presetBox.getButtonText() != name) presetBox.setButtonText (name);
    repaint (meterArea);
}

void TransmitterEditor::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.size() > 0 && proc.loadSample (juce::File (files[0]))) showPage (6);
}

void TransmitterEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.setCurrentProgram ((proc.getCurrentProgram() + delta + n) % n);
}

void TransmitterEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& list = factoryPresets();
    juce::StringArray cats;
    for (auto& fp : list) cats.addIfNotAlreadyThere (fp.category);
    for (auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) list.size(); ++i)
            if (cat == list[(size_t) i].category) sub.addItem (1 + i, list[(size_t) i].name, true, proc.currentPresetName() == list[(size_t) i].name);
        menu.addSubMenu (cat, sub);
    }
    const auto users = TransmitterProcessor::userPresetNames();
    menu.addSeparator();
    if (users.isEmpty()) menu.addItem (-1, "(no presets of your own yet - SAVE)", false);
    juce::PopupMenu del;
    for (int i = 0; i < users.size(); ++i)
    {
        menu.addItem (1000 + i, users[i], true, proc.currentPresetName() == users[i]);
        del.addItem (2000 + i, users[i]);
    }
    menu.addSeparator();
    if (users.size() > 0) menu.addSubMenu ("Delete preset", del);
    menu.addItem (3000, "Open preset folder");

    juce::Component::SafePointer<TransmitterEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBox), [safe, users] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& self = *safe;
        if (r < 1000) self.proc.setCurrentProgram (r - 1);
        else if (r < 2000) self.proc.loadUserPreset (users[r - 1000]);
        else if (r < 3000) self.proc.deleteUserPreset (users[r - 2000]);
        else if (r == 3000) { TransmitterProcessor::userPresetFolder().createDirectory(); TransmitterProcessor::userPresetFolder().startAsProcess(); }
    });
}

void TransmitterEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name of your preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName());
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<TransmitterEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (safe == nullptr || result != 1) return;
        const auto name = w->getTextEditorContents ("name").trim();
        if (name.isNotEmpty()) safe->proc.saveUserPreset (name);
    }), true);
}
