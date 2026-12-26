#pragma once
#include <set>
#include "KitView.h"

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class Waveform : public juce::Component
{
public:
    Waveform (GospelProcessor& p) : proc (p) {}
    void set (int newPad, int newLayer) { pad = newPad; layer = newLayer; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::RangedAudioParameter* param (const char* field) const;
    GospelProcessor& proc;
    int pad = 0, layer = 0;
    const char* dragging = nullptr;
};

// Arrastra la toma grabada como archivo .mid al Channel Rack / Piano roll / Playlist
struct MidiDragButton : juce::TextButton
{
    std::function<juce::File()> makeFile;
    bool dragging = false;
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6 || makeFile == nullptr) return;
        const auto file = makeFile();
        if (file == juce::File()) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp (e); }
};

struct Knob : juce::Component
{
    Knob() { slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
             slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
             label.setJustificationType (juce::Justification::centred);
             addAndMakeVisible (slider); addAndMakeVisible (label); }
    void resized() override { auto r = getLocalBounds(); label.setBounds (r.removeFromBottom (15)); slider.setBounds (r); }
    void attach (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name)
    { attachment.reset(); label.setText (name, juce::dontSendNotification);
      attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider); }
    juce::Slider slider; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class GospelEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget,
                     private juce::Timer, private juce::ChangeListener
{
public:
    explicit GospelEditor (GospelProcessor&);
    ~GospelEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    struct Page : juce::Component { std::function<void (juce::Graphics&)> draw;
                                    void paint (juce::Graphics& g) override { if (draw) draw (g); } };
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void select (int pad);
    void showTab (int);
    void refresh();
    void refreshPresets();
    void chooseSample (bool replace);
    void savePreset();
    void openPreset (const juce::File&);
    void settingsMenu();
    juce::File presetFolder() const;

    GospelProcessor& proc;
    Look look;
    Page content;
    juce::Image logo, footer;
    KitView kit;
    int selected = gdj::Kick, tab = 0;
    bool learningKey = false;

    juce::TextButton openButton { "ABRIR" }, saveButton { "GUARDAR" }, settingsButton { "AJUSTES" }, infoButton { "INFO" };
    juce::ComboBox presetBox;
    juce::OwnedArray<juce::TextButton> padButtons, tabButtons, mutes, solos, keyButtons;
    juce::OwnedArray<juce::Slider> faders, pans;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment;
    juce::Slider balance, panorama;
    Knob quickFx[3], fxKnobs[12], padKnobs[6];

    juce::ComboBox padBox, layerBox;
    juce::TextButton importButton { "Importar..." }, addButton { "Agregar capa" }, removeButton { "Quitar capa" },
                     spreadButton { "Repartir velocity" }, playButton { "PLAY" }, reverseButton { "Invertir" },
                     keyLearnButton { "Asignar tecla" }, midiLearnButton { "Aprender nota MIDI" }, resetMapButton { "Restaurar mapeo" };
    juce::Slider velLo, velHi, velocityPlay;
    juce::Label mapInfo;
    Waveform wave;
    MidiDragButton midiDrag;
    juce::TextButton clearTakeButton { "BORRAR TOMA" }, multiButton { "MULTI SALIDA" };
    juce::Slider keyVel;
    std::unique_ptr<juce::FileChooser> chooser;
    std::set<juce::juce_wchar> down;
};
