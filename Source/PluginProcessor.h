#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <map>
#include "Engine.h"

class GospelProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    GospelProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Gospel Drums JJ"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Interfaz
    void trigger (int pad, float velocity);           // teclado/ratón -> cola sin bloqueos
    // Captura de lo tocado con teclado/ratón, para arrastrarlo al DAW como MIDI
    int capturedCount() const { return (int) take.size(); }
    void clearTake() { take.clear(); }
    juce::File exportTake() const;
    bool importSample (int pad, const juce::File&, bool replace);
    std::unique_ptr<juce::XmlElement> createState();
    void restoreState (const juce::XmlElement&);
    void defaultKit();
    void defaultMaps();
    static juce::File dataFolder();

    juce::AudioProcessorValueTreeState params;
    gdj::Engine engine;
    juce::String presetName { "Gospel Kit 01" };
    std::array<std::atomic<int>, gdj::numPads> hits {};
    std::array<std::atomic<float>, gdj::numPads> lastVelocity {};
    std::array<std::atomic<float>, gdj::numGroups> meters {};
    std::atomic<float> masterMeter { 0 };
    std::array<std::atomic<int>, 128> noteMap {};     // nota MIDI -> pad (-1 = ninguna)
    std::map<juce::juce_wchar, int> keyMap;           // solo hilo de mensajes
    std::atomic<int> midiLearnPad { -1 };

private:
    static BusesProperties buses();
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void hit (int pad, float velocity);
    int noteForPad (int pad) const;
    struct Captured { double ms; int note; int velocity; };
    std::vector<Captured> take;                       // solo hilo de mensajes
    std::atomic<double> bpm { 120.0 };
    std::array<juce::AudioBuffer<float>, gdj::numPads> padBuffers;
    std::array<std::array<std::array<juce::IIRFilter, 2>, 3>, gdj::numPads> eq;
    std::array<std::array<std::atomic<float>*, 4>, gdj::numPads> eqPtr {};
    void renderSegment (int start, int num);
    float value (juce::StringRef id) const { return params.getRawParameterValue (id)->load(); }

    struct PadPtr { std::atomic<float>* p[9]; };
    struct GroupPtr { std::atomic<float>* gain; std::atomic<float>* pan; std::atomic<float>* mute; std::atomic<float>* solo; };
    std::array<PadPtr, gdj::numPads> padPtr {};
    std::array<GroupPtr, gdj::numGroups> groupPtr {};
    std::array<juce::AudioBuffer<float>, gdj::numGroups> groupBuffers;

    juce::AbstractFifo fifo { 256 };
    std::array<std::pair<int, float>, 256> queue {};
    int cc4 = -1;

    juce::Reverb reverb;
    juce::dsp::Compressor<float> compressor;
    juce::AudioBuffer<float> delayLine;
    int delayPos = 0;
};
