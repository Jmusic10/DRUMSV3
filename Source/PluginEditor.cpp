#include "PluginEditor.h"
#include <set>
using namespace gdj;
using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

static const juce::Colour red (0xffd3101c), panel (0xee101012), metal (0xff9a9ca3);
static const char* const keys = "qwertyuiopasdfghjkl;zxcvbnm,./";

static void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {})
{
    g.setColour (panel);  g.fillRoundedRectangle (r.toFloat(), 10);
    g.setColour (metal.withAlpha (0.55f)); g.drawRoundedRectangle (r.toFloat(), 10, 1.5f);
    g.setColour (juce::Colours::white); g.setFont (juce::Font (juce::FontOptions (17.0f, juce::Font::bold)));
    g.drawText (title, r.reduced (14, 8).removeFromTop (22), juce::Justification::centredLeft);
}

Look::Look()
{
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff17171a));
    setColour (juce::TextButton::buttonOnColourId, red);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff17171a));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff17171a));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, red);
    setColour (juce::Slider::trackColourId, red);
    setColour (juce::Slider::thumbColourId, juce::Colour (0xffd8d9de));
    setColour (juce::Slider::backgroundColourId, juce::Colour (0xff2a2a2e));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 3, cx = r.getCentreX(), cy = r.getCentreY();
    const float angle = a0 + pos * (a1 - a0);
    g.setGradientFill ({ juce::Colour (0xff6a6c72), cx, cy - rad, juce::Colour (0xff0c0c0e), cx, cy + rad, false });
    g.fillEllipse (cx - rad + 4, cy - rad + 4, (rad - 4) * 2, (rad - 4) * 2);
    juce::Path arc; arc.addCentredArc (cx, cy, rad, rad, 0, a0, angle, true);
    g.setColour (red); g.strokePath (arc, juce::PathStrokeType (3.0f));
    g.setColour (juce::Colours::white);
    g.drawLine (cx, cy, cx + std::sin (angle) * (rad - 6), cy - std::cos (angle) * (rad - 6), 2.0f);
}

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool pressed)
{
    auto r = b.getLocalBounds().toFloat().reduced (1);
    auto base = b.getToggleState() || pressed ? red : juce::Colour (0xff17171a);
    g.setGradientFill ({ base.brighter (over ? 0.3f : 0.12f), 0, 0, base.darker (0.4f), 0, r.getBottom(), false });
    g.fillRoundedRectangle (r, 5);
    g.setColour (metal.withAlpha (0.35f)); g.drawRoundedRectangle (r, 5, 1);
}

juce::RangedAudioParameter* Waveform::param (const char* f) const
{ return proc.params.getParameter (juce::String (padInfo[pad].id) + "_" + f); }

void Waveform::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0a0a0c));
    const auto layers = proc.engine.getLayers (pad);
    if (layers.empty())
    {
        g.setColour (metal); g.drawText ("Sin sample: arrastra un WAV", getLocalBounds(), juce::Justification::centred);
        return;
    }
    const auto& a = layers[(size_t) juce::jlimit (0, (int) layers.size() - 1, layer)].sample->audio;
    const int w = getWidth(), len = a.getNumSamples();
    const float mid = getHeight() * 0.5f;
    g.setColour (red);
    for (int x = 0; x < w; ++x)
    {
        const int from = (int) ((juce::int64) x * len / w), to = (int) ((juce::int64) (x + 1) * len / w);
        const float m = a.getMagnitude (0, from, juce::jmax (1, to - from));
        g.drawVerticalLine (x, mid - m * mid, mid + m * mid + 1);
    }
    g.setColour (juce::Colours::white);
    for (auto* f : { "start", "end" })
        g.fillRect (juce::jmin ((float) w - 2, param (f)->getValue() * w), 0.0f, 2.0f, (float) getHeight());
}

void Waveform::mouseDown (const juce::MouseEvent& e)
{
    const float x = (float) e.x / getWidth();
    dragging = std::abs (x - param ("start")->getValue()) < std::abs (x - param ("end")->getValue()) ? "start" : "end";
    param (dragging)->beginChangeGesture();
    mouseDrag (e);
}
void Waveform::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging != nullptr) param (dragging)->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) e.x / getWidth()));
    repaint();
}
void Waveform::mouseUp (const juce::MouseEvent&) { if (dragging != nullptr) param (dragging)->endChangeGesture(); dragging = nullptr; }

GospelEditor::GospelEditor (GospelProcessor& p) : AudioProcessorEditor (p), proc (p), kit (p), wave (p)
{
    setLookAndFeel (&look);
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_jpg, BinaryData::logo_jpgSize);
    footer = juce::ImageCache::getFromMemory (BinaryData::footer_jpg, BinaryData::footer_jpgSize);
    addAndMakeVisible (content);
    content.setSize (1672, 941);
    auto add = [this] (juce::Component& c, int x, int y, int w, int h) { content.addAndMakeVisible (c); c.setBounds (x, y, w, h); };

    add (kit, 295, 80, 1061, 570);
    kit.onPadClicked = [this] (int pad) { select (pad); };

    add (openButton, 624, 20, 70, 44); add (presetBox, 705, 20, 290, 44); add (saveButton, 1012, 20, 70, 44);
    add (settingsButton, 1090, 20, 70, 44); add (infoButton, 1165, 20, 60, 44);
    openButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Abrir preset", presetFolder(), "*.gdjpreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) openPreset (c.getResult()); });
    };
    saveButton.onClick = [this] { savePreset(); };
    settingsButton.onClick = [this] { settingsMenu(); };
    infoButton.onClick = []
    {
        juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Gospel Drums JJ",
            "Version 0.3.0\nby JezoarMartinez\nHecho con JUCE");
    };
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() == 1) { proc.presetName = "Gospel Kit 01"; proc.defaultKit(); refresh(); }
        else if (presetBox.getSelectedId() > 1) openPreset (presetFolder().getChildFile (presetBox.getText() + ".gdjpreset"));
    };

    add (midiDrag, 1020, 86, 210, 30); add (clearTakeButton, 1236, 86, 112, 30); add (multiButton, 303, 132, 120, 28);
    midiDrag.makeFile = [this] { return proc.exportTake(); };
    clearTakeButton.onClick = [this] { proc.clearTake(); };
    multiButton.setClickingTogglesState (true);
    buttonAttachments.push_back (std::make_unique<BA> (proc.params, "multi", multiButton));
    keyVel.setSliderStyle (juce::Slider::LinearHorizontal);
    keyVel.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
    attachments.push_back (std::make_unique<SA> (proc.params, "keyVel", keyVel));

    // Lista de instrumentos
    for (int i = 0; i < numPads; ++i)
    {
        auto* b = padButtons.add (new juce::TextButton (padInfo[i].name));
        add (*b, 28, 150 + i * 23, 252, 22);
        b->onClick = [this, i] { select (i); proc.trigger (i, 0.8f); };
    }

    // Mixer
    for (int g = 0; g < numGroups; ++g)
    {
        const int y = 152 + g * 37;
        const juce::String id = "g" + juce::String (g) + "_";
        auto* f = faders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
        auto* pan = pans.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox));
        auto* m = mutes.add (new juce::TextButton ("M"));
        auto* s = solos.add (new juce::TextButton ("S"));
        add (*pan, 1438, y, 26, 26); add (*f, 1466, y, 112, 26); add (*m, 1582, y + 2, 30, 22); add (*s, 1614, y + 2, 30, 22);
        m->setClickingTogglesState (true); s->setClickingTogglesState (true);
        attachments.push_back (std::make_unique<SA> (proc.params, id + "vol", *f));
        attachments.push_back (std::make_unique<SA> (proc.params, id + "pan", *pan));
        buttonAttachments.push_back (std::make_unique<BA> (proc.params, id + "mute", *m));
        buttonAttachments.push_back (std::make_unique<BA> (proc.params, id + "solo", *s));
    }

    const char* quickIds[] = { "revMix", "dlyMix", "cmpMix" };
    const char* quickNames[] = { "Reverb", "Delay", "Compressor" };
    for (int i = 0; i < 3; ++i) { add (quickFx[i], 1368 + i * 94, 558, 88, 96); quickFx[i].attach (proc.params, quickIds[i], quickNames[i]); }

    const char* tabNames[] = { "SOUNDS", "MAPPING", "KIT EDITOR", "FX", "EQ / PITCH" };
    for (int i = 0; i < 5; ++i)
    {
        auto* b = tabButtons.add (new juce::TextButton (tabNames[i]));
        add (*b, 18 + i * 192, 654, 186, 44);
        b->onClick = [this, i] { showTab (i); };
    }

    // Panel inferior
    for (auto* s : { &balance, &panorama }) s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
    attachments.push_back (std::make_unique<SA> (proc.params, "master", balance));
    attachments.push_back (std::make_unique<SA> (proc.params, "masterPan", panorama));
    for (int i = 0; i < 30; ++i)
    {
        auto* b = keyButtons.add (new juce::TextButton (juce::String::charToString ((juce::juce_wchar) keys[i]).toUpperCase()));
        b->onClick = [this, i]
        {
            const auto k = (juce::juce_wchar) keys[i];
            auto it = proc.keyMap.find (k);
            if (it != proc.keyMap.end() && it->second == selected) proc.keyMap.erase (it);
            else proc.keyMap[k] = selected;
            refresh();
        };
    }
    for (int i = 0; i < numPads; ++i) padBox.addItem (padInfo[i].name, i + 1);
    padBox.onChange = [this] { select (padBox.getSelectedId() - 1); };
    layerBox.onChange = [this]
    {
        const auto layers = proc.engine.getLayers (selected);
        const int i = layerBox.getSelectedItemIndex();
        if (! juce::isPositiveAndBelow (i, (int) layers.size())) return;
        velLo.setValue (layers[(size_t) i].lo, juce::dontSendNotification);
        velHi.setValue (layers[(size_t) i].hi, juce::dontSendNotification);
        wave.set (selected, i);
    };
    for (auto* s : { &velLo, &velHi, &velocityPlay })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
        s->setRange (1, 127, 1);
    }
    velocityPlay.setValue (100);
    velLo.onDragEnd = velHi.onDragEnd = [this]
    { proc.engine.setRange (selected, layerBox.getSelectedItemIndex(), (int) velLo.getValue(), (int) velHi.getValue()); refresh(); };

    importButton.onClick = [this] { chooseSample (true); };
    addButton.onClick = [this] { chooseSample (false); };
    removeButton.onClick = [this] { proc.engine.removeLayer (selected, layerBox.getSelectedItemIndex()); refresh(); };
    spreadButton.onClick = [this]   // capas de la más suave (primera) a la más fuerte (última)
    {
        const int n = (int) proc.engine.getLayers (selected).size();
        for (int i = 0; i < n; ++i) proc.engine.setRange (selected, i, i * 127 / n + 1, (i + 1) * 127 / n);
        refresh();
    };
    playButton.onClick = [this] { proc.trigger (selected, (float) velocityPlay.getValue() / 127.0f); };
    reverseButton.setClickingTogglesState (true);
    keyLearnButton.onClick = [this] { learningKey = true; refresh(); grabKeyboardFocus(); };
    midiLearnButton.onClick = [this] { proc.midiLearnPad = selected; refresh(); };
    resetMapButton.onClick = [this] { proc.defaultMaps(); refresh(); };

    proc.addChangeListener (this);
    setWantsKeyboardFocus (true);
    refreshPresets();
    select (Kick);
    showTab (0);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (1672.0 / 941.0);
    setResizeLimits (836, 470, 2508, 1412);
    setSize (1254, 706);
    startTimerHz (30);
}

GospelEditor::~GospelEditor() { attachments.clear(); buttonAttachments.clear(); reverseAttachment.reset(); proc.removeChangeListener (this); proc.midiLearnPad = -1; setLookAndFeel (nullptr); }

void GospelEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale (juce::jmax (0.1f, getWidth() / 1672.0f)));
    content.draw = [this] (juce::Graphics& g)
    {
        g.drawImageAt (logo, 0, 0);
        g.drawImageAt (footer, 0, 866);
        drawPanel (g, { 16, 115, 276, 528 }, "SOUNDS");
        drawPanel (g, { 1357, 115, 300, 410 }, "MIXER");
        g.setFont (juce::Font (juce::FontOptions (14.0f)));
        for (int i = 0; i < numGroups; ++i)
        {
            const int y = 152 + i * 37;
            g.setColour (juce::Colours::white); g.drawText (groupNames[i], 1366, y, 72, 22, juce::Justification::centredLeft);
            g.setColour (juce::Colours::limegreen);
            g.fillRect (1470.0f, y + 24.0f, 104.0f * juce::jmin (1.0f, proc.meters[(size_t) i].load()), 3.0f);
        }
        drawPanel (g, { 1357, 530, 300, 130 }, "FX");
        // Medidor general
        const float level = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (proc.masterMeter.load(), -48.0f) / 48.0f);
        drawPanel (g, { 1370, 18, 270, 46 });
        for (int i = 0; i < 40; ++i)
        {
            auto c = i < 28 ? juce::Colours::limegreen : i < 35 ? juce::Colours::yellow : juce::Colours::red;
            g.setColour (i < level * 40 ? c : c.withAlpha (0.15f));
            g.fillRect (1381 + i * 6, 28, 4, 26);
        }
        const juce::Rectangle<int> bottom (16, 697, 1640, 165);
        if (tab == 0)
        {
            drawPanel (g, { 16, 697, 408, 165 }); drawPanel (g, { 430, 697, 530, 165 }, "Mapeo de Teclas");
            drawPanel (g, { 966, 697, 690, 165 }, "Editor de Kit");
            g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
            g.drawText ("Balance General", 36, 710, 200, 20, juce::Justification::left);
            g.drawText ("Panorama", 36, 778, 200, 20, juce::Justification::left);
        }
        else drawPanel (g, bottom);
        if (tab == 1)
        {
            g.setFont (juce::Font (juce::FontOptions (13.0f)));
            g.drawText ("Vel. teclado", 1125, 806, 120, 28, juce::Justification::left);
        }
        if (tab == 2)
        {
            g.setFont (juce::Font (juce::FontOptions (13.0f)));
            g.drawText ("Velocity min", 330, 752, 90, 22, juce::Justification::left);
            g.drawText ("Velocity max", 330, 782, 90, 22, juce::Justification::left);
            g.drawText ("Probar vel.", 330, 812, 90, 22, juce::Justification::left);
        }
    };
    content.repaint();
}

void GospelEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff08080a)); }

void GospelEditor::showTab (int t)
{
    tab = t;
    for (int i = 0; i < 5; ++i) tabButtons[i]->setToggleState (i == t, juce::dontSendNotification);
    std::vector<juce::Component*> all { &balance, &panorama, &padBox, &layerBox, &importButton, &addButton, &removeButton,
        &spreadButton, &playButton, &reverseButton, &keyLearnButton, &midiLearnButton, &resetMapButton,
        &velLo, &velHi, &velocityPlay, &mapInfo, &wave, &keyVel };
    for (auto* b : keyButtons) all.push_back (b);
    for (auto& k : padKnobs) all.push_back (&k);
    for (auto& k : fxKnobs) all.push_back (&k);
    for (auto* c : all) content.removeChildComponent (c);

    auto add = [this] (juce::Component& c, int x, int y, int w, int h) { content.addAndMakeVisible (c); c.setBounds (x, y, w, h); };
    auto keyGrid = [&] (int x, int y, int w, int h)
    { for (int i = 0; i < 30; ++i) add (*keyButtons[i], x + (i % 10) * w, y + (i / 10) * h, w - 8, h - 6); };
    const juce::String id = juce::String (padInfo[selected].id) + "_";
    auto knobs = [&] (std::initializer_list<std::pair<const char*, const char*>> list, int x, int y, int w)
    {
        int i = 0;
        for (auto [field, name] : list) { padKnobs[i].attach (proc.params, id + field, name); add (padKnobs[i], x + i * w, y, w, 100); ++i; }
    };

    if (t == 0)
    {
        add (balance, 30, 735, 385, 30); add (panorama, 30, 805, 385, 30);
        keyGrid (448, 731, 50, 42);
        add (padBox, 982, 730, 190, 28); add (importButton, 1185, 730, 120, 28);
        knobs ({ {"vol","Volume"}, {"rel","Release"}, {"tune","Pitch"} }, 980, 760, 108);
        add (wave, 1315, 715, 270, 130); add (playButton, 1592, 750, 54, 60);
    }
    else if (t == 1)
    {
        keyGrid (40, 715, 62, 46);
        add (padBox, 690, 720, 220, 32); add (keyLearnButton, 690, 762, 220, 32); add (midiLearnButton, 690, 804, 220, 32);
        add (resetMapButton, 925, 804, 180, 32); add (mapInfo, 925, 712, 710, 80); add (keyVel, 1250, 806, 370, 28);
    }
    else if (t == 2)
    {
        add (padBox, 30, 708, 280, 28); add (layerBox, 30, 742, 280, 28);
        add (importButton, 30, 776, 136, 28); add (addButton, 174, 776, 136, 28);
        add (removeButton, 30, 810, 136, 28); add (spreadButton, 174, 810, 136, 28);
        add (reverseButton, 330, 712, 110, 28); add (playButton, 450, 712, 100, 28);
        add (velLo, 420, 750, 180, 26); add (velHi, 420, 780, 180, 26); add (velocityPlay, 420, 810, 180, 26);
        knobs ({ {"vol","Volume"}, {"pan","Pan"}, {"tune","Pitch"}, {"att","Attack"}, {"rel","Release"}, {"sens","Sensitivity"} }, 610, 730, 90);
        add (wave, 1165, 710, 475, 140);
    }
    else if (t == 4)
    {
        add (padBox, 40, 740, 260, 32); add (playButton, 40, 790, 260, 36);
        knobs ({ {"tune","Pitch"}, {"eqLow","Low (dB)"}, {"eqMid","Mid (dB)"}, {"eqFreq","Mid Hz"}, {"eqHigh","High (dB)"} }, 360, 725, 150);
    }
    else
    {
        const char* ids[]   = { "revSize","revDamp","revMix","dlyTime","dlyFb","dlyMix","cmpThr","cmpRatio","cmpAtt","cmpRel","cmpGain","cmpMix" };
        const char* names[] = { "Rev Size","Damping","Rev Mix","Dly Time","Feedback","Dly Mix","Threshold","Ratio","Attack","Release","Makeup","Comp Mix" };
        for (int i = 0; i < 12; ++i) { fxKnobs[i].attach (proc.params, ids[i], names[i]); add (fxKnobs[i], 40 + i * 133, 722, 115, 115); }
    }
    content.repaint();
}

void GospelEditor::select (int pad)
{
    selected = pad;
    for (int i = 0; i < numPads; ++i) padButtons[i]->setToggleState (i == pad, juce::dontSendNotification);
    reverseAttachment.reset();
    reverseAttachment = std::make_unique<BA> (proc.params, juce::String (padInfo[pad].id) + "_rev", reverseButton);
    wave.set (pad, 0);
    showTab (tab);
    refresh();
}

void GospelEditor::refresh()
{
    padBox.setSelectedId (selected + 1, juce::dontSendNotification);
    const auto layers = proc.engine.getLayers (selected);
    const int keep = juce::jlimit (0, juce::jmax (0, (int) layers.size() - 1), layerBox.getSelectedItemIndex());
    layerBox.clear (juce::dontSendNotification);
    int n = 1;
    for (auto& l : layers)
    {
        layerBox.addItem (l.sample->name + "  [" + juce::String (l.lo) + "-" + juce::String (l.hi) + "]", n);
        ++n;
    }
    if (! layers.empty())
    {
        layerBox.setSelectedItemIndex (keep, juce::dontSendNotification);
        velLo.setValue (layers[(size_t) keep].lo, juce::dontSendNotification);
        velHi.setValue (layers[(size_t) keep].hi, juce::dontSendNotification);
    }
    wave.set (selected, keep);

    juce::String assigned;
    for (int i = 0; i < 30; ++i)
    {
        auto it = proc.keyMap.find ((juce::juce_wchar) keys[i]);
        const bool mine = it != proc.keyMap.end() && it->second == selected;
        keyButtons[i]->setToggleState (mine, juce::dontSendNotification);
        keyButtons[i]->setTooltip (it != proc.keyMap.end() ? padInfo[it->second].name : "");
        if (mine) assigned << keyButtons[i]->getButtonText() << " ";
    }
    juce::String notes;
    for (int i = 0; i < 128; ++i) if (proc.noteMap[(size_t) i] == selected) notes << i << " ";
    mapInfo.setText (juce::String (padInfo[selected].name) + "\nTeclas: " + assigned + "\nNotas MIDI: " + notes
                     + (learningKey ? "\nPresiona la nueva tecla..." : ""), juce::dontSendNotification);
    if (presetBox.getText() != proc.presetName) presetBox.setText (proc.presetName, juce::dontSendNotification);
}

void GospelEditor::timerCallback()
{
    content.repaint (1350, 10, 310, 520);
    midiDrag.setButtonText ("ARRASTRAR MIDI (" + juce::String (proc.capturedCount()) + ")");
    if (tab == 1) refresh();        // refleja el aprendizaje MIDI
}

bool GospelEditor::keyPressed (const juce::KeyPress& key)
{
    const auto c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) key.getKeyCode());
    if (key.getModifiers().isAnyModifierKeyDown()) return false;   // respeta los atajos del DAW
    if (learningKey)
    {
        learningKey = false;
        if (c > 32 && c < 127) proc.keyMap[c] = selected;
        down.insert (c);
        refresh();
        return true;
    }
    auto it = proc.keyMap.find (c);
    if (it == proc.keyMap.end()) return false;
    if (down.insert (c).second) proc.trigger (it->second, (float) keyVel.getValue() / 127.0f);   // sin autorrepetición
    return true;
}

bool GospelEditor::keyStateChanged (bool)
{
    for (auto it = down.begin(); it != down.end();)
        if (juce::KeyPress::isKeyCurrentlyDown ((int) juce::CharacterFunctions::toUpperCase (*it))) ++it;
        else it = down.erase (it);
    return false;
}

void GospelEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const auto pt = content.getLocalPoint (this, juce::Point<int> (x, y));
    int target = selected;
    const int onKit = kit.getBounds().contains (pt) ? kit.padAt ((pt - kit.getPosition()).toFloat()) : -1;
    if (onKit >= 0) target = onKit;
    for (int i = 0; i < numPads; ++i) if (padButtons[i]->getBounds().contains (pt)) target = i;
    int added = 0;
    for (auto& f : files)   // el primero reemplaza, los demás se agregan como round robin
        if (juce::File (f).hasFileExtension ("wav") && proc.importSample (target, juce::File (f), added == 0)) ++added;
    if (added > 0) select (target);
}

void GospelEditor::chooseSample (bool replace)
{
    chooser = std::make_unique<juce::FileChooser> ("Importar WAV", juce::File(), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, replace, pad = selected] (const juce::FileChooser& c)
        {
            if (c.getResult().existsAsFile() && ! proc.importSample (pad, c.getResult(), replace))
                juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                             "Gospel Drums JJ", "No se pudo leer el WAV.");
            refresh();
        });
}

juce::File GospelEditor::presetFolder() const
{
    auto f = GospelProcessor::dataFolder().getChildFile ("Presets");
    f.createDirectory();
    return f;
}

void GospelEditor::refreshPresets()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addItem ("Gospel Kit 01", 1);
    int id = 2;
    for (auto& f : presetFolder().findChildFiles (juce::File::findFiles, false, "*.gdjpreset"))
        if (f.getFileNameWithoutExtension() != "Gospel Kit 01") presetBox.addItem (f.getFileNameWithoutExtension(), id++);
    presetBox.setText (proc.presetName, juce::dontSendNotification);
}

void GospelEditor::savePreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Guardar preset",
                  presetFolder().getChildFile (proc.presetName + ".gdjpreset"), "*.gdjpreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& c)
        {
            if (c.getResult() == juce::File()) return;
            const auto file = c.getResult().withFileExtension ("gdjpreset");
            proc.presetName = file.getFileNameWithoutExtension();
            proc.createState()->writeTo (file);
            refreshPresets();
        });
}

void GospelEditor::openPreset (const juce::File& f)
{
    if (auto xml = juce::parseXML (f))
    {
        proc.restoreState (*xml);
        proc.presetName = f.getFileNameWithoutExtension();
        select (selected);
    }
}

void GospelEditor::settingsMenu()
{
    juce::PopupMenu m;
    m.addItem ("Duplicar preset...", [this] { proc.presetName << " copia"; savePreset(); });
    m.addItem ("Mostrar presets (renombrar o eliminar)", [this] { presetFolder().revealToUser(); });
    m.addItem ("Restaurar kit original", [this] { proc.defaultKit(); refresh(); });
    m.addItem ("Restaurar mapeo de teclado y MIDI", [this] { proc.defaultMaps(); refresh(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settingsButton));
}
